#pragma once

#include "PCGEngine.hpp"

// ============================================================================
// PCGUtils — Global Stateless Function Library (Noise, Hashing, Asset Eval)
// Per-asset instance TE_FUNCTIONs live on PCGAsset (PCGAsset.hpp).
// ============================================================================

TE_CLASS()
class PCGUtils
{
public:
    GENERATED_BODY(PCGUtils)

    TE_FUNCTION(Static, Public)
    static float32 EvaluateNoise2D(float32 x, float32 y, int32 seed, int32 octaves = 3);

    TE_FUNCTION(Static, Public)
    static int32 Hash2D(int32 x, int32 y, int32 seed);

    TE_FUNCTION(Static, Public)
    static int32 EvaluateAssetPointCount(const TEString &assetPath, int32 seedOverride = -1);
};
