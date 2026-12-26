#pragma once

#include "PreRequisites.h"
#include "Math/TECurve.hpp"

// Pure-data RGBA Color Gradient Curve asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API CurveColorAsset
{
    GENERATED_BODY(CurveColorAsset)

    TECurveColorAsset CurveData;

    TEVector4 Evaluate(float32 time) const { return CurveData.Curve.Evaluate(time); }
    TEVector4 EvaluateNormalized(float32 alpha) const { return CurveData.Curve.EvaluateNormalized(alpha); }

    static bool LoadFromFile(CurveColorAsset &outAsset, const TEString &path)
    {
        return outAsset.CurveData.LoadFromFile(path);
    }
    static bool SaveToFile(const CurveColorAsset &asset, const TEString &path)
    {
        return asset.CurveData.SaveToFile(path);
    }
};
