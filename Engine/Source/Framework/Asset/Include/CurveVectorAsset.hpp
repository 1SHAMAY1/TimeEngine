#pragma once

#include "PreRequisites.h"
#include "Math/TECurve.hpp"

// Pure-data 3D Vector Curve asset stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API CurveVectorAsset
{
    GENERATED_BODY(CurveVectorAsset)

    TECurveVectorAsset CurveData;

    TEVector Evaluate(float32 time) const { return CurveData.Curve.Evaluate(time); }
    TEVector EvaluateNormalized(float32 alpha) const { return CurveData.Curve.EvaluateNormalized(alpha); }

    static bool LoadFromFile(CurveVectorAsset &outAsset, const TEString &path)
    {
        return outAsset.CurveData.LoadFromFile(path);
    }
    static bool SaveToFile(const CurveVectorAsset &asset, const TEString &path)
    {
        return asset.CurveData.SaveToFile(path);
    }
};
