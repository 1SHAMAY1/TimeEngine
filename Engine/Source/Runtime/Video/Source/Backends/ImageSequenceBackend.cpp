#include "PreRequisites.h"
#include "Video/Source/Backends/ImageSequenceBackend.hpp"

#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

ImageSequenceBackend::~ImageSequenceBackend()
{
    Close();
}

bool ImageSequenceBackend::Open(const VideoRecordConfig &config)
{
    m_OutputDirectory = config.OutputPath;
    m_FrameIndex = 0;
    m_BytesWritten = 0;
    m_bFlipVertically = config.bFlipVertically;

    if (m_OutputDirectory.IsEmpty())
    {
        TE_CORE_ERROR("ImageSequenceBackend::Open failed: OutputPath is empty.");
        return false;
    }

    if (!TEFileSystem::Exists(m_OutputDirectory))
    {
        TEFileSystem::CreateDirectories(m_OutputDirectory);
    }

    m_bOpen = true;
    return true;
}

bool ImageSequenceBackend::WriteFrame(const uint8 *pixels, uint32 width, uint32 height, uint32 strideBytes,
                                      uint64 timestampNs)
{
    (void)timestampNs;

    if (!m_bOpen || !pixels || width == 0 || height == 0)
    {
        return false;
    }

    const uint32 rowStride = strideBytes > 0 ? strideBytes : (width * 4);
    TEString indexStr = TEString::FromInt(static_cast<int>(m_FrameIndex));
    while (indexStr.Length() < 6)
    {
        indexStr = TEString("0") + indexStr;
    }
    const TEString fullPath = m_OutputDirectory + "/frame_" + indexStr + ".png";

    const uint32 tightRowBytes = width * 4u;
    TEArray<uint8> packed;
    packed.Resize(static_cast<size_t>(tightRowBytes) * static_cast<size_t>(height));
    for (uint32 y = 0; y < height; ++y)
    {
        const uint32 srcY = m_bFlipVertically ? (height - 1u - y) : y;
        const uint8 *srcRow = pixels + static_cast<size_t>(srcY) * rowStride;
        uint8 *dstRow = packed.Data() + static_cast<size_t>(y) * tightRowBytes;
        for (uint32 x = 0; x < width; ++x)
        {
            const size_t pxOff = static_cast<size_t>(x) * 4u;
            dstRow[pxOff + 0] = srcRow[pxOff + 0];
            dstRow[pxOff + 1] = srcRow[pxOff + 1];
            dstRow[pxOff + 2] = srcRow[pxOff + 2];
            dstRow[pxOff + 3] = 255u;
        }
    }

    if (!AssetManager::ExportImagePNG(fullPath, static_cast<int>(width), static_cast<int>(height), 4, packed.Data()))
    {
        TE_CORE_ERROR("ImageSequenceBackend::WriteFrame failed for path: {0}", fullPath.c_str());
        return false;
    }

    ++m_FrameIndex;
    m_BytesWritten += TEFileSystem::FileSize(fullPath);
    return true;
}

void ImageSequenceBackend::Close()
{
    m_bOpen = false;
}
