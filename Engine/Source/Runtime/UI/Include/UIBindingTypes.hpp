#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "Reflection/TEReflection.hpp"

/**
 * Pure-POD conversion / operation applied when pushing a reflected ECS component
 * property or HUDDataStoreComponent field into a Gameplay HUD target component.
 */
TE_ENUM()
enum class EUIBindingOp : uint8_t
{
    Direct = 0,
    ToText,
    FormatText,    // Uses FormatParam e.g. "{0} HP" or "{0}%"
    InvertBool,    // !b
    BoolToVisible, // bool -> Visible
    Normalize,     // val / ParamA (defaults to 100.0f)
    Negate,        // -val
    ScaleOffset,   // val * ParamA + ParamB
    Clamp          // Clamp(val, ParamA, ParamB)
};

inline const char *UIBindingOpToString(EUIBindingOp op)
{
    switch (op)
    {
    case EUIBindingOp::Direct:
        return "Direct";
    case EUIBindingOp::ToText:
        return "ToText";
    case EUIBindingOp::FormatText:
        return "FormatText";
    case EUIBindingOp::InvertBool:
        return "InvertBool";
    case EUIBindingOp::BoolToVisible:
        return "BoolToVisible";
    case EUIBindingOp::Normalize:
        return "Normalize";
    case EUIBindingOp::Negate:
        return "Negate";
    case EUIBindingOp::ScaleOffset:
        return "ScaleOffset";
    case EUIBindingOp::Clamp:
        return "Clamp";
    default:
        return "Direct";
    }
}

inline EUIBindingOp UIBindingOpFromString(const TEString &s)
{
    if (s == "ToText")
        return EUIBindingOp::ToText;
    if (s == "FormatText")
        return EUIBindingOp::FormatText;
    if (s == "InvertBool")
        return EUIBindingOp::InvertBool;
    if (s == "BoolToVisible")
        return EUIBindingOp::BoolToVisible;
    if (s == "Normalize")
        return EUIBindingOp::Normalize;
    if (s == "Negate")
        return EUIBindingOp::Negate;
    if (s == "ScaleOffset")
        return EUIBindingOp::ScaleOffset;
    if (s == "Clamp")
        return EUIBindingOp::Clamp;
    return EUIBindingOp::Direct;
}

TE_STRUCT()
struct TE_API UIBindingEntry
{
    GENERATED_BODY(UIBindingEntry)

    TE_PROPERTY(DisplayName = "Target Property", Category = "Binding")
    TEString TargetProperty; // e.g. "Text", "Value", "Percent", "Visible", "Label", or "CompName.PropName"

    TE_PROPERTY(DisplayName = "Source Component", Category = "Binding")
    TEString SourceComponent; // Optional reflected ECS component name; empty = HUDDataStoreComponent

    TE_PROPERTY(DisplayName = "Source Field", Category = "Binding")
    TEString SourceField; // Reflected property name or "StoreName.Field" / local variable name

    TE_PROPERTY(DisplayName = "Two Way", Category = "Binding")
    bool TwoWay = false;

    TE_PROPERTY(DisplayName = "Operation", Category = "Binding")
    EUIBindingOp Op = EUIBindingOp::Direct;

    TE_PROPERTY(DisplayName = "Format Param", Category = "Binding")
    TEString FormatParam; // Format string for FormatText, e.g. "{0} HP"

    TE_PROPERTY(DisplayName = "Param A", Category = "Binding")
    float ParamA = 100.0f; // Scale / Denominator / ClampMin

    TE_PROPERTY(DisplayName = "Param B", Category = "Binding")
    float ParamB = 0.0f; // Offset / ClampMax
};
