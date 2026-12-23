#pragma once

#include "DataAsset.hpp"
#include "Math/TECurve.hpp"

// ============================================================================
// CurveColorAsset — Standalone RGBA Color Gradient Curve DataAsset (.teasset)
// ============================================================================

TE_CLASS()
class TE_API CurveColorAsset : public DataAsset
{
public:
    GENERATED_BODY(CurveColorAsset)

    const TEString &GetType() const override
    {
        static const TEString s_Type = "CurveColor";
        return s_Type;
    }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Standalone RGBA Color Gradient Curve Asset (.teasset)";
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
    TEVector4 Evaluate(float32 time) const { return m_Curve.Curve.Evaluate(time); }

    TE_FUNCTION(Public)
    TEVector4 EvaluateNormalized(float32 alpha) const { return m_Curve.Curve.EvaluateNormalized(alpha); }

    TECurveColorAsset &GetCurveAsset() { return m_Curve; }
    const TECurveColorAsset &GetCurveAsset() const { return m_Curve; }

private:
    TECurveColorAsset m_Curve;
};
