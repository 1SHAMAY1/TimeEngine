#pragma once

#include "DataAsset.hpp"
#include "Math/TECurve.hpp"

// ============================================================================
// CurveFloatAsset — Standalone Float Curve DataAsset (.teasset)
// ============================================================================

TE_CLASS()
class TE_API CurveFloatAsset : public DataAsset
{
public:
    GENERATED_BODY(CurveFloatAsset)

    const TEString &GetType() const override
    {
        static const TEString s_Type = "CurveFloat";
        return s_Type;
    }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Standalone 1D Float Curve Asset (.teasset)";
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
    float32 Evaluate(float32 time) const { return m_Curve.Curve.Evaluate(time); }

    TE_FUNCTION(Public)
    float32 EvaluateNormalized(float32 alpha) const { return m_Curve.Curve.EvaluateNormalized(alpha); }

    TECurveFloatAsset &GetCurveAsset() { return m_Curve; }
    const TECurveFloatAsset &GetCurveAsset() const { return m_Curve; }

private:
    TECurveFloatAsset m_Curve;
};
