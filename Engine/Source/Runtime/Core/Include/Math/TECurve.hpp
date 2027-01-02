#pragma once

#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_ENUM()
enum class ECurveInterpMode : uint8
{
    Constant = 0,
    Linear,
    CubicBezier
};

TE_ENUM()
enum class ECurveExtrapolation : uint8
{
    Clamp = 0,
    Loop,
    PingPong
};

TE_ENUM()
enum class ECurveTangentMode : uint8
{
    Auto = 0,
    Aligned,
    Broken
};

struct TECurveKey
{
    float32 Time = 0.0f;
    float32 Value = 0.0f;
    float32 ArriveTangent = 0.0f;
    float32 LeaveTangent = 0.0f;
    ECurveInterpMode InterpMode = ECurveInterpMode::Linear;
    ECurveTangentMode TangentMode = ECurveTangentMode::Aligned;
};

// =========================================================================
// Core Math Curves (Zero-Allocation O(log N) Evaluation)
// =========================================================================
struct TE_API TECurveFloat
{
    TEArray<TECurveKey> Keys;
    ECurveExtrapolation Extrapolation = ECurveExtrapolation::Clamp;

    void Clear();
    void AddKey(float32 time, float32 value, ECurveInterpMode mode = ECurveInterpMode::Linear,
                float32 arriveTangent = 0.0f, float32 leaveTangent = 0.0f);
    void SortKeys();
    float32 Evaluate(float32 time) const;
    float32 EvaluateNormalized(float32 alpha) const;
    bool IsEmpty() const { return Keys.IsEmpty(); }
};

struct TE_API TECurveVector
{
    TECurveFloat X;
    TECurveFloat Y;
    TECurveFloat Z;

    void Clear();
    void AddKey(float32 time, const TEVector &value, ECurveInterpMode mode = ECurveInterpMode::Linear);
    TEVector Evaluate(float32 time) const;
    TEVector EvaluateNormalized(float32 alpha) const;
};

struct TE_API TECurveColor
{
    TECurveFloat R;
    TECurveFloat G;
    TECurveFloat B;
    TECurveFloat A;

    void Clear();
    void AddKey(float32 time, const TEColor &value, ECurveInterpMode mode = ECurveInterpMode::Linear);
    TEColor Evaluate(float32 time) const;
    TEColor EvaluateNormalized(float32 alpha) const;
};

// =========================================================================
// Layer 1: Standalone Curve Assets (UE5 UCurve* Equivalent — .teasset)
// =========================================================================
struct TE_API TECurveFloatAsset
{
    TEString Name = "UntitledCurveFloat";
    TECurveFloat Curve;

    bool SaveToFile(const TEString &filePath) const;
    bool LoadFromFile(const TEString &filePath);
};

struct TE_API TECurveVectorAsset
{
    TEString Name = "UntitledCurveVector";
    TECurveVector Curve;

    bool SaveToFile(const TEString &filePath) const;
    bool LoadFromFile(const TEString &filePath);
};

struct TE_API TECurveColorAsset
{
    TEString Name = "UntitledCurveColor";
    TECurveColor Curve;

    bool SaveToFile(const TEString &filePath) const;
    bool LoadFromFile(const TEString &filePath);
};

// =========================================================================
// Layer 2: Inline/External Runtime Curve Structs (UE5 FRuntime*Curve)
// =========================================================================
struct TERuntimeFloatCurve
{
    TECurveFloat EditorCurveData;
    TEString ExternalCurvePath;
    TERef<TECurveFloatAsset> ExternalCurve;

    float32 Evaluate(float32 time) const
    {
        if (ExternalCurve)
            return ExternalCurve->Curve.Evaluate(time);
        return EditorCurveData.Evaluate(time);
    }
};

struct TERuntimeVectorCurve
{
    TECurveVector EditorCurveData;
    TEString ExternalCurvePath;
    TERef<TECurveVectorAsset> ExternalCurve;

    TEVector Evaluate(float32 time) const
    {
        if (ExternalCurve)
            return ExternalCurve->Curve.Evaluate(time);
        return EditorCurveData.Evaluate(time);
    }
};

struct TERuntimeColorCurve
{
    TECurveColor EditorCurveData;
    TEString ExternalCurvePath;
    TERef<TECurveColorAsset> ExternalCurve;

    TEColor Evaluate(float32 time) const
    {
        if (ExternalCurve)
            return ExternalCurve->Curve.Evaluate(time);
        return EditorCurveData.Evaluate(time);
    }
};

// Register all Curve & Runtime Curve types via TE_NATIVE_TYPE
TE_NATIVE_TYPE(TECurveFloat)
TE_NATIVE_TYPE(TECurveVector)
TE_NATIVE_TYPE(TECurveColor)
TE_NATIVE_TYPE(TERuntimeFloatCurve)
TE_NATIVE_TYPE(TERuntimeVectorCurve)
TE_NATIVE_TYPE(TERuntimeColorCurve)
