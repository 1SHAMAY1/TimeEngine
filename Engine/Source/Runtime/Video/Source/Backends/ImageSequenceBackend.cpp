#include "PreRequisites.h"
#include "Video/Source/Backends/ImageSequenceBackend.hpp"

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
    const TEString fullPath = m_OutputDirectory + "/frame_" + indexStr + ".ppm";

    const TEString header = TEString("P6\n") + TEString::FromInt(static_cast<int64>(width)) + " " +
                            TEString::FromInt(static_cast<int64>(height)) + "\n255\n";

    TEArray<uint8> buffer;
    const size_t rgbBytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 3;
    buffer.Resize(header.Length() + rgbBytes);

    size_t writePos = 0;
    for (size_t i = 0; i < header.Length(); ++i)
    {
        buffer[writePos++] = static_cast<uint8>(header[i]);
    }

    for (uint32 y = 0; y < height; ++y)
    {
        const uint32 srcY = m_bFlipVertically ? (height - 1 - y) : y;
        const uint8 *row = pixels + static_cast<size_t>(srcY) * rowStride;
        for (uint32 x = 0; x < width; ++x)
        {
            const uint8 *px = row + static_cast<size_t>(x) * 4;
            buffer[writePos++] = px[0];
            buffer[writePos++] = px[1];
            buffer[writePos++] = px[2];
        }
    }

    if (!TEFileSystem::WriteAllBytes(fullPath, buffer.Data(), buffer.Size()))
    {
        TE_CORE_ERROR("ImageSequenceBackend::WriteFrame failed for path: {}", fullPath);
        return false;
    }

    ++m_FrameIndex;
    m_BytesWritten += static_cast<uint64>(buffer.Size());
    return true;
}

void ImageSequenceBackend::Close()
{
    m_bOpen = false;
}
