#pragma once

#include "PreRequisites.h"
#include "Math/TECurve.hpp"

// Pure-data 1D Float Curve asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API CurveFloatAsset
{
    GENERATED_BODY(CurveFloatAsset)

    TECurveFloatAsset CurveData;

    float32 Evaluate(float32 time) const { return CurveData.Curve.Evaluate(time); }
    float32 EvaluateNormalized(float32 alpha) const { return CurveData.Curve.EvaluateNormalized(alpha); }

    static bool LoadFromFile(CurveFloatAsset &outAsset, const TEString &path)
    {
        return outAsset.CurveData.LoadFromFile(path);
    }
    static bool SaveToFile(const CurveFloatAsset &asset, const TEString &path)
    {
        return asset.CurveData.SaveToFile(path);
    }
};
