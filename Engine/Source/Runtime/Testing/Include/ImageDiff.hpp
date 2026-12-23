#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEResult.hpp"

struct TE_API ImageDiffResult
{
    float32 RMSE = 0.0f;
    uint32 DifferingPixels = 0;
    uint32 TotalPixels = 0;
};

class TE_API TEImageDiff
{
public:
    /// Compares two RGBA8 buffers of identical dimensions and returns RMSE + differing pixel count.
    static TEResult<ImageDiffResult, TEString> CompareRGBA8(const TEArray<uint8> &actual,
                                                            const TEArray<uint8> &expected, uint32 width, uint32 height,
                                                            uint8 channelTolerance = 2);

    /// Generates an RGBA8 visual diff buffer highlighting differing pixels in red.
    static TEArray<uint8> BuildDiffImageRGBA8(const TEArray<uint8> &actual, const TEArray<uint8> &expected,
                                              uint32 width, uint32 height, uint8 channelTolerance = 2);

    /// Writes an RGBA8 pixel buffer to a valid PNG file using standalone engine types.
    static bool SavePNG(const TEString &filepath, const TEArray<uint8> &rgba, uint32 width, uint32 height);
};
