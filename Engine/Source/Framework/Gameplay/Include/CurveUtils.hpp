#pragma once

#include "Math/TECurve.hpp"
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_CLASS()
class CurveUtils
{
public:
    TE_FUNCTION(Static, Public)
    static float32 SampleFloatCurveAsset(const TEString &assetPath, float32 time);

    TE_FUNCTION(Static, Public)
    static TEVector SampleVectorCurveAsset(const TEString &assetPath, float32 time);

    TE_FUNCTION(Static, Public)
    static TEColor SampleColorCurveAsset(const TEString &assetPath, float32 time);

    TE_FUNCTION(Static, Public)
    static float32 EvalLinear(float32 t, float32 a, float32 b);

    TE_FUNCTION(Static, Public)
    static float32 EvalSmoothStep(float32 t);

    TE_FUNCTION(Static, Public)
    static float32 EvalEaseInOut(float32 t);

    TE_FUNCTION(Static, Public)
    static float32 EvalEaseOutBack(float32 t);

    TE_FUNCTION(Static, Public)
    static float32 EvalBell(float32 t);

    TE_FUNCTION(Static, Public)
    static float32 EvalDecayExp(float32 t, float32 rate = 4.0f);

    // Time/Value Range Helpers
    static float32 GetMinTime(const TECurveFloat &curve);
    static float32 GetMaxTime(const TECurveFloat &curve);
    static TEVector2 GetTimeRange(const TECurveFloat &curve);
    static TEVector2 GetValueRange(const TECurveFloat &curve);
    static int32 GetKeyCount(const TECurveFloat &curve);

    // Runtime Mutation & Tangent Helpers
    static void AddKey(TECurveFloat &curve, float32 time, float32 value,
                       ECurveInterpMode mode = ECurveInterpMode::Linear,
                       float32 arriveTangent = 0.0f, float32 leaveTangent = 0.0f);
    static bool RemoveKey(TECurveFloat &curve, int32 keyIndex);
    static void Clear(TECurveFloat &curve);
    static void SetExtrapolation(TECurveFloat &curve, ECurveExtrapolation mode);
    static void ComputeAutoTangents(TECurveFloat &curve);
};
