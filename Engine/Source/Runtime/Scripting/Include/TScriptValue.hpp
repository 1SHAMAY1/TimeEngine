#pragma once

#include "MathUtils.hpp"

struct TScriptEntityRef
{
    uint64_t entityID = 0;

    bool operator==(const TScriptEntityRef &other) const { return entityID == other.entityID; }
    bool operator!=(const TScriptEntityRef &other) const { return entityID != other.entityID; }
};

enum class EScriptValueType : uint8_t
{
    Nil,
    Bool,
    Number,
    String,
    Vec2,
    Entity
};

struct TE_API TScriptValue
{
    EScriptValueType type = EScriptValueType::Nil;
    union
    {
        bool boolVal;
        double numberVal;
        TEVector2 vec2Val;
        TScriptEntityRef entityVal;
    };
    TEString stringVal;

    TScriptValue() : type(EScriptValueType::Nil), numberVal(0.0) {}
    TScriptValue(bool b) : type(EScriptValueType::Bool), boolVal(b) {}
    TScriptValue(double n) : type(EScriptValueType::Number), numberVal(n) {}
    TScriptValue(int n) : type(EScriptValueType::Number), numberVal(static_cast<double>(n)) {}
    TScriptValue(const TEString &s) : type(EScriptValueType::String), stringVal(s) {}
    TScriptValue(TEVector2 v) : type(EScriptValueType::Vec2), vec2Val(v) {}
    TScriptValue(TScriptEntityRef e) : type(EScriptValueType::Entity), entityVal(e) {}

    static TScriptValue Nil() { return TScriptValue(); }
    static TScriptValue Bool(bool b) { return TScriptValue(b); }
    static TScriptValue Number(double n) { return TScriptValue(n); }
    static TScriptValue String(const TEString &s) { return TScriptValue(s); }
    static TScriptValue Vec2(TEVector2 v) { return TScriptValue(v); }
    static TScriptValue Entity(uint64_t id) { return TScriptValue(TScriptEntityRef{id}); }

    bool IsNil() const { return type == EScriptValueType::Nil; }
    bool IsBool() const { return type == EScriptValueType::Bool; }
    bool IsNumber() const { return type == EScriptValueType::Number; }
    bool IsString() const { return type == EScriptValueType::String; }
    bool IsVec2() const { return type == EScriptValueType::Vec2; }
    bool IsEntity() const { return type == EScriptValueType::Entity; }

    bool AsBool() const { return type == EScriptValueType::Bool ? boolVal : false; }
    double AsNumber() const { return type == EScriptValueType::Number ? numberVal : 0.0; }
    TEString AsString() const { return type == EScriptValueType::String ? stringVal : TEString(); }
    TEVector2 AsVec2() const { return type == EScriptValueType::Vec2 ? vec2Val : TEVector2{0.0f, 0.0f}; }
    TScriptEntityRef AsEntity() const { return type == EScriptValueType::Entity ? entityVal : TScriptEntityRef{0}; }

    bool IsTruthy() const;
    TEString ToString() const;

    bool operator==(const TScriptValue &other) const;
    bool operator!=(const TScriptValue &other) const { return !(*this == other); }
};
