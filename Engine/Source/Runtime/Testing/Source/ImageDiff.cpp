#include "PreRequisites.h"
#include "ImageDiff.hpp"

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
