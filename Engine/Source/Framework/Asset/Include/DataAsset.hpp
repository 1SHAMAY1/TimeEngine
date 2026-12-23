#pragma once

#include "Asset.hpp"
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

    DataComplexPayload &EnsureComplex()
    {
        if (!Complex)
            Complex = CreateRef<DataComplexPayload>();
        return *Complex;
    }

    TEString GetTypeName() const
    {
        if (Complex && !Complex->TypeName.IsEmpty())
            return Complex->TypeName;
        if (TypeId != TE_INVALID_TYPE_ID)
            return TEReflectionRegistry::Get().GetTypeName(TypeId);
        return DefaultTypeName(Type);
    }

    void SetTypeName(const TEString &typeName)
    {
        if (!typeName.IsEmpty())
        {
            TypeId = TEReflectionRegistry::Get().InternTypeId(typeName);
            EnsureComplex().TypeName = typeName;
        }
    }

    const TEString &GetStringVal() const
    {
        static const TEString s_Empty = "";
        return Complex ? Complex->StringVal : s_Empty;
    }
    void SetStringVal(const TEString &s) { EnsureComplex().StringVal = s; }

    const TEString &GetEnumName() const
    {
        static const TEString s_Empty = "";
        return Complex ? Complex->EnumName : s_Empty;
    }
    void SetEnumName(const TEString &s) { EnsureComplex().EnumName = s; }

    const TEString &GetClassRefName() const
    {
        static const TEString s_Empty = "";
        return Complex ? Complex->ClassRefName : s_Empty;
    }
    void SetClassRefName(const TEString &s) { EnsureComplex().ClassRefName = s; }

    TEMap<TEString, DataPropertyValue> &EnsureStructFields() { return EnsureComplex().StructFields; }
    const TEMap<TEString, DataPropertyValue> *GetStructFields() const
    {
        return Complex ? &Complex->StructFields : nullptr;
    }

    TEArray<DataPropertyValue> &EnsureArrayElements() { return EnsureComplex().ArrayElements; }
    const TEArray<DataPropertyValue> *GetArrayElements() const { return Complex ? &Complex->ArrayElements : nullptr; }

    TEArray<TEPair<DataPropertyValue, DataPropertyValue>> &EnsureMapEntries() { return EnsureComplex().MapEntries; }
    const TEArray<TEPair<DataPropertyValue, DataPropertyValue>> *GetMapEntries() const
    {
        return Complex ? &Complex->MapEntries : nullptr;
    }

    TEArray<DataPropertyValue> &EnsureSetElements() { return EnsureComplex().SetElements; }
    const TEArray<DataPropertyValue> *GetSetElements() const { return Complex ? &Complex->SetElements : nullptr; }

    const TEString &GetKeyTypeName() const
    {
        static const TEString s_Default = "String";
        return (Complex && !Complex->KeyTypeName.IsEmpty()) ? Complex->KeyTypeName : s_Default;
    }
    void SetKeyTypeName(const TEString &keyType) { EnsureComplex().KeyTypeName = keyType; }

    TEString ToString() const;
    static DataPropertyValue FromString(EDataPropertyType type, const TEString &str, const TEString &typeName = "");
    static DataPropertyValue CreateDefaultForType(const TEString &typeName,
                                                  TEContainerKind container = TEContainerKind::Single,
                                                  const TEString &keyTypeName = "String");
    static TEString DefaultTypeName(EDataPropertyType type);
    static EDataPropertyType TypeFromTypeName(const TEString &typeName);
};

TE_CLASS()
class TE_API DataAsset : public Asset
{
public:
    GENERATED_BODY(DataAsset)

    DataAsset();
    DataAsset(const TEString &name, const TEString &typeName = "DataAsset");
    virtual ~DataAsset() = default;

    // Asset Interface Overrides
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override { return m_AssetTypeName; }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override { return m_Description; }

    virtual TEString GetDefaultExtension() const override { return ".tedata"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Data/DataAssetIcon.png";
    }

    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual bool SaveToFile(const TEString &path);
    virtual void OnContentBrowserCreate(const TEString &path) override;

    // Data Asset Property System
    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }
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
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewDataAsset";
    TEString m_AssetTypeName = "DataAsset";
    TEString m_DataAssetTypeName = "DataAsset";
    TEString m_Description = "Universal TimeEngine structured data asset";
    TEMap<TEString, DataPropertyValue> m_Properties;
};
