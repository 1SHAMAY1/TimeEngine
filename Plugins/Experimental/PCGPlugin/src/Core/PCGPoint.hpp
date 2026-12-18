#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

enum class PCGAttributeType
{
    Float,
    Int,
    String,
    Vec2,
    Vec3,
    Vec4,
    Bool
};

struct PCGAttributeValue
{
    PCGAttributeType Type = PCGAttributeType::Float;
    float FloatVal = 0.0f;
    int IntVal = 0;
    TEString StringVal;
    TEVector2 Vec2Val = {0.0f, 0.0f};
    TEVector Vec3Val = {0.0f, 0.0f, 0.0f};
    TEVector4 Vec4Val = {0.0f, 0.0f, 0.0f, 0.0f};
    bool BoolVal = false;

    PCGAttributeValue() : Type(PCGAttributeType::Float), FloatVal(0.0f) {}
    PCGAttributeValue(float v) : Type(PCGAttributeType::Float), FloatVal(v) {}
    PCGAttributeValue(int v) : Type(PCGAttributeType::Int), IntVal(v) {}
    PCGAttributeValue(const TEString &v) : Type(PCGAttributeType::String), StringVal(v) {}
    PCGAttributeValue(const TEVector2 &v) : Type(PCGAttributeType::Vec2), Vec2Val(v) {}
    PCGAttributeValue(const TEVector &v) : Type(PCGAttributeType::Vec3), Vec3Val(v) {}
    PCGAttributeValue(const TEVector4 &v) : Type(PCGAttributeType::Vec4), Vec4Val(v) {}
    PCGAttributeValue(bool v) : Type(PCGAttributeType::Bool), BoolVal(v) {}

    float AsFloat() const
    {
        if (Type == PCGAttributeType::Float)
            return FloatVal;
        if (Type == PCGAttributeType::Int)
            return TECast<float>(IntVal);
        return 0.0f;
    }

    int AsInt() const
    {
        if (Type == PCGAttributeType::Int)
            return IntVal;
        if (Type == PCGAttributeType::Float)
            return TECast<int>(FloatVal);
        return 0;
    }

    TEString AsString() const
    {
        if (Type == PCGAttributeType::String)
            return StringVal;
        return "";
    }
};

struct PCGPoint
{
    TEVector Position = {0.0f, 0.0f, 0.0f};
    TEQuat Rotation = TEQuat(0.0f, 0.0f, 0.0f, 1.0f);
    TEVector Scale = {1.0f, 1.0f, 1.0f};
    TEVector4 Color = {1.0f, 1.0f, 1.0f, 1.0f};

    float Density = 1.0f;
    float BoundsRadius = 0.5f;
    uint32_t Seed = 0;
    uint64_t ID = 0;

    TEMap<TEString, PCGAttributeValue> Attributes;

    PCGPoint() = default;
    PCGPoint(const TEVector &pos, float density = 1.0f, float radius = 0.5f)
        : Position(pos), Density(density), BoundsRadius(radius)
    {
    }

    void SetAttribute(const TEString &key, const PCGAttributeValue &val) { Attributes[key] = val; }

    const PCGAttributeValue *GetAttribute(const TEString &key) const { return Attributes.Find(key); }

    bool HasAttribute(const TEString &key) const { return Attributes.Find(key) != nullptr; }
};
