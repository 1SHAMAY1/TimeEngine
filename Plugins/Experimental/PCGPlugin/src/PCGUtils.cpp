#include "PCGUtils.hpp"

float32 PCGUtils::EvaluateNoise2D(float32 x, float32 y, int32 seed, int32 octaves)
{
    return PCGNoise::FBMNoise2D(x, y, static_cast<uint32>(seed), octaves);
}

int32 PCGUtils::Hash2D(int32 x, int32 y, int32 seed)
{
    return static_cast<int32>(
        PCGNoise::Hash(static_cast<uint32>(x), static_cast<uint32>(y), static_cast<uint32>(seed)));
}

int32 PCGUtils::EvaluateAssetPointCount(const TEString &assetPath, int32 seedOverride)
{
    PCGAssetConfig cfg;
    if (!PCGEngine::LoadAssetFromFile(assetPath, cfg))
        return 0;
    if (seedOverride >= 0)
        cfg.Seed = static_cast<uint32>(seedOverride);

    PCGExecutionResult res;
    PCGEngine::Execute(cfg, res);
    return static_cast<int32>(res.Points.GetCount());
}
