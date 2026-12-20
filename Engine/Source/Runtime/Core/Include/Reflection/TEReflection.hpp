#pragma once

#include "EngineTypes/EngineTypes.hpp"
#include "Threading/Threading.hpp"
#include "TScriptValue.hpp"
#include "Reflection/TETypeIds.hpp"
#include <cstddef>
#include <type_traits>
#include <utility>

enum class TETypeKind : uint8_t
{
    Primitive,
    Class,
    Struct,
    Enum,
    Asset
};

enum class TETypeSource : uint8_t
{
    Native,
    Plugin,
    TScript,
    EditorAsset
};

enum TETypeFilterFlags : uint32_t
{
    TETypeFilter_None = 0,
    TETypeFilter_Primitive = 1u << 0,
    TETypeFilter_Enum = 1u << 1,
    TETypeFilter_Struct = 1u << 2,
    TETypeFilter_Asset = 1u << 3,
    TETypeFilter_Class = 1u << 4,
    TETypeFilter_All = TETypeFilter_Primitive | TETypeFilter_Enum | TETypeFilter_Struct |
                       TETypeFilter_Asset | TETypeFilter_Class
};

class TE_API TEProperty
{
public:
    TEProperty() = default;
    TEProperty(const TEString &name, const TEString &typeName, size_t offset = 0, size_t size = 0,
               TEFunction<TEString(const void *)> toStringFn = nullptr,
               TEFunction<bool(void *, const TEString &)> fromStringFn = nullptr,
               TEContainerKind container = TEContainerKind::Single,
               const TEString &defaultValue = "")
        : m_Name(name), m_TypeName(typeName), m_Offset(offset), m_Size(size),
          m_Container(container), m_DefaultValue(defaultValue),
          m_ToStringFn(toStringFn), m_FromStringFn(fromStringFn)
    {
    }

    const TEString &GetName() const { return m_Name; }
    const TEString &GetTypeName() const { return m_TypeName; }
    size_t GetOffset() const { return m_Offset; }
    size_t GetSize() const { return m_Size; }
    TEContainerKind GetContainerKind() const { return m_Container; }
    const TEString &GetDefaultValue() const { return m_DefaultValue; }
    TETypeId GetTypeId() const { return m_TypeId; }
    void SetTypeId(TETypeId id) { m_TypeId = id; }

    template <typename T> const T &GetValue(const void *instance) const
    {
        TE_CORE_ASSERT(instance != nullptr && sizeof(T) == m_Size, "TEProperty::GetValue type/instance mismatch");
        const uint8_t *bytePtr = reinterpret_cast<const uint8_t *>(instance);
        return *reinterpret_cast<const T *>(bytePtr + m_Offset);
    }

    template <typename T> void SetValue(void *instance, const T &val) const
    {
        if (!instance || sizeof(T) != m_Size)
            return;
        uint8_t *bytePtr = reinterpret_cast<uint8_t *>(instance);
        *reinterpret_cast<T *>(bytePtr + m_Offset) = val;
    }

    TEString ToString(const void *instance) const
    {
        if (m_ToStringFn)
            return m_ToStringFn(instance);
        return "";
    }

    bool FromString(void *instance, const TEString &str) const
    {
        if (m_FromStringFn)
            return m_FromStringFn(instance, str);
        return false;
    }

private:
    TEString m_Name;
    TEString m_TypeName;
    size_t m_Offset = 0;
    size_t m_Size = 0;
    TETypeId m_TypeId = TE_INVALID_TYPE_ID;
    TEContainerKind m_Container = TEContainerKind::Single;
    TEString m_DefaultValue;
    TEFunction<TEString(const void *)> m_ToStringFn;
    TEFunction<bool(void *, const TEString &)> m_FromStringFn;
};

struct TE_API TEEnumEntry
{
    TEString Name;
    int64_t Value = 0;
    TEString DisplayName;

    TEEnumEntry() = default;
    TEEnumEntry(const TEString &name, int64_t value, const TEString &displayName = "")
        : Name(name), Value(value), DisplayName(displayName.IsEmpty() ? name : displayName)
    {
    }
};

struct TE_API TEReflectedEnum
{
    TETypeId TypeId = TE_INVALID_TYPE_ID;
    TEString Name;
    TEArray<TEEnumEntry> Entries;
    TETypeSource Source = TETypeSource::Native;
    TEString SourceAssetPath;
    bool IsBitmask = false;

    TEReflectedEnum() = default;
    TEReflectedEnum(const TEString &name, TETypeSource source = TETypeSource::Native, const TEString &assetPath = "")
        : Name(name), Source(source), SourceAssetPath(assetPath)
    {
    }

    void AddEntry(const TEString &name, int64_t value, const TEString &displayName = "")
    {
        Entries.Add(TEEnumEntry(name, value, displayName));
    }

    bool FindValueByName(const TEString &name, int64_t &outValue) const
    {
        for (size_t i = 0; i < Entries.Num(); ++i)
        {
            if (Entries[i].Name == name || Entries[i].DisplayName == name)
            {
                outValue = Entries[i].Value;
                return true;
            }
        }
        return false;
    }

    TEString FindNameByValue(int64_t value) const
    {
        for (size_t i = 0; i < Entries.Num(); ++i)
        {
            if (Entries[i].Value == value)
                return Entries[i].Name;
        }
        return "";
    }

    TEString FindDisplayNameByValue(int64_t value) const
    {
        for (size_t i = 0; i < Entries.Num(); ++i)
        {
            if (Entries[i].Value == value)
                return Entries[i].DisplayName;
        }
        return "";
    }

    TEString FormatFlags(int64_t mask) const
    {
        if (mask == 0)
        {
            TEString zeroName = FindDisplayNameByValue(0);
            return zeroName.IsEmpty() ? TEString("None") : zeroName;
        }
        TEString out;
        for (size_t i = 0; i < Entries.Num(); ++i)
        {
            const TEEnumEntry &e = Entries[i];
            if (e.Value != 0 && (mask & e.Value) == e.Value)
            {
                if (!out.IsEmpty())
                    out += " | ";
                out += e.DisplayName;
            }
        }
        if (out.IsEmpty())
            return TEString::FromInt64(mask);
        return out;
    }

    bool ParseFlags(const TEString &str, int64_t &outMask) const
    {
        TEString trimmed = str.Trim();
        if (trimmed.IsEmpty() || trimmed.Equals("None", ESearchCase::IgnoreCase))
        {
            outMask = 0;
            return true;
        }
        TEArray<TEString> tokens = trimmed.Split("|");
        int64_t result = 0;
        bool matchedAny = false;
        for (size_t i = 0; i < tokens.Num(); ++i)
        {
            TEString tok = tokens[i].Trim();
            if (tok.IsEmpty())
                continue;
            int64_t val = 0;
            if (FindValueByName(tok, val))
            {
                result |= val;
                matchedAny = true;
            }
            else
            {
                result |= tok.ToInt64();
                matchedAny = true;
            }
        }
        if (matchedAny)
            outMask = result;
        return matchedAny;
    }
};

struct TE_API TEStruct
{
    TETypeId TypeId = TE_INVALID_TYPE_ID;
    TEString Name;
    TEString ParentName;
    size_t Size = 0;
    TEArray<TEProperty> Properties;
    TETypeSource Source = TETypeSource::Native;
    TEString SourceAssetPath;

    TEStruct() = default;
    TEStruct(const TEString &name, const TEString &parentName = "", size_t size = 0,
             TETypeSource source = TETypeSource::Native, const TEString &assetPath = "")
        : Name(name), ParentName(parentName), Size(size), Source(source), SourceAssetPath(assetPath)
    {
    }

    void AddProperty(const TEProperty &prop) { Properties.Add(prop); }

    const TEProperty *FindProperty(const TEString &name) const
    {
        for (size_t i = 0; i < Properties.Num(); ++i)
        {
            if (Properties[i].GetName() == name)
                return &Properties[i];
        }
        return nullptr;
    }
};

struct TE_API TEAssetTypeInfo
{
    TETypeId TypeId = TE_INVALID_TYPE_ID;
    TEString TypeName;
    TEString ParentType = "Asset";
    TEArray<TEString> Extensions;
    TEString IconPath;
    TETypeSource Source = TETypeSource::Native;
    TEString SourceAssetPath;
};

struct TE_API TETypeDescriptor
{
    TETypeId TypeId = TE_INVALID_TYPE_ID;
    TEString Name;
    TEString DisplayName;
    TEString Category;
    TETypeKind Kind = TETypeKind::Primitive;
    TETypeSource Source = TETypeSource::Native;
    TETypeId ParentTypeId = TE_INVALID_TYPE_ID;
    TEArray<TETypeId> AncestorIds;
    TEString SourceAssetPath;
    TEString AssetExtension;
    bool IsAssignableVariable = true;
    bool IsBitmask = false;

    bool MatchesFilter(uint32_t filterFlags) const
    {
        switch (Kind)
        {
        case TETypeKind::Primitive:
            return (filterFlags & TETypeFilter_Primitive) != 0;
        case TETypeKind::Enum:
            return (filterFlags & TETypeFilter_Enum) != 0;
        case TETypeKind::Struct:
            return (filterFlags & TETypeFilter_Struct) != 0;
        case TETypeKind::Asset:
            return (filterFlags & TETypeFilter_Asset) != 0;
        case TETypeKind::Class:
            return (filterFlags & TETypeFilter_Class) != 0;
        }
        return false;
    }
};

class TE_API TEClass
{
public:
    TEClass() = default;
    TEClass(const TEString &name, const TEString &parentName, size_t size,
            TEFunction<void *()> defaultConstructor = nullptr,
            TETypeSource source = TETypeSource::Native,
            const TEString &sourceAssetPath = "")
        : m_Name(name), m_ParentName(parentName), m_Size(size), m_Constructor(defaultConstructor),
          m_Source(source), m_SourceAssetPath(sourceAssetPath)
    {
    }

    TETypeId GetTypeId() const { return m_TypeId; }
    void SetTypeId(TETypeId id) { m_TypeId = id; }

    const TEString &GetName() const { return m_Name; }
    const TEString &GetParentName() const { return m_ParentName; }
    size_t GetSize() const { return m_Size; }
    TETypeSource GetSource() const { return m_Source; }
    void SetSource(TETypeSource src) { m_Source = src; }
    const TEString &GetSourceAssetPath() const { return m_SourceAssetPath; }
    void SetSourceAssetPath(const TEString &path) { m_SourceAssetPath = path; }

    void AddProperty(const TEProperty &prop) { m_Properties.Add(prop); }
    const TEArray<TEProperty> &GetProperties() const { return m_Properties; }

    void AddMethodName(const TEString &methodName) { m_MethodNames.Add(methodName); }
    const TEArray<TEString> &GetMethodNames() const { return m_MethodNames; }

    const TEProperty *FindProperty(const TEString &name) const
    {
        for (size_t i = 0; i < m_Properties.Num(); ++i)
        {
            if (m_Properties[i].GetName() == name)
                return &m_Properties[i];
        }
        return nullptr;
    }

    // Walks full inheritance chain via TEReflectionRegistry (O(1) precomputed ancestors).
    bool IsChildOf(const TEString &parentClassName) const;

    void *Instantiate() const
    {
        if (m_Constructor)
            return m_Constructor();
        return nullptr;
    }

private:
    TETypeId m_TypeId = TE_INVALID_TYPE_ID;
    TEString m_Name;
    TEString m_ParentName;
    size_t m_Size = 0;
    TETypeSource m_Source = TETypeSource::Native;
    TEString m_SourceAssetPath;
    TEArray<TEProperty> m_Properties;
    TEArray<TEString> m_MethodNames;
    TEFunction<void *()> m_Constructor;
};

// =============================================================================
// C++20 Variadic Reflection Function Converter & Thunk Generator
// =============================================================================
template <typename T>
struct TEValueConverter
{
    static T FromValue(const TScriptValue &val)
    {
        if constexpr (std::is_same_v<T, bool>)
            return val.IsBool() ? val.AsBool() : (val.IsNumber() ? (val.AsNumber() != 0.0) : false);
        else if constexpr (std::is_integral_v<T>)
            return static_cast<T>(val.IsNumber() ? val.AsNumber() : 0);
        else if constexpr (std::is_floating_point_v<T>)
            return static_cast<T>(val.IsNumber() ? val.AsNumber() : 0.0);
        else if constexpr (std::is_same_v<T, TEString>)
            return val.ToString();
        else if constexpr (std::is_same_v<T, TEVector2>)
            return val.IsVec2() ? val.AsVec2() : TEVector2(0.0f, 0.0f);
        else if constexpr (std::is_same_v<T, TScriptEntityRef>)
            return val.IsEntity() ? val.AsEntity() : TScriptEntityRef{0};
        else if constexpr (std::is_enum_v<T>)
            return static_cast<T>(static_cast<int>(val.IsNumber() ? val.AsNumber() : 0));
        else
            return T{};
    }

    static TScriptValue ToValue(const T &val)
    {
        if constexpr (std::is_same_v<T, bool>)
            return TScriptValue::Bool(val);
        else if constexpr (std::is_integral_v<T>)
            return TScriptValue::Number(static_cast<double>(val));
        else if constexpr (std::is_floating_point_v<T>)
            return TScriptValue::Number(static_cast<double>(val));
        else if constexpr (std::is_same_v<T, TEString>)
            return TScriptValue::String(val);
        else if constexpr (std::is_same_v<T, TEVector2>)
            return TScriptValue::Vec2(val);
        else if constexpr (std::is_same_v<T, TScriptEntityRef>)
            return TScriptValue::Entity(val.entityID);
        else if constexpr (std::is_enum_v<T>)
            return TScriptValue::Number(static_cast<double>(static_cast<int>(val)));
        else
            return TScriptValue::Nil();
    }
};

using TEFunctionThunk = TEFunction<TScriptValue(const TEArray<TScriptValue> &)>;

template <typename Ret, typename... Args>
inline TEFunctionThunk CreateFunctionThunk(Ret (*func)(Args...))
{
    return [func](const TEArray<TScriptValue> &rawArgs) -> TScriptValue
    {
        return [&]<std::size_t... I>(std::index_sequence<I...>) -> TScriptValue
        {
            if constexpr (std::is_void_v<Ret>)
            {
                func(TEValueConverter<std::decay_t<Args>>::FromValue(I < rawArgs.Size() ? rawArgs[I] : TScriptValue())...);
                return TScriptValue::Nil();
            }
            else
            {
                auto res = func(TEValueConverter<std::decay_t<Args>>::FromValue(I < rawArgs.Size() ? rawArgs[I] : TScriptValue())...);
                return TEValueConverter<std::decay_t<Ret>>::ToValue(res);
            }
        }(std::index_sequence_for<Args...>{});
    };
}

class TE_API TEReflectionRegistry
{
public:
    static TEReflectionRegistry &Get();

    void RegisterPrimitives();

    TETypeId InternTypeId(const TEString &typeName);
    TETypeId FindTypeId(const TEString &typeName) const;
    const TEString &GetTypeName(TETypeId typeId) const;
    uint64_t GetGeneration() const { return m_Generation; }

    void RegisterType(const TEClass &cls);
    void AddClass(const TEClass &cls) { RegisterType(cls); }
    void UnregisterClass(const TEString &name);

    void RegisterStruct(const TEStruct &st);
    void UnregisterStruct(const TEString &name);

    void RegisterEnum(const TEReflectedEnum &en);
    void UnregisterEnum(const TEString &name);

    void RegisterAssetType(const TEString &typeName, const TEArray<TEString> &extensions,
                           const TEString &iconPath, const TEString &parentType = "Asset",
                           TETypeSource source = TETypeSource::Native,
                           const TEString &sourceAssetPath = "");
    void UnregisterAssetType(const TEString &typeName);

    void UnregisterTypesBySourcePath(const TEString &assetPath);

    const TEClass *FindClass(const TEString &name) const;
    const TEStruct *FindStruct(const TEString &name) const;
    const TEReflectedEnum *FindEnum(const TEString &name) const;
    const TEAssetTypeInfo *FindAssetType(const TEString &name) const;
    const TETypeDescriptor *FindDescriptor(TETypeId typeId) const;
    const TETypeDescriptor *FindDescriptor(const TEString &name) const;

    const TEMap<TEString, TEClass> &GetAllClasses() const { return m_Classes; }
    const TEMap<TEString, TEStruct> &GetAllStructs() const { return m_Structs; }
    const TEMap<TEString, TEReflectedEnum> &GetAllEnums() const { return m_Enums; }
    const TEMap<TEString, TEAssetTypeInfo> &GetAllAssetTypes() const { return m_AssetTypes; }
    const TEArray<TETypeDescriptor> &GetAllTypeDescriptors() const { return m_Descriptors; }

    TEArray<TETypeDescriptor> GetAssignableTypes(uint32_t filterFlags = TETypeFilter_All) const;
    TEArray<TEString> GetExtensionsForAssetType(const TEString &typeName) const;

    bool IsTypeAssignableTo(TETypeId derivedType, TETypeId baseType) const;
    bool IsTypeAssignableTo(const TEString &derivedType, const TEString &baseType) const;

    void Clear();

    void SetRegistrationOwnerIsPlugin(bool isPlugin);
    bool IsRegistrationOwnerPlugin() const;
    void ClearPluginRegistrations();

    // Function Registration & Lookup
    void RegisterFunction(const TEString &name, TEFunctionThunk fn)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_Functions[name] = fn;
        if (IsRegistrationOwnerPlugin())
            m_PluginOwnedFunctions.Add(name);
        ++m_Generation;
    }

    const TEFunctionThunk *FindFunction(const TEString &name) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Functions.Find(name);
    }

    const TEMap<TEString, TEFunctionThunk> &GetAllFunctions() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Functions;
    }

    TScriptValue CallUnifiedFunction(const TEString &name, TESpan<const TScriptValue> args) const;

private:
    TETypeId InternTypeIdLocked(const TEString &typeName);
    void RebuildDescriptorAncestorsLocked(TETypeId typeId);
    void RebuildAllAncestorsLocked();
    void UpsertDescriptorLocked(const TETypeDescriptor &desc, const TEString &parentName);
    void RemoveDescriptorLocked(const TEString &name);

    mutable TEMutex m_Mutex;
    uint64_t m_Generation = 1;
    bool m_PrimitivesRegistered = false;

    TEMap<TEString, TETypeId> m_NameToTypeId;
    TEArray<TETypeDescriptor> m_Descriptors; // Index 0 is reserved invalid descriptor

    TEMap<TEString, TEClass> m_Classes;
    TEMap<TEString, TEStruct> m_Structs;
    TEMap<TEString, TEReflectedEnum> m_Enums;
    TEMap<TEString, TEAssetTypeInfo> m_AssetTypes;
    TEMap<TEString, TEFunctionThunk> m_Functions;

    TESet<TEString> m_PluginOwnedClasses;
    TESet<TEString> m_PluginOwnedStructs;
    TESet<TEString> m_PluginOwnedEnums;
    TESet<TEString> m_PluginOwnedAssetTypes;
    TESet<TEString> m_PluginOwnedFunctions;
};

#define TE_REFLECT_TYPE_NAME(Type) #Type

#define TE_REGISTER_CLASS_BEGIN(ClassType)                                                                             \
    struct ClassType##_Reflector                                                                                       \
    {                                                                                                                  \
        ClassType##_Reflector()                                                                                        \
        {                                                                                                              \
            TEClass cls(#ClassType, "", sizeof(ClassType),                                                             \
                        []() -> void * { return static_cast<void *>(new ClassType()); });

#define TE_REGISTER_CLASS_BEGIN_DERIVED(ClassType, ParentType)                                                         \
    struct ClassType##_Reflector                                                                                       \
    {                                                                                                                  \
        ClassType##_Reflector()                                                                                        \
        {                                                                                                              \
            TEClass cls(#ClassType, #ParentType, sizeof(ClassType),                                                    \
                        []() -> void * { return static_cast<void *>(new ClassType()); });

template <typename T> struct TEPropertyStringCodec
{
    static TEString ToString(const T &val)
    {
        if constexpr (std::is_same_v<T, bool>)
            return val ? TEString("true") : TEString("false");
        else if constexpr (std::is_same_v<T, int32_t>)
            return TEString::FromInt(val);
        else if constexpr (std::is_same_v<T, uint32_t>)
            return TEString::FromInt64(static_cast<int64_t>(val));
        else if constexpr (std::is_same_v<T, int64_t>)
            return TEString::FromInt64(val);
        else if constexpr (std::is_same_v<T, uint64_t>)
            return TEString::FromUInt64(val);
        else if constexpr (std::is_same_v<T, float>)
            return TEString::FromFloat(val);
        else if constexpr (std::is_same_v<T, double>)
            return TEString::FromFloat(static_cast<float>(val));
        else if constexpr (std::is_same_v<T, TEString>)
            return val;
        else if constexpr (std::is_enum_v<T>)
            return TEString::FromInt64(static_cast<int64_t>(val));
        else
            return "";
    }

    static bool FromString(T &outVal, const TEString &str)
    {
        if constexpr (std::is_same_v<T, bool>)
        {
            outVal = (str.Equals("true", ESearchCase::IgnoreCase) || str == "1");
            return true;
        }
        else if constexpr (std::is_same_v<T, int32_t>)
        {
            outVal = str.ToInt();
            return true;
        }
        else if constexpr (std::is_same_v<T, uint32_t>)
        {
            outVal = static_cast<uint32_t>(str.ToUInt64());
            return true;
        }
        else if constexpr (std::is_same_v<T, int64_t>)
        {
            outVal = str.ToInt64();
            return true;
        }
        else if constexpr (std::is_same_v<T, uint64_t>)
        {
            outVal = str.ToUInt64();
            return true;
        }
        else if constexpr (std::is_same_v<T, float>)
        {
            outVal = str.ToFloat();
            return true;
        }
        else if constexpr (std::is_same_v<T, double>)
        {
            outVal = str.ToDouble();
            return true;
        }
        else if constexpr (std::is_same_v<T, TEString>)
        {
            outVal = str;
            return true;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            outVal = static_cast<T>(str.ToInt64());
            return true;
        }
        else
        {
            (void)outVal;
            (void)str;
            return false;
        }
    }
};

#define TE_REGISTER_PROPERTY(ClassType, MemberName, MemberType)                                                        \
    cls.AddProperty(TEProperty(                                                                                        \
        #MemberName, #MemberType, offsetof(ClassType, MemberName), sizeof(MemberType),                                 \
        [](const void *inst) -> TEString                                                                               \
        {                                                                                                              \
            const ClassType *obj = reinterpret_cast<const ClassType *>(inst);                                          \
            return TEPropertyStringCodec<MemberType>::ToString(obj->MemberName);                                       \
        },                                                                                                             \
        [](void *inst, const TEString &str) -> bool                                                                    \
        {                                                                                                              \
            ClassType *obj = reinterpret_cast<ClassType *>(inst);                                                      \
            return TEPropertyStringCodec<MemberType>::FromString(obj->MemberName, str);                                \
        }));

#define TE_REGISTER_CLASS_END(ClassType)                                                                               \
    TEReflectionRegistry::Get().RegisterType(cls);                                                                     \
    }                                                                                                                  \
    }                                                                                                                  \
    ;                                                                                                                  \
    static inline ClassType##_Reflector s_##ClassType##_Reflector_Instance;

#define TE_REGISTER_STRUCT_BEGIN(StructType)                                                                           \
    struct StructType##_StructReflector                                                                                \
    {                                                                                                                  \
        StructType##_StructReflector()                                                                                 \
        {                                                                                                              \
            TEStruct st(#StructType, "", sizeof(StructType), TETypeSource::Native);

#define TE_REGISTER_STRUCT_BEGIN_DERIVED(StructType, ParentType)                                                       \
    struct StructType##_StructReflector                                                                                \
    {                                                                                                                  \
        StructType##_StructReflector()                                                                                 \
        {                                                                                                              \
            TEStruct st(#StructType, #ParentType, sizeof(StructType), TETypeSource::Native);

#define TE_REGISTER_STRUCT_PROPERTY(StructType, MemberName, MemberType)                                                \
    st.AddProperty(TEProperty(                                                                                         \
        #MemberName, #MemberType, offsetof(StructType, MemberName), sizeof(MemberType),                                \
        [](const void *inst) -> TEString                                                                               \
        {                                                                                                              \
            const StructType *obj = reinterpret_cast<const StructType *>(inst);                                        \
            return TEPropertyStringCodec<MemberType>::ToString(obj->MemberName);                                       \
        },                                                                                                             \
        [](void *inst, const TEString &str) -> bool                                                                    \
        {                                                                                                              \
            StructType *obj = reinterpret_cast<StructType *>(inst);                                                    \
            return TEPropertyStringCodec<MemberType>::FromString(obj->MemberName, str);                                \
        }));

#define TE_REGISTER_STRUCT_END(StructType)                                                                             \
    TEReflectionRegistry::Get().RegisterStruct(st);                                                                    \
    }                                                                                                                  \
    }                                                                                                                  \
    ;                                                                                                                  \
    static inline StructType##_StructReflector s_##StructType##_StructReflector_Instance;

#define TE_REGISTER_ENUM_BEGIN(EnumType)                                                                               \
    struct EnumType##_EnumReflector                                                                                    \
    {                                                                                                                  \
        EnumType##_EnumReflector()                                                                                     \
        {                                                                                                              \
            TEReflectedEnum en(#EnumType, TETypeSource::Native);

#define TE_REGISTER_ENUM_BEGIN_BITMASK(EnumType)                                                                       \
    struct EnumType##_EnumReflector                                                                                    \
    {                                                                                                                  \
        EnumType##_EnumReflector()                                                                                     \
        {                                                                                                              \
            TEReflectedEnum en(#EnumType, TETypeSource::Native);                                                       \
            en.IsBitmask = true;

#define TE_REGISTER_ENUM_VALUE(EnumType, ValueName)                                                                    \
    en.AddEntry(#ValueName, static_cast<int64_t>(EnumType::ValueName), #ValueName);

#define TE_REGISTER_ENUM_VALUE_DISPLAY(EnumType, ValueName, DisplayStr)                                                \
    en.AddEntry(#ValueName, static_cast<int64_t>(EnumType::ValueName), DisplayStr);

#define TE_REGISTER_ENUM_END(EnumType)                                                                                 \
    TEReflectionRegistry::Get().RegisterEnum(en);                                                                      \
    }                                                                                                                  \
    }                                                                                                                  \
    ;                                                                                                                  \
    static inline EnumType##_EnumReflector s_##EnumType##_EnumReflector_Instance;

#define TE_EXPAND_MACRO(x) x
#define TE_STRINGIFY_MACRO(x) #x
#define TE_CONCAT_INNER(a, b) a##b
#define TE_CONCAT(a, b) TE_CONCAT_INNER(a, b)

#define TE_REGISTER_ASSET_TYPE_IMPL(AssetTypeName, ExtStr, IconPathStr, Line)                                          \
    namespace                                                                                                          \
    {                                                                                                                  \
    struct TE_CONCAT(TEAssetTypeAutoReg_, Line)                                                                        \
    {                                                                                                                  \
        TE_CONCAT(TEAssetTypeAutoReg_, Line)()                                                                         \
        {                                                                                                              \
            TEArray<TEString> exts = TEString(ExtStr).Split(';');                                                      \
            ::TEReflectionRegistry::Get().RegisterAssetType(AssetTypeName, exts, IconPathStr);                         \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_CONCAT(TEAssetTypeAutoReg_, Line) TE_CONCAT(s_TEAssetTypeAutoRegInst_, Line);                            \
    }

#define TE_REGISTER_ASSET_TYPE(AssetTypeName, ExtStr, IconPathStr)                                                     \
    TE_REGISTER_ASSET_TYPE_IMPL(AssetTypeName, ExtStr, IconPathStr, __LINE__)

// -----------------------------------------------------------------------------
// Declarative Function Registration (Matching TEPROPERTY / T_REGISTER_PROPERTY)
// -----------------------------------------------------------------------------
#define TE_FUNCTION_IMPL(NameStr, FuncPtr, Line)                                                                      \
    namespace {                                                                                                        \
    struct TE_CONCAT(TEFuncAutoReg_, Line)                                                                             \
    {                                                                                                                  \
        TE_CONCAT(TEFuncAutoReg_, Line)()                                                                             \
        {                                                                                                              \
            ::TEReflectionRegistry::Get().RegisterFunction(NameStr, ::CreateFunctionThunk(FuncPtr));                   \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_CONCAT(TEFuncAutoReg_, Line) TE_CONCAT(s_TEFuncAutoRegInst_, Line);                                      \
    }

#define TE_FUNCTION(NameStr, FuncPtr) TE_FUNCTION_IMPL(NameStr, FuncPtr, __LINE__)

// Lambda registration macro for custom multi-parameter UI layouts / legacy bindings
#define TE_FUNCTION_LAMBDA_IMPL(NameStr, LambdaFn, Line)                                                              \
    namespace {                                                                                                        \
    struct TE_CONCAT(TEFuncCustomReg_, Line)                                                                           \
    {                                                                                                                  \
        TE_CONCAT(TEFuncCustomReg_, Line)()                                                                            \
        {                                                                                                              \
            ::TEReflectionRegistry::Get().RegisterFunction(NameStr, LambdaFn);                                        \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_CONCAT(TEFuncCustomReg_, Line) TE_CONCAT(s_TEFuncCustomRegInst_, Line);                                 \
    }

#define TE_FUNCTION_LAMBDA(NameStr, LambdaFn) TE_FUNCTION_LAMBDA_IMPL(NameStr, LambdaFn, __LINE__)

// Overload macro dispatcher for T_REGISTER_FUNCTION: supports T_REGISTER_FUNCTION(Class, Method) and T_REGISTER_FUNCTION(NameStr, Lambda)
#define T_REGISTER_FUNCTION_MEMBER(Class, Method) TE_FUNCTION(#Class "." #Method, &Class::Method)
#define T_REGISTER_FUNCTION_LAMBDA(NameStr, Lambda) TE_FUNCTION_LAMBDA(NameStr, Lambda)
#define T_REGISTER_FUNCTION(Arg1, Arg2) T_REGISTER_FUNCTION_LAMBDA(Arg1, Arg2)
