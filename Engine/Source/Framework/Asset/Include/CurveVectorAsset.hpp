#pragma once

#include "DataAsset.hpp"
#include "Math/TECurve.hpp"

// ============================================================================
// CurveVectorAsset — Standalone 3D Vector Curve DataAsset (.teasset)
// ============================================================================

TE_CLASS()
class TE_API CurveVectorAsset : public DataAsset
{
public:
    GENERATED_BODY(CurveVectorAsset)

    const TEString &GetType() const override
    {
        static const TEString s_Type = "CurveVector";
        return s_Type;
    }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Standalone 3D Vector Curve Asset (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path) override
    {
        SetAssetPath(path);
        return m_Curve.LoadFromFile(path);
    }

    bool SaveToFile(const TEString &path) override
    {
        SetAssetPath(path);
        return m_Curve.SaveToFile(path);
    }

    TE_FUNCTION(Public)
    TEVector Evaluate(float32 time) const { return m_Curve.Curve.Evaluate(time); }

    TE_FUNCTION(Public)
    TEVector EvaluateNormalized(float32 alpha) const { return m_Curve.Curve.EvaluateNormalized(alpha); }

    TECurveVectorAsset &GetCurveAsset() { return m_Curve; }
    const TECurveVectorAsset &GetCurveAsset() const { return m_Curve; }

private:
    TECurveVectorAsset m_Curve;
};
