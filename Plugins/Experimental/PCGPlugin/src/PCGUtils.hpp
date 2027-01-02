#pragma once

#include "PCGEngine.hpp"
#include "TScriptValue.hpp"

// ============================================================================
// PCGUtils — Global Function Library (Noise, Hashing & Typed Asset Evaluation)
// EvaluateAsset / EvaluateChunk return a typed PCGAsset ObjectRef so external
// TScripts call PCGAsset instance TE_FUNCTION()s directly (zero duplicate wrappers).
// ============================================================================

TE_CLASS()
class PCGUtils
{
public:
    GENERATED_BODY(PCGUtils)

    TE_FUNCTION()
    static float32 EvaluateNoise2D(float32 x, float32 y, int32 seed, int32 octaves = 3);

    TE_FUNCTION()
    static int32 Hash2D(int32 x, int32 y, int32 seed);

    TE_FUNCTION()
    static int32 EvaluateAssetPointCount(const TEString &assetPath, int32 seedOverride = -1);

    // Evaluates a PCGAsset (with ParamCollection + Modules + TScript) and returns a typed PCGAsset ObjectRef.
    TE_FUNCTION()
    static TScriptValue EvaluateAsset(const TEString &assetPath, int32 seedOverride = -1);

    TE_FUNCTION()
    static TScriptValue EvaluateChunk(const TEString &assetPath, int32 chunkX, int32 chunkY, int32 seedOverride = -1);

    TE_FUNCTION()
    static void ReleaseAsset(const TScriptValue &pcgObj);

    TE_FUNCTION()
    static void ClearCachedAssets();
};
