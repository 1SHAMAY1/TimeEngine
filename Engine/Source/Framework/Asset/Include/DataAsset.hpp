#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "Reflection/TEReflection.hpp"

enum class EDataPropertyType : uint8_t
{
    Int,
    Int64,
    Float,
    Double,
    Bool,
    String,
    Vector2,
    Vector3,
    Vector4,
    Color,
    AssetHandle,
    ObjectRef,
    Enum,
    Struct,
    ClassRef,
    Array,
    Map,
    Set
};

struct DataPropertyValue;
struct DataComplexPayload;

struct TE_API DataPropertyValue
{
    EDataPropertyType Type = EDataPropertyType::String;
    TEContainerKind Container = TEContainerKind::Single;
    TETypeId TypeId = TE_INVALID_TYPE_ID;

    union
    {
        int32_t IntVal;
        int64_t Int64Val;
        float FloatVal;
        double DoubleVal;
        bool BoolVal;
        TEVector2 Vec2Val;
        TEVector Vec3Val;
        TEVector4 Vec4Val;
        TEColor ColorVal;
        AssetHandle HandleVal;
        int64_t EnumVal;
    };

    // Lazily allocated only for String, Enum name, Struct fields, ClassRef, Array, or explicit TypeName.
    TERef<DataComplexPayload> Complex;

    DataPropertyValue()
        : Type(EDataPropertyType::String), Container(TEContainerKind::Single), TypeId(TE_INVALID_TYPE_ID), Int64Val(0)
    {
    }

    DataComplexPayload &EnsureComplex();

    TEString GetTypeName() const;
    void SetTypeName(const TEString &typeName);
    TETypeId GetTypeId() const;
    TETypeId GetKeyTypeId() const;
    void *GetDataPtr();

    const TEString &GetStringVal() const;
    void SetStringVal(const TEString &s);

    const TEString &GetEnumName() const;
    void SetEnumName(const TEString &s);

    const TEString &GetClassRefName() const;
    void SetClassRefName(const TEString &s);

    TEMap<TEString, DataPropertyValue> &EnsureStructFields();
    const TEMap<TEString, DataPropertyValue> *GetStructFields() const;

    TEArray<DataPropertyValue> &EnsureArrayElements();
    const TEArray<DataPropertyValue> *GetArrayElements() const;

    TEArray<TEPair<DataPropertyValue, DataPropertyValue>> &EnsureMapEntries();
    const TEArray<TEPair<DataPropertyValue, DataPropertyValue>> *GetMapEntries() const;

    TEArray<DataPropertyValue> &EnsureSetElements();
    const TEArray<DataPropertyValue> *GetSetElements() const;

    const TEString &GetKeyTypeName() const;
    void SetKeyTypeName(const TEString &keyType);

    TEString ToString() const;
    static DataPropertyValue FromString(EDataPropertyType type, const TEString &str, const TEString &typeName = "");
    static DataPropertyValue CreateDefaultForType(const TEString &typeName,
                                                  TEContainerKind container = TEContainerKind::Single,
                                                  const TEString &keyTypeName = "String");
    static TEString DefaultTypeName(EDataPropertyType type);
    static EDataPropertyType TypeFromTypeName(const TEString &typeName);
};

struct TE_API DataComplexPayload
{
    TEString StringVal;
    TEString TypeName;
    TEString KeyTypeName;
    TEString EnumName;
    TEString ClassRefName;
    TEMap<TEString, DataPropertyValue> StructFields;
    TEArray<DataPropertyValue> ArrayElements;
    TEArray<TEPair<DataPropertyValue, DataPropertyValue>> MapEntries;
    TEArray<DataPropertyValue> SetElements;
};

inline DataComplexPayload &DataPropertyValue::EnsureComplex()
{
    if (!Complex)
        Complex = CreateRef<DataComplexPayload>();
    return *Complex;
}

inline TEString DataPropertyValue::GetTypeName() const
{
    if (Complex && !Complex->TypeName.IsEmpty())
        return Complex->TypeName;
    if (TypeId != TE_INVALID_TYPE_ID)
        return TEReflectionRegistry::Get().GetTypeName(TypeId);
    return DefaultTypeName(Type);
}

inline void DataPropertyValue::SetTypeName(const TEString &typeName)
{
    if (!typeName.IsEmpty())
    {
        TypeId = TEReflectionRegistry::Get().InternTypeId(typeName);
        EnsureComplex().TypeName = typeName;
    }
}

inline TETypeId DataPropertyValue::GetTypeId() const
{
    if (TypeId != TE_INVALID_TYPE_ID)
        return TypeId;
    const TEString name = GetTypeName();
    return name.IsEmpty() ? TE_INVALID_TYPE_ID : TEReflectionRegistry::Get().InternTypeId(name);
}

inline TETypeId DataPropertyValue::GetKeyTypeId() const
{
    const TEString keyName = GetKeyTypeName();
    return keyName.IsEmpty() ? TE_INVALID_TYPE_ID : TEReflectionRegistry::Get().InternTypeId(keyName);
}

inline void *DataPropertyValue::GetDataPtr()
{
    if (Container == TEContainerKind::Array || Type == EDataPropertyType::Array)
        return &EnsureArrayElements();
    if (Container == TEContainerKind::Map || Type == EDataPropertyType::Map)
        return &EnsureMapEntries();
    if (Container == TEContainerKind::Set || Type == EDataPropertyType::Set)
        return &EnsureSetElements();

    switch (Type)
    {
    case EDataPropertyType::Int:
        return &IntVal;
    case EDataPropertyType::Int64:
        return &Int64Val;
    case EDataPropertyType::Float:
        return &FloatVal;
    case EDataPropertyType::Double:
        return &DoubleVal;
    case EDataPropertyType::Bool:
        return &BoolVal;
    case EDataPropertyType::String:
        return &EnsureComplex().StringVal;
    case EDataPropertyType::Vector2:
        return &Vec2Val;
    case EDataPropertyType::Vector3:
        return &Vec3Val;
    case EDataPropertyType::Vector4:
        return &Vec4Val;
    case EDataPropertyType::Color:
        return &ColorVal;
    case EDataPropertyType::AssetHandle:
    case EDataPropertyType::ObjectRef:
        return &HandleVal;
    case EDataPropertyType::Enum:
        return &EnumVal;
    case EDataPropertyType::Struct:
        return &EnsureStructFields();
    case EDataPropertyType::ClassRef:
        return &EnsureComplex().ClassRefName;
    case EDataPropertyType::Array:
        return &EnsureArrayElements();
    case EDataPropertyType::Map:
        return &EnsureMapEntries();
    case EDataPropertyType::Set:
        return &EnsureSetElements();
    }
    return &EnsureComplex().StringVal;
}

inline const TEString &DataPropertyValue::GetStringVal() const
{
    static const TEString s_Empty = "";
    return Complex ? Complex->StringVal : s_Empty;
}
inline void DataPropertyValue::SetStringVal(const TEString &s) { EnsureComplex().StringVal = s; }

inline const TEString &DataPropertyValue::GetEnumName() const
{
    static const TEString s_Empty = "";
    return Complex ? Complex->EnumName : s_Empty;
}
inline void DataPropertyValue::SetEnumName(const TEString &s) { EnsureComplex().EnumName = s; }

inline const TEString &DataPropertyValue::GetClassRefName() const
{
    static const TEString s_Empty = "";
    return Complex ? Complex->ClassRefName : s_Empty;
}
inline void DataPropertyValue::SetClassRefName(const TEString &s) { EnsureComplex().ClassRefName = s; }

inline TEMap<TEString, DataPropertyValue> &DataPropertyValue::EnsureStructFields()
{
    return EnsureComplex().StructFields;
}
inline const TEMap<TEString, DataPropertyValue> *DataPropertyValue::GetStructFields() const
{
    return Complex ? &Complex->StructFields : nullptr;
}

inline TEArray<DataPropertyValue> &DataPropertyValue::EnsureArrayElements() { return EnsureComplex().ArrayElements; }
inline const TEArray<DataPropertyValue> *DataPropertyValue::GetArrayElements() const
{
    return Complex ? &Complex->ArrayElements : nullptr;
}

inline TEArray<TEPair<DataPropertyValue, DataPropertyValue>> &DataPropertyValue::EnsureMapEntries()
{
    return EnsureComplex().MapEntries;
}
inline const TEArray<TEPair<DataPropertyValue, DataPropertyValue>> *DataPropertyValue::GetMapEntries() const
{
    return Complex ? &Complex->MapEntries : nullptr;
}

inline TEArray<DataPropertyValue> &DataPropertyValue::EnsureSetElements() { return EnsureComplex().SetElements; }
inline const TEArray<DataPropertyValue> *DataPropertyValue::GetSetElements() const
{
    return Complex ? &Complex->SetElements : nullptr;
}

inline const TEString &DataPropertyValue::GetKeyTypeName() const
{
    static const TEString s_Default = "String";
    return (Complex && !Complex->KeyTypeName.IsEmpty()) ? Complex->KeyTypeName : s_Default;
}
inline void DataPropertyValue::SetKeyTypeName(const TEString &keyType) { EnsureComplex().KeyTypeName = keyType; }

TE_CLASS()
class TE_API DataAsset
{
public:
    GENERATED_BODY(DataAsset)

    DataAsset();
    explicit DataAsset(const TEString &name, const TEString &typeName = "DataAsset");
    virtual ~DataAsset() = default;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    virtual bool LoadFromFile(const TEString &path);
    virtual bool SaveToFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

    // Data Asset Property System
    void SetDataAssetTypeName(const TEString &typeName) { m_DataAssetTypeName = typeName; }
    const TEString &GetDataAssetTypeName() const { return m_DataAssetTypeName; }

    bool HasProperty(const TEString &propName) const;
    void SetProperty(const TEString &propName, const DataPropertyValue &value);
    DataPropertyValue GetProperty(const TEString &propName) const;
    const TEMap<TEString, DataPropertyValue> &GetAllProperties() const { return m_Properties; }
    TEMap<TEString, DataPropertyValue> &GetAllProperties() { return m_Properties; }
    void RemoveProperty(const TEString &propName);
    void ClearProperties() { m_Properties.Clear(); }

    // Typed Property Access Helpers
    int GetInt(const TEString &propName, int defaultVal = 0) const;
    void SetInt(const TEString &propName, int val);

    int64_t GetInt64(const TEString &propName, int64_t defaultVal = 0) const;
    void SetInt64(const TEString &propName, int64_t val);

    float GetFloat(const TEString &propName, float defaultVal = 0.0f) const;
    void SetFloat(const TEString &propName, float val);

    double GetDouble(const TEString &propName, double defaultVal = 0.0) const;
    void SetDouble(const TEString &propName, double val);

    bool GetBool(const TEString &propName, bool defaultVal = false) const;
    void SetBool(const TEString &propName, bool val);

    TEString GetString(const TEString &propName, const TEString &defaultVal = "") const;
    void SetString(const TEString &propName, const TEString &val);

    TEVector2 GetVector2(const TEString &propName, const TEVector2 &defaultVal = {0.0f, 0.0f}) const;
    void SetVector2(const TEString &propName, const TEVector2 &val);

    TEVector4 GetVector4(const TEString &propName, const TEVector4 &defaultVal = {0.0f, 0.0f, 0.0f, 0.0f}) const;
    void SetVector4(const TEString &propName, const TEVector4 &val);

    TEColor GetColor(const TEString &propName, const TEColor &defaultVal = {1.0f, 1.0f, 1.0f, 1.0f}) const;
    void SetColor(const TEString &propName, const TEColor &val);

    AssetHandle GetAssetHandle(const TEString &propName, AssetHandle defaultVal = 0) const;
    void SetAssetHandle(const TEString &propName, AssetHandle val);

    // Extended Typed Helpers (Enum, Struct, Array, ClassRef)
    int64_t GetEnumValue(const TEString &propName, int64_t defaultVal = 0) const;
    TEString GetEnumName(const TEString &propName, const TEString &defaultVal = "") const;
    void SetEnum(const TEString &propName, const TEString &enumTypeName, int64_t value, const TEString &entryName = "");

    const TEMap<TEString, DataPropertyValue> *GetStructFields(const TEString &propName) const;
    bool GetStructField(const TEString &propName, const TEString &fieldName, DataPropertyValue &outVal) const;
    void SetStructField(const TEString &propName, const TEString &structTypeName, const TEString &fieldName,
                        const DataPropertyValue &val);

    const TEArray<DataPropertyValue> *GetArray(const TEString &propName) const;
    void SetArray(const TEString &propName, const TEString &elementTypeName,
                  const TEArray<DataPropertyValue> &elements);

    TEString GetClassRefName(const TEString &propName, const TEString &defaultVal = "") const;
    void SetClassRef(const TEString &propName, const TEString &baseClassName, const TEString &selectedClassName);

    // TimeEngine Native Text (Key-Value + |) Helpers
    virtual TEString SerializeRowString() const;
    virtual bool DeserializeRowString(const TEString &rowStr);

protected:
    TEString m_Name = "NewDataAsset";
    TEString m_DataAssetTypeName = "DataAsset";
    TEMap<TEString, DataPropertyValue> m_Properties;
};
