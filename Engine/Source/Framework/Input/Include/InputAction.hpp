#pragma once
#include "PreRequisites.h"
#include "MathUtils.hpp"

enum class EInputActionValueType
{
    Digital, // bool
    Axis1D,  // float
    Axis2D   // TEVector2
};

struct InputActionValue
{
    EInputActionValueType Type = EInputActionValueType::Digital;
    union
    {
        bool BoolVal;
        float FloatVal;
        TEVector2 Vector2Val;
    };

    InputActionValue() : Type(EInputActionValueType::Digital), BoolVal(false) {}
    InputActionValue(bool val) : Type(EInputActionValueType::Digital), BoolVal(val) {}
    InputActionValue(float val) : Type(EInputActionValueType::Axis1D), FloatVal(val) {}
    InputActionValue(const TEVector2 &val) : Type(EInputActionValueType::Axis2D), Vector2Val(val) {}

    bool GetDigital() const { return (Type == EInputActionValueType::Digital) ? BoolVal : (FloatVal != 0.0f); }
    float GetAxis1D() const { return (Type == EInputActionValueType::Axis1D) ? FloatVal : (BoolVal ? 1.0f : 0.0f); }
    TEVector2 GetAxis2D() const
    {
        return (Type == EInputActionValueType::Axis2D) ? Vector2Val : TEVector2(GetAxis1D(), 0.0f);
    }
};

class InputAction
{
public:
    TEString Name;
    EInputActionValueType ValueType;

    InputAction() = default;
    InputAction(const TEString &name, EInputActionValueType type) : Name(name), ValueType(type) {}
};
