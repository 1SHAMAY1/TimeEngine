#pragma once

#include "MathUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/SmartPointers.hpp"
#include "Reflection/TETypeIds.hpp"

struct TScriptEntityRef
{
    uint64_t entityID = 0;

    bool operator==(const TScriptEntityRef &other) const { return entityID == other.entityID; }
    bool operator!=(const TScriptEntityRef &other) const { return entityID != other.entityID; }
};

struct TScriptTypedHandle
{
    uint64_t id = 0;
    TETypeId typeId = TE_INVALID_TYPE_ID;

    bool operator==(const TScriptTypedHandle &other) const { return id == other.id && typeId == other.typeId; }
    bool operator!=(const TScriptTypedHandle &other) const { return !(*this == other); }
};

enum class EScriptValueType : uint8_t
{
    Nil,
    Bool,
    Number,
    String,
    Vec2,
    Vec3,
    Vec4,
    Color,
    Entity,
    AssetRef,
    ObjectRef,
    Array,
    Map,
    Set,
    Struct
};

struct TScriptValue;
struct TScriptComplexPayload;

struct TE_API TScriptValue
{
    EScriptValueType type = EScriptValueType::Nil;
    union
    {
        bool boolVal;
        double numberVal;
        TEVector2 vec2Val;
        TEVector vec3Val;
        TEVector4 vec4Val;
        TScriptEntityRef entityVal;
        TScriptTypedHandle handleVal;
    };
    TERef<TScriptComplexPayload> complex;

    TScriptValue() : type(EScriptValueType::Nil), numberVal(0.0) {}
    TScriptValue(bool b) : type(EScriptValueType::Bool), boolVal(b) {}
    TScriptValue(double n) : type(EScriptValueType::Number), numberVal(n) {}
    TScriptValue(int n) : type(EScriptValueType::Number), numberVal(static_cast<double>(n)) {}
    TScriptValue(const TEString &s);
    TScriptValue(TEVector2 v) : type(EScriptValueType::Vec2), vec2Val(v) {}
    TScriptValue(TEVector v) : type(EScriptValueType::Vec3), vec3Val(v) {}
    TScriptValue(TEVector4 v) : type(EScriptValueType::Vec4), vec4Val(v) {}
    TScriptValue(TScriptEntityRef e) : type(EScriptValueType::Entity), entityVal(e) {}

    static TScriptValue Nil() { return TScriptValue(); }
    static TScriptValue Bool(bool b) { return TScriptValue(b); }
    static TScriptValue Number(double n) { return TScriptValue(n); }
    static TScriptValue String(const TEString &s) { return TScriptValue(s); }
    static TScriptValue Vec2(TEVector2 v) { return TScriptValue(v); }
    static TScriptValue Vec3(TEVector v) { return TScriptValue(v); }
    static TScriptValue Vec4(TEVector4 v) { return TScriptValue(v); }
    static TScriptValue Color(TEVector4 rgba)
    {
        TScriptValue v;
        v.type = EScriptValueType::Color;
        v.vec4Val = rgba;
        return v;
    }
    static TScriptValue Entity(uint64_t id) { return TScriptValue(TScriptEntityRef{id}); }
    static TScriptValue AssetRef(uint64_t id, TETypeId typeId = TE_INVALID_TYPE_ID)
    {
        TScriptValue v;
        v.type = EScriptValueType::AssetRef;
        v.handleVal = {id, typeId};
        return v;
    }
    static TScriptValue ObjectRef(uint64_t id, TETypeId typeId = TE_INVALID_TYPE_ID)
    {
        TScriptValue v;
        v.type = EScriptValueType::ObjectRef;
        v.handleVal = {id, typeId};
        return v;
    }
    static TScriptValue Array(TETypeId elemTypeId = TE_INVALID_TYPE_ID);
    static TScriptValue Map(TETypeId keyTypeId = TE_INVALID_TYPE_ID, TETypeId valTypeId = TE_INVALID_TYPE_ID);
    static TScriptValue Set(TETypeId elemTypeId = TE_INVALID_TYPE_ID);
    static TScriptValue Struct(TETypeId structTypeId = TE_INVALID_TYPE_ID);

    TScriptComplexPayload &EnsureComplex();

    bool IsNil() const { return type == EScriptValueType::Nil; }
    bool IsBool() const { return type == EScriptValueType::Bool; }
    bool IsNumber() const { return type == EScriptValueType::Number; }
    bool IsString() const { return type == EScriptValueType::String; }
    bool IsVec2() const { return type == EScriptValueType::Vec2; }
    bool IsVec3() const { return type == EScriptValueType::Vec3; }
    bool IsVec4() const { return type == EScriptValueType::Vec4; }
    bool IsColor() const { return type == EScriptValueType::Color; }
    bool IsEntity() const { return type == EScriptValueType::Entity; }
    bool IsAssetRef() const { return type == EScriptValueType::AssetRef; }
    bool IsObjectRef() const { return type == EScriptValueType::ObjectRef; }
    bool IsArray() const { return type == EScriptValueType::Array; }
    bool IsMap() const { return type == EScriptValueType::Map; }
    bool IsSet() const { return type == EScriptValueType::Set; }
    bool IsStruct() const { return type == EScriptValueType::Struct; }

    bool AsBool() const { return type == EScriptValueType::Bool ? boolVal : false; }
    double AsNumber() const { return type == EScriptValueType::Number ? numberVal : 0.0; }
    const TEString &AsStringRef() const;
    TEString AsString() const;
    void SetString(const TEString &s);
    void SetString(TEString &&s);
    TEVector2 AsVec2() const { return type == EScriptValueType::Vec2 ? vec2Val : TEVector2{0.0f, 0.0f}; }
    TEVector AsVec3() const { return type == EScriptValueType::Vec3 ? vec3Val : TEVector{0.0f, 0.0f, 0.0f}; }
    TEVector4 AsVec4() const
    {
        return (type == EScriptValueType::Vec4 || type == EScriptValueType::Color) ? vec4Val
                                                                                   : TEVector4{0.0f, 0.0f, 0.0f, 0.0f};
    }
    TScriptEntityRef AsEntity() const { return type == EScriptValueType::Entity ? entityVal : TScriptEntityRef{0}; }
    TScriptTypedHandle AsHandle() const
    {
        return (type == EScriptValueType::AssetRef || type == EScriptValueType::ObjectRef)
                   ? handleVal
                   : TScriptTypedHandle{0, TE_INVALID_TYPE_ID};
    }

    TEArray<TScriptValue> *GetArray();
    const TEArray<TScriptValue> *GetArray() const;
    TEArray<TEPair<TScriptValue, TScriptValue>> *GetMapEntries();
    const TEArray<TEPair<TScriptValue, TScriptValue>> *GetMapEntries() const;
    TEArray<TScriptValue> *GetSetElements();
    const TEArray<TScriptValue> *GetSetElements() const;
    TEMap<TEString, TScriptValue> *GetStructFields();
    const TEMap<TEString, TScriptValue> *GetStructFields() const;

    bool MapContains(const TScriptValue &key) const;
    const TScriptValue *MapFind(const TScriptValue &key) const;
    void MapSet(const TScriptValue &key, const TScriptValue &value);
    bool MapRemove(const TScriptValue &key);

    bool SetContains(const TScriptValue &elem) const;
    bool SetAdd(const TScriptValue &elem);
    bool SetRemove(const TScriptValue &elem);

    bool IsTruthy() const;
    TEString ToString() const;

    bool operator==(const TScriptValue &other) const;
    bool operator!=(const TScriptValue &other) const { return !(*this == other); }
};

// Lazily allocated ONLY for String, Array, Map, Set, or Struct values.
// Primitives, Vec2, Vec3, Vec4, Color, Entity, AssetRef, and ObjectRef live inline (0 heap allocs).
struct TE_API TScriptComplexPayload
{
    TETypeId elementTypeId = TE_INVALID_TYPE_ID;
    TETypeId keyTypeId = TE_INVALID_TYPE_ID;
    TEString stringVal;
    TEArray<TScriptValue> arrayVal;
    TEArray<TEPair<TScriptValue, TScriptValue>> mapEntries;
    TEArray<TScriptValue> setElements;
    TEMap<TEString, TScriptValue> structFields;
};

inline TScriptComplexPayload &TScriptValue::EnsureComplex()
{
    if (!complex)
        complex = CreateRef<TScriptComplexPayload>();
    return *complex;
}

inline TScriptValue::TScriptValue(const TEString &s) : type(EScriptValueType::String), numberVal(0.0)
{
    EnsureComplex().stringVal = s;
}

inline const TEString &TScriptValue::AsStringRef() const
{
    static const TEString s_Empty;
    return (type == EScriptValueType::String && complex) ? complex->stringVal : s_Empty;
}

inline TEString TScriptValue::AsString() const
{
    return (type == EScriptValueType::String && complex) ? complex->stringVal : TEString();
}

inline void TScriptValue::SetString(const TEString &s)
{
    type = EScriptValueType::String;
    EnsureComplex().stringVal = s;
}

inline void TScriptValue::SetString(TEString &&s)
{
    type = EScriptValueType::String;
    EnsureComplex().stringVal = TEMove(s);
}

inline TEArray<TScriptValue> *TScriptValue::GetArray() { return (IsArray() && complex) ? &complex->arrayVal : nullptr; }
inline const TEArray<TScriptValue> *TScriptValue::GetArray() const
{
    return (IsArray() && complex) ? &complex->arrayVal : nullptr;
}
inline TEArray<TEPair<TScriptValue, TScriptValue>> *TScriptValue::GetMapEntries()
{
    return (IsMap() && complex) ? &complex->mapEntries : nullptr;
}
inline const TEArray<TEPair<TScriptValue, TScriptValue>> *TScriptValue::GetMapEntries() const
{
    return (IsMap() && complex) ? &complex->mapEntries : nullptr;
}
inline TEArray<TScriptValue> *TScriptValue::GetSetElements()
{
    return (IsSet() && complex) ? &complex->setElements : nullptr;
}
inline const TEArray<TScriptValue> *TScriptValue::GetSetElements() const
{
    return (IsSet() && complex) ? &complex->setElements : nullptr;
}
inline TEMap<TEString, TScriptValue> *TScriptValue::GetStructFields()
{
    return (IsStruct() && complex) ? &complex->structFields : nullptr;
}
inline const TEMap<TEString, TScriptValue> *TScriptValue::GetStructFields() const
{
    return (IsStruct() && complex) ? &complex->structFields : nullptr;
}
