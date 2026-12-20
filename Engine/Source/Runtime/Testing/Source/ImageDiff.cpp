#include "PreRequisites.h"
#include "ImageDiff.hpp"
#include "Utils/TEFileSystem.hpp"

static float64 ComputeSqrt(float64 value)
{
    if (value <= 0.0)
        return 0.0;
    float64 x = value;
    for (int i = 0; i < 16; ++i)
    {
        x = 0.5 * (x + value / x);
    }
    return x;
}

TEResult<ImageDiffResult, TEString> TEImageDiff::CompareRGBA8(
    const TEArray<uint8> &actual,
    const TEArray<uint8> &expected,
    uint32 width,
    uint32 height,
    uint8 channelTolerance)
{
    const size_t expectedBytes = TECast<size_t>(width) * TECast<size_t>(height) * 4;
    if (width == 0 || height == 0)
    {
        return TEResult<ImageDiffResult, TEString>::Err("Image dimensions must be non-zero.");
    }
    if (actual.Num() != expectedBytes || expected.Num() != expectedBytes)
    {
        return TEResult<ImageDiffResult, TEString>::Err("Buffer size mismatch for RGBA8 comparison.");
    }

    ImageDiffResult result;
    result.TotalPixels = width * height;

    float64 sumSqDiff = 0.0;
    for (size_t i = 0; i < expectedBytes; i += 4)
    {
        bool pixelDiffers = false;
        for (size_t c = 0; c < 4; ++c)
        {
            const int32 diff = TECast<int32>(actual[i + c]) - TECast<int32>(expected[i + c]);
            const int32 absDiff = diff < 0 ? -diff : diff;
            if (absDiff > TECast<int32>(channelTolerance))
            {
                pixelDiffers = true;
            }
            const float64 normDiff = TECast<float64>(diff) / 255.0;
            sumSqDiff += normDiff * normDiff;
        }
        if (pixelDiffers)
        {
            result.DifferingPixels++;
        }
    }

    const float64 meanSq = sumSqDiff / TECast<float64>(expectedBytes);
    result.RMSE = TECast<float32>(ComputeSqrt(meanSq));
    return TEResult<ImageDiffResult, TEString>::Ok(result);
}

TEArray<uint8> TEImageDiff::BuildDiffImageRGBA8(
    const TEArray<uint8> &actual,
    const TEArray<uint8> &expected,
    uint32 width,
    uint32 height,
    uint8 channelTolerance)
{
    const size_t expectedBytes = TECast<size_t>(width) * TECast<size_t>(height) * 4;
    TEArray<uint8> diffOut;
    if (actual.Num() != expectedBytes || expected.Num() != expectedBytes)
    {
        return diffOut;
    }

    diffOut.Resize(expectedBytes);
    for (size_t i = 0; i < expectedBytes; i += 4)
    {
        bool pixelDiffers = false;
        for (size_t c = 0; c < 4; ++c)
        {
            const int32 diff = TECast<int32>(actual[i + c]) - TECast<int32>(expected[i + c]);
            const int32 absDiff = diff < 0 ? -diff : diff;
            if (absDiff > TECast<int32>(channelTolerance))
            {
                pixelDiffers = true;
                break;
            }
        }

        if (pixelDiffers)
        {
            diffOut[i + 0] = 255;
            diffOut[i + 1] = 0;
            diffOut[i + 2] = 0;
            diffOut[i + 3] = 255;
        }
        else
        {
            diffOut[i + 0] = actual[i + 0] / 3;
            diffOut[i + 1] = actual[i + 1] / 3;
            diffOut[i + 2] = actual[i + 2] / 3;
            diffOut[i + 3] = 255;
        }
    }

    return diffOut;
}

namespace
{
    void AppendU32BE(TEArray<uint8> &buf, uint32 v)
    {
        buf.Add(TECast<uint8>((v >> 24) & 0xFFu));
        buf.Add(TECast<uint8>((v >> 16) & 0xFFu));
        buf.Add(TECast<uint8>((v >> 8) & 0xFFu));
        buf.Add(TECast<uint8>(v & 0xFFu));
    }

    uint32 ComputeCRC32(const TEArray<uint8> &buf, size_t start, size_t len)
    {
        uint32 crc = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i)
        {
            crc ^= buf[start + i];
            for (int b = 0; b < 8; ++b)
            {
                crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
            }
        }
        return crc ^ 0xFFFFFFFFu;
    }

    void AppendPNGChunk(TEArray<uint8> &out, const TEString &type, const TEArray<uint8> &payload)
    {
        uint32 len = TECast<uint32>(payload.Num());
        AppendU32BE(out, len);
        size_t typeStart = out.Num();
        out.Add(TECast<uint8>(type[0]));
        out.Add(TECast<uint8>(type[1]));
        out.Add(TECast<uint8>(type[2]));
        out.Add(TECast<uint8>(type[3]));
        for (uint32 i = 0; i < len; ++i)
        {
            out.Add(payload[i]);
        }
        uint32 crc = ComputeCRC32(out, typeStart, static_cast<size_t>(len) + 4u);
        AppendU32BE(out, crc);
    }
}

bool TEImageDiff::SavePNG(const TEString &filepath, const TEArray<uint8> &rgba, uint32 width, uint32 height)
{
    const size_t expectedBytes = TECast<size_t>(width) * TECast<size_t>(height) * 4u;
    if (width == 0 || height == 0 || rgba.Num() != expectedBytes)
        return false;

    TEString parentDir = filepath.GetParentPath();
    if (!parentDir.IsEmpty() && !TEFileSystem::Exists(parentDir))
    {
        TEFileSystem::CreateDirectories(parentDir);
    }

    // Build raw scanlines (1 filter byte 0x00 + width*4 RGBA bytes per row)
    const size_t rowStride = TECast<size_t>(width) * 4u;
    TEArray<uint8> raw;
    raw.Reserve((rowStride + 1u) * TECast<size_t>(height));
    for (uint32 y = 0; y < height; ++y)
    {
        raw.Add(0u); // Filter type 0 (None)
        const size_t srcOff = TECast<size_t>(y) * rowStride;
        for (size_t x = 0; x < rowStride; ++x)
        {
            raw.Add(rgba[srcOff + x]);
        }
    }

    // Zlib stream with stored (uncompressed) DEFLATE blocks (max 65535 bytes each)
    TEArray<uint8> zlibData;
    zlibData.Add(0x78u);
    zlibData.Add(0x01u);

    uint32 s1 = 1u;
    uint32 s2 = 0u;
    size_t offset = 0;
    const size_t totalRaw = raw.Num();
    while (offset < totalRaw)
    {
        size_t chunkLen = totalRaw - offset;
        if (chunkLen > 65535u)
            chunkLen = 65535u;
        const bool isFinal = (offset + chunkLen >= totalRaw);

        zlibData.Add(isFinal ? 0x01u : 0x00u);
        const uint16 len16 = TECast<uint16>(chunkLen);
        const uint16 nlen16 = TECast<uint16>(~len16);
        zlibData.Add(TECast<uint8>(len16 & 0xFFu));
        zlibData.Add(TECast<uint8>((len16 >> 8) & 0xFFu));
        zlibData.Add(TECast<uint8>(nlen16 & 0xFFu));
        zlibData.Add(TECast<uint8>((nlen16 >> 8) & 0xFFu));

        for (size_t i = 0; i < chunkLen; ++i)
        {
            uint8 b = raw[offset + i];
            zlibData.Add(b);
            s1 = (s1 + b) % 65521u;
            s2 = (s2 + s1) % 65521u;
        }
        offset += chunkLen;
    }
    const uint32 adler = (s2 << 16) | s1;
    AppendU32BE(zlibData, adler);

    TEArray<uint8> png;
    const uint8 sig[8] = {137u, 80u, 78u, 71u, 13u, 10u, 26u, 10u};
    for (int i = 0; i < 8; ++i)
        png.Add(sig[i]);

    TEArray<uint8> ihdr;
    ihdr.Resize(13u);
    ihdr[0] = TECast<uint8>((width >> 24) & 0xFFu);
    ihdr[1] = TECast<uint8>((width >> 16) & 0xFFu);
    ihdr[2] = TECast<uint8>((width >> 8) & 0xFFu);
    ihdr[3] = TECast<uint8>(width & 0xFFu);
    ihdr[4] = TECast<uint8>((height >> 24) & 0xFFu);
    ihdr[5] = TECast<uint8>((height >> 16) & 0xFFu);
    ihdr[6] = TECast<uint8>((height >> 8) & 0xFFu);
    ihdr[7] = TECast<uint8>(height & 0xFFu);
    ihdr[8] = 8u;  // Bit depth 8
    ihdr[9] = 6u;  // Color type RGBA
    ihdr[10] = 0u; // Compression
    ihdr[11] = 0u; // Filter
    ihdr[12] = 0u; // Interlace

    TEArray<uint8> emptyChunk;
    AppendPNGChunk(png, "IHDR", ihdr);
    AppendPNGChunk(png, "IDAT", zlibData);
    AppendPNGChunk(png, "IEND", emptyChunk);

    return TEFileSystem::WriteAllBytes(filepath, png.Data(), png.Num());
}
