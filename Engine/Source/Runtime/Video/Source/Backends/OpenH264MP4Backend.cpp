#include "PreRequisites.h"
#include "Video/Source/Backends/OpenH264MP4Backend.hpp"

#include "Utils/TEFileSystem.hpp"
#include "Log.h"

#define MINIMP4_IMPLEMENTATION
#include "minimp4.h"
#include "wels/codec_api.h"

struct Minimp4MuxContext
{
    MP4E_mux_t *Mux = nullptr;
    mp4_h26x_writer_t Writer = {};
    TEArray<uint8> OutputBytes;
    uint32 Fps = 30;
};

static int TE_MP4WriteCallback(int64_t offset, const void *buffer, size_t size, void *token)
{
    auto *ctx = static_cast<Minimp4MuxContext *>(token);
    if (!ctx || offset < 0)
        return 1;
    const size_t end = static_cast<size_t>(offset) + size;
    if (end > ctx->OutputBytes.Size())
        ctx->OutputBytes.Resize(end);
    const uint8 *src = static_cast<const uint8 *>(buffer);
    for (size_t i = 0; i < size; ++i)
        ctx->OutputBytes[static_cast<size_t>(offset) + i] = src[i];
    return 0;
}

static TEMap<OpenH264MP4Backend *, TEScope<Minimp4MuxContext>> s_MuxContexts;

OpenH264MP4Backend::~OpenH264MP4Backend()
{
    Close();
}

bool OpenH264MP4Backend::IsCompiledIn()
{
    return true;
}

bool OpenH264MP4Backend::Open(const VideoRecordConfig &config)
{
    if (config.OutputPath.IsEmpty() || config.Width == 0 || config.Height == 0)
    {
        TE_CORE_ERROR("OpenH264MP4Backend::Open failed: invalid output path or dimensions.");
        return false;
    }

    m_OutputPath = config.OutputPath;
    m_Width = config.Width;
    m_Height = config.Height;
    m_TargetFps = config.TargetFps > 0 ? config.TargetFps : 60;
    m_FrameIndex = 0;
    m_BytesWritten = 0;

    const size_t ySize = static_cast<size_t>(m_Width) * static_cast<size_t>(m_Height);
    const size_t uvSize = ySize / 4;
    m_I420Buffer.Resize(ySize + uvSize * 2);

    ISVCEncoder *encoder = nullptr;
    if (WelsCreateSVCEncoder(&encoder) != 0 || !encoder)
    {
        TE_CORE_ERROR("OpenH264MP4Backend::Open failed to create OpenH264 encoder.");
        return false;
    }

    SEncParamBase param = {};
    param.iUsageType = CAMERA_VIDEO_REAL_TIME;
    param.iPicWidth = static_cast<int>(m_Width);
    param.iPicHeight = static_cast<int>(m_Height);
    param.iTargetBitrate = static_cast<int>(config.BitrateBps);
    param.iRCMode = RC_QUALITY_MODE;
    param.fMaxFrameRate = static_cast<float>(m_TargetFps);

    if (encoder->Initialize(&param) != cmResultSuccess)
    {
        TE_CORE_ERROR("OpenH264MP4Backend::Open failed to initialize OpenH264 encoder.");
        WelsDestroySVCEncoder(encoder);
        return false;
    }

    int videoFormat = videoFormatI420;
    encoder->SetOption(ENCODER_OPTION_DATAFORMAT, &videoFormat);

    auto muxCtx = CreateScope<Minimp4MuxContext>();
    muxCtx->Fps = m_TargetFps;
    muxCtx->Mux = MP4E_open(0 /* sequential_mode */, 0 /* enable_fragmentation */, muxCtx.Get(), TE_MP4WriteCallback);
    if (!muxCtx->Mux)
    {
        TE_CORE_ERROR("OpenH264MP4Backend::Open failed to open minimp4 muxer.");
        encoder->Uninitialize();
        WelsDestroySVCEncoder(encoder);
        return false;
    }

    if (mp4_h26x_write_init(&muxCtx->Writer, muxCtx->Mux, static_cast<int>(m_Width), static_cast<int>(m_Height),
                            0 /* is_hevc */) != MP4E_STATUS_OK)
    {
        TE_CORE_ERROR("OpenH264MP4Backend::Open failed to initialize minimp4 H.264 writer.");
        MP4E_close(muxCtx->Mux);
        encoder->Uninitialize();
        WelsDestroySVCEncoder(encoder);
        return false;
    }

    s_MuxContexts[this] = TEMove(muxCtx);
    m_Encoder = encoder;
    m_bOpen = true;
    TE_CORE_INFO("OpenH264MP4Backend opened ({}x{} @ {} fps) -> {}", m_Width, m_Height, m_TargetFps, m_OutputPath);
    return true;
}

bool OpenH264MP4Backend::WriteFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes,
                                    uint64 timestampNs)
{
    (void)timestampNs;
    if (!m_bOpen || !m_Encoder || !pixels || width != m_Width || height != m_Height)
    {
        return false;
    }

    const uint32 rowStride = strideBytes > 0 ? strideBytes : (width * 4);
    const size_t ySize = static_cast<size_t>(width) * static_cast<size_t>(height);
    const size_t uvSize = ySize / 4;
    uint8 *yPlane = m_I420Buffer.Data();
    uint8 *uPlane = yPlane + ySize;
    uint8 *vPlane = uPlane + uvSize;

    for (uint32 y = 0; y < height; ++y)
    {
        const uint8 *row = pixels + static_cast<size_t>(y) * rowStride;
        for (uint32 x = 0; x < width; ++x)
        {
            const uint8 *px = row + static_cast<size_t>(x) * 4;
            const int r = px[0];
            const int g = px[1];
            const int b = px[2];
            yPlane[static_cast<size_t>(y) * width + x] = static_cast<uint8>(((66 * r + 129 * g + 25 * b + 128) >> 8) + 16);
            if ((y & 1) == 0 && (x & 1) == 0)
            {
                const size_t uvIdx = static_cast<size_t>(y / 2) * (width / 2) + (x / 2);
                uPlane[uvIdx] = static_cast<uint8>(((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128);
                vPlane[uvIdx] = static_cast<uint8>(((112 * r - 94 * g - 18 * b + 128) >> 8) + 128);
            }
        }
    }

    SSourcePicture pic = {};
    pic.iPicWidth = static_cast<int>(width);
    pic.iPicHeight = static_cast<int>(height);
    pic.iColorFormat = videoFormatI420;
    pic.iStride[0] = static_cast<int>(width);
    pic.iStride[1] = static_cast<int>(width / 2);
    pic.iStride[2] = static_cast<int>(width / 2);
    pic.pData[0] = yPlane;
    pic.pData[1] = uPlane;
    pic.pData[2] = vPlane;

    SFrameBSInfo info = {};
    ISVCEncoder *encoder = static_cast<ISVCEncoder *>(m_Encoder);
    if (encoder->EncodeFrame(&pic, &info) != cmResultSuccess)
    {
        return false;
    }

    if (info.eFrameType != videoFrameTypeSkip)
    {
        auto it = s_MuxContexts.find(this);
        Minimp4MuxContext *muxCtx = (it != s_MuxContexts.end()) ? it->second.Get() : nullptr;
        const unsigned int sampleDuration = 90000 / (m_TargetFps > 0 ? m_TargetFps : 30);

        for (int i = 0; i < info.iLayerNum; ++i)
        {
            const SLayerBSInfo &layer = info.sLayerInfo[i];
            int layerBytes = 0;
            for (int j = 0; j < layer.iNalCount; ++j)
            {
                layerBytes += layer.pNalLengthInByte[j];
            }
            if (muxCtx && layerBytes > 0 && layer.pBsBuf)
            {
                mp4_h26x_write_nal(&muxCtx->Writer, layer.pBsBuf, layerBytes, sampleDuration);
            }
            m_BytesWritten += static_cast<uint64>(layerBytes);
        }
    }

    ++m_FrameIndex;
    return true;
}

bool OpenH264MP4Backend::WriteAudioSamples(const int16 *pcmData, uint32 frameCount, uint32 channels,
                                           uint32 sampleRate)
{
    (void)pcmData;
    (void)frameCount;
    (void)channels;
    (void)sampleRate;
    return true;
}

void OpenH264MP4Backend::Close()
{
    auto it = s_MuxContexts.find(this);
    if (it != s_MuxContexts.end() && it->second)
    {
        Minimp4MuxContext *muxCtx = it->second.Get();
        mp4_h26x_write_close(&muxCtx->Writer);
        if (muxCtx->Mux)
        {
            MP4E_close(muxCtx->Mux);
            muxCtx->Mux = nullptr;
        }
        if (!muxCtx->OutputBytes.IsEmpty() && !m_OutputPath.IsEmpty())
        {
            if (m_OutputPath.HasParentPath())
                TEFileSystem::CreateDirectories(m_OutputPath.GetParentPath());
            TEFileSystem::WriteAllBytes(m_OutputPath, muxCtx->OutputBytes.Data(), muxCtx->OutputBytes.Size());
            m_BytesWritten = static_cast<uint64>(muxCtx->OutputBytes.Size());
            TE_CORE_INFO("OpenH264MP4Backend wrote {} bytes to {}", m_BytesWritten, m_OutputPath);
        }
        s_MuxContexts.erase(it);
    }

    if (m_Encoder)
    {
        ISVCEncoder *encoder = static_cast<ISVCEncoder *>(m_Encoder);
        encoder->Uninitialize();
        WelsDestroySVCEncoder(encoder);
        m_Encoder = nullptr;
    }
    m_I420Buffer.Clear();
    m_bOpen = false;
}
