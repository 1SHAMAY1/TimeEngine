#include "PreRequisites.h"
#include "CurveUtils.hpp"
#include <math.h>

static float32 Clamp01Curve(float32 t)
{
    if (t < 0.0f)
        return 0.0f;
    if (t > 1.0f)
        return 1.0f;
    return t;
}

float32 CurveUtils::SampleFloatCurveAsset(const TEString &assetPath, float32 time)
{
    static TEMap<TEString, TECurveFloatAsset> s_Cache;
    TECurveFloatAsset *cached = s_Cache.Find(assetPath);
    if (!cached)
    {
        TECurveFloatAsset asset;
        if (!asset.LoadFromFile(assetPath))
            return 0.0f;
        s_Cache[assetPath] = asset;
        cached = s_Cache.Find(assetPath);
    }
    return cached ? cached->Curve.Evaluate(time) : 0.0f;
}

TEVector CurveUtils::SampleVectorCurveAsset(const TEString &assetPath, float32 time)
{
    static TEMap<TEString, TECurveVectorAsset> s_Cache;
    TECurveVectorAsset *cached = s_Cache.Find(assetPath);
    if (!cached)
    {
        TECurveVectorAsset asset;
        if (!asset.LoadFromFile(assetPath))
            return TEVector(0.0f, 0.0f, 0.0f);
        s_Cache[assetPath] = asset;
        cached = s_Cache.Find(assetPath);
    }
    return cached ? cached->Curve.Evaluate(time) : TEVector(0.0f, 0.0f, 0.0f);
}

TEColor CurveUtils::SampleColorCurveAsset(const TEString &assetPath, float32 time)
{
    static TEMap<TEString, TECurveColorAsset> s_Cache;
    TECurveColorAsset *cached = s_Cache.Find(assetPath);
    if (!cached)
    {
        TECurveColorAsset asset;
        if (!asset.LoadFromFile(assetPath))
            return TEColor(1.0f, 1.0f, 1.0f, 1.0f);
        s_Cache[assetPath] = asset;
        cached = s_Cache.Find(assetPath);
    }
    return cached ? cached->Curve.Evaluate(time) : TEColor(1.0f, 1.0f, 1.0f, 1.0f);
}

float32 CurveUtils::EvalLinear(float32 t, float32 a, float32 b)
{
    float32 u = Clamp01Curve(t);
    return a + (b - a) * u;
}

float32 CurveUtils::EvalSmoothStep(float32 t)
{
    float32 u = Clamp01Curve(t);
    return u * u * (3.0f - 2.0f * u);
}

float32 CurveUtils::EvalEaseInOut(float32 t)
{
    float32 u = Clamp01Curve(t);
    return u < 0.5f ? (4.0f * u * u * u) : (1.0f - powf(-2.0f * u + 2.0f, 3.0f) * 0.5f);
}

float32 CurveUtils::EvalEaseOutBack(float32 t)
{
    float32 u = Clamp01Curve(t);
    const float32 c1 = 1.70158f;
    const float32 c3 = c1 + 1.0f;
    float32 x = u - 1.0f;
    return 1.0f + c3 * x * x * x + c1 * x * x;
}

float32 CurveUtils::EvalBell(float32 t)
{
    float32 u = Clamp01Curve(t);
    return sinf(u * 3.14159265f);
}

float32 CurveUtils::EvalDecayExp(float32 t, float32 rate)
{
    float32 u = Clamp01Curve(t);
    return expf(-rate * u);
}

float32 CurveUtils::GetMinTime(const TECurveFloat &curve)
{
    return curve.Keys.IsEmpty() ? 0.0f : curve.Keys[0].Time;
}

float32 CurveUtils::GetMaxTime(const TECurveFloat &curve)
{
    return curve.Keys.IsEmpty() ? 0.0f : curve.Keys[curve.Keys.Size() - 1].Time;
}

TEVector2 CurveUtils::GetTimeRange(const TECurveFloat &curve)
{
    return TEVector2(GetMinTime(curve), GetMaxTime(curve));
}

TEVector2 CurveUtils::GetValueRange(const TECurveFloat &curve)
{
    if (curve.Keys.IsEmpty())
        return TEVector2(0.0f, 0.0f);
    float32 vMin = curve.Keys[0].Value;
    float32 vMax = curve.Keys[0].Value;
    for (size_t i = 1; i < curve.Keys.Size(); ++i)
    {
        if (curve.Keys[i].Value < vMin)
            vMin = curve.Keys[i].Value;
        if (curve.Keys[i].Value > vMax)
            vMax = curve.Keys[i].Value;
    }
    return TEVector2(vMin, vMax);
}

int32 CurveUtils::GetKeyCount(const TECurveFloat &curve)
{
    return TECast<int32>(curve.Keys.Size());
}

void CurveUtils::AddKey(TECurveFloat &curve, float32 time, float32 value, ECurveInterpMode mode,
                        float32 arriveTangent, float32 leaveTangent)
{
    curve.AddKey(time, value, mode, arriveTangent, leaveTangent);
}

bool CurveUtils::RemoveKey(TECurveFloat &curve, int32 keyIndex)
{
    if (keyIndex < 0 || keyIndex >= TECast<int32>(curve.Keys.Size()))
        return false;
    curve.Keys.RemoveAt(TECast<size_t>(keyIndex));
    return true;
}

void CurveUtils::Clear(TECurveFloat &curve)
{
    curve.Clear();
}

void CurveUtils::SetExtrapolation(TECurveFloat &curve, ECurveExtrapolation mode)
{
    curve.Extrapolation = mode;
}

void CurveUtils::ComputeAutoTangents(TECurveFloat &curve)
{
    const size_t n = curve.Keys.Size();
    if (n < 2)
        return;

    for (size_t i = 0; i < n; ++i)
    {
        TECurveKey &k = curve.Keys[i];
        if (k.InterpMode != ECurveInterpMode::CubicBezier || k.TangentMode != ECurveTangentMode::Auto)
            continue;

        if (i == 0)
        {
            float32 dt = curve.Keys[1].Time - k.Time;
            float32 slope = (dt > 0.00001f) ? ((curve.Keys[1].Value - k.Value) / dt) : 0.0f;
            k.ArriveTangent = slope;
            k.LeaveTangent = slope;
        }
        else if (i == n - 1)
        {
            float32 dt = k.Time - curve.Keys[i - 1].Time;
            float32 slope = (dt > 0.00001f) ? ((k.Value - curve.Keys[i - 1].Value) / dt) : 0.0f;
            k.ArriveTangent = slope;
            k.LeaveTangent = slope;
        }
        else
        {
            float32 dt = curve.Keys[i + 1].Time - curve.Keys[i - 1].Time;
            float32 slope = (dt > 0.00001f) ? ((curve.Keys[i + 1].Value - curve.Keys[i - 1].Value) / dt) : 0.0f;
            k.ArriveTangent = slope;
            k.LeaveTangent = slope;
        }
    }
}
