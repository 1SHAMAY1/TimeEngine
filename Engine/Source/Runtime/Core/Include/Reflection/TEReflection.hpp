#pragma once

#include "EngineTypes/EngineTypes.hpp"
#include "Threading/Threading.hpp"
#include "TScriptValue.hpp"
#include "Reflection/TETypeIds.hpp"
#include <cstddef>
#include <type_traits>
#include <utility>

// Compile-time 64-bit FNV-1a identifier hash for O(1) C++ <-> TScript dispatch
constexpr uint64_t TEHashId(const char *str)
{
    uint64_t hash = 14695981039346656037ULL;
    if (!str)
        return hash;
    while (*str)
    {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(*str++));
        hash *= 1099511628211ULL;
    }
    return hash;
}

inline uint64_t TEHashId(const TEString &str)
{
    return TEHashId(str.c_str());
}

class BitStreamWriter;
class BitStreamReader;
struct DataPropertyValue;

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
    TETypeFilter_All =
        TETypeFilter_Primitive | TETypeFilter_Enum | TETypeFilter_Struct | TETypeFilter_Asset | TETypeFilter_Class
};

struct TE_API TENetTypeSerializer
{
    TEFunction<void(const void *, BitStreamWriter &)> SerializeFn;
    TEFunction<void(void *, BitStreamReader &)> DeserializeFn;
};

class TE_API TEProperty
{
public:
    TEProperty() = default;
    TEProperty(const TEString &name, const TEString &typeName, size_t offset = 0, size_t size = 0,
               TEFunction<TEString(const void *)> toStringFn = nullptr,
               TEFunction<bool(void *, const TEString &)> fromStringFn = nullptr,
               TEContainerKind container = TEContainerKind::Single, const TEString &defaultValue = "",
               uint32_t flags = TEProp_EditAnywhere | TEProp_ScriptReadWrite, const TEString &displayName = "",
               const TEString &category = "")
        : m_Name(name), m_DisplayName(displayName.IsEmpty() ? name : displayName), m_Category(category),
          m_TypeName(typeName), m_Offset(offset), m_Size(size), m_NameHash(TEHashId(name)), m_Container(container),
          m_Flags(flags), m_DefaultValue(defaultValue), m_ToStringFn(toStringFn), m_FromStringFn(fromStringFn)
    {
    }

    const TEString &GetName() const { return m_Name; }
    uint64_t GetNameHash() const { return m_NameHash; }
    const TEString &GetDisplayName() const { return m_DisplayName; }
    const TEString &GetCategory() const { return m_Category; }
    const TEString &GetTypeName() const { return m_TypeName; }
    size_t GetOffset() const { return m_Offset; }
    size_t GetSize() const { return m_Size; }
    TEContainerKind GetContainerKind() const { return m_Container; }
    const TEString &GetDefaultValue() const { return m_DefaultValue; }
    TETypeId GetTypeId() const { return m_TypeId; }
    TETypeId GetKeyTypeId() const { return m_KeyTypeId; }
    uint32_t GetFlags() const { return m_Flags; }
    uint32_t GetRepSlot() const { return m_RepSlot; }

    void SetDisplayName(const TEString &displayName) { m_DisplayName = displayName; }
    void SetCategory(const TEString &category) { m_Category = category; }
    void SetTypeId(TETypeId id) { m_TypeId = id; }
    void SetKeyTypeId(TETypeId id) { m_KeyTypeId = id; }
    void SetFlags(uint32_t flags) { m_Flags = flags; }
    void SetRepSlot(uint32_t slot) { m_RepSlot = slot; }

    bool HasFlag(uint32_t flag) const { return (m_Flags & flag) != 0; }
    bool IsReplicated() const { return HasFlag(TEProp_Replicated); }

    void SetValueCodecs(TEFunction<void(const void *, DataPropertyValue &)> toVal,
                        TEFunction<bool(void *, const DataPropertyValue &)> fromVal)
    {
        m_ToValueFn = TEMove(toVal);
        m_FromValueFn = TEMove(fromVal);
    }

    void SetNetCodecs(TEFunction<void(const void *, BitStreamWriter &)> netSer,
                      TEFunction<void(void *, BitStreamReader &)> netDeser,
                      TEFunction<void(void *, const void *)> onRep = nullptr)
    {
        m_NetSerializeFn = TEMove(netSer);
        m_NetDeserializeFn = TEMove(netDeser);
        m_OnRepFn = TEMove(onRep);
    }

    bool HasNetSerialize() const { return m_NetSerializeFn != nullptr; }
    bool HasNetDeserialize() const { return m_NetDeserializeFn != nullptr; }
    bool HasOnRep() const { return m_OnRepFn != nullptr; }

    void NetSerialize(const void *instance, BitStreamWriter &writer) const
    {
        if (m_NetSerializeFn && instance)
            m_NetSerializeFn(instance, writer);
    }

    void NetDeserialize(void *instance, BitStreamReader &reader) const
    {
        if (m_NetDeserializeFn && instance)
            m_NetDeserializeFn(instance, reader);
    }

    void InvokeOnRep(void *instance, const void *oldValue) const
    {
        if (m_OnRepFn && instance)
            m_OnRepFn(instance, oldValue);
    }

#if !defined(TE_SHIPPING)
    void SetEditCondition(TEFunction<bool(void *)> cond) { m_EditCondition = TEMove(cond); }
    bool ShouldDisplay(void *instance) const { return !m_EditCondition || m_EditCondition(instance); }

    void SetDrawFunc(TEFunction<bool(void *, const TEString &)> drawFn) { m_DrawFn = TEMove(drawFn); }
    bool HasDrawFunc() const { return m_DrawFn != nullptr; }
    bool Draw(void *instance, const TEString &label) const { return m_DrawFn ? m_DrawFn(instance, label) : false; }
#else
    bool ShouldDisplay(void *) const { return false; }
    bool HasDrawFunc() const { return false; }
    bool Draw(void *, const TEString &) const { return false; }
#endif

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

    bool ToDataValue(const void *instance, DataPropertyValue &outVal) const
    {
        if (m_ToValueFn && instance)
        {
            m_ToValueFn(instance, outVal);
            return true;
        }
        return false;
    }

    bool FromDataValue(void *instance, const DataPropertyValue &val) const
    {
        if (m_FromValueFn && instance)
            return m_FromValueFn(instance, val);
        return false;
    }

private:
    TEString m_Name;
    TEString m_DisplayName;
    TEString m_Category;
    TEString m_TypeName;
    size_t m_Offset = 0;
    size_t m_Size = 0;
    uint64_t m_NameHash = 0;
    TETypeId m_TypeId = TE_INVALID_TYPE_ID;
    TETypeId m_KeyTypeId = TE_INVALID_TYPE_ID;
    TEContainerKind m_Container = TEContainerKind::Single;
    uint32_t m_Flags = TEProp_EditAnywhere | TEProp_ScriptReadWrite;
    uint32_t m_RepSlot = UINT32_MAX;
    TEString m_DefaultValue;
    TEFunction<TEString(const void *)> m_ToStringFn;
    TEFunction<bool(void *, const TEString &)> m_FromStringFn;
    TEFunction<void(const void *, DataPropertyValue &)> m_ToValueFn;
    TEFunction<bool(void *, const DataPropertyValue &)> m_FromValueFn;
    TEFunction<void(const void *, BitStreamWriter &)> m_NetSerializeFn;
    TEFunction<void(void *, BitStreamReader &)> m_NetDeserializeFn;
    TEFunction<void(void *, const void *)> m_OnRepFn;
#if !defined(TE_SHIPPING)
    TEFunction<bool(void *)> m_EditCondition;
    TEFunction<bool(void *, const TEString &)> m_DrawFn;
#endif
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

// =============================================================================
// Full Function Reflection Descriptors & Zero-Allocation TESpan Thunks
// =============================================================================
using TEFunctionThunk = TEFunction<TScriptValue(void *, TESpan<const TScriptValue>)>;

struct TE_API TEFunctionParam
{
    TEString Name;
    TETypeId TypeId = TE_INVALID_TYPE_ID;
    TEContainerKind Container = TEContainerKind::Single;

    TEFunctionParam() = default;
    TEFunctionParam(const TEString &name, TETypeId typeId, TEContainerKind container = TEContainerKind::Single)
        : Name(name), TypeId(typeId), Container(container)
    {
    }
};

struct TE_API TEFunctionDesc
{
    TEFuncId FuncId = TE_INVALID_FUNC_ID;
    TEString Name;
    TEString DisplayName;
    TEString Category;
    TETypeId OwnerTypeId = TE_INVALID_TYPE_ID;
    TETypeId ReturnTypeId = TE_INVALID_TYPE_ID;
    TEArray<TEFunctionParam> Params;
    uint32_t Flags = TEFunc_ScriptCallable;
    TEFunctionThunk Thunk;

    bool HasFlag(uint32_t flag) const { return (Flags & flag) != 0; }

    TScriptValue Call(TESpan<const TScriptValue> args) const
    {
        return Thunk ? Thunk(nullptr, args) : TScriptValue::Nil();
    }

    TScriptValue CallOn(void *instance, TESpan<const TScriptValue> args) const
    {
        return Thunk ? Thunk(instance, args) : TScriptValue::Nil();
    }

    TScriptValue operator()(const TEArray<TScriptValue> &args) const
    {
        return Call(TESpan<const TScriptValue>(args.Data(), args.Num()));
    }

    TScriptValue operator()(TESpan<const TScriptValue> args) const { return Call(args); }

    bool IsValid() const { return Thunk != nullptr; }
    bool IsNetRPC() const { return (Flags & (TEFunc_NetServer | TEFunc_NetClient | TEFunc_NetMulticast)) != 0; }
};

// =============================================================================
// Unified Reflected Delegate Bridge (Zero Per-Instance Overhead)
// Any TComponent, UIWidget, or TEViewModel delegate works automatically with
// Bind / Unbind / Broadcast in both C++ and TScript.
// =============================================================================
using TEDelegateListenerFn = TEFunction<void(TESpan<const TScriptValue>)>;

struct TE_API TEDelegateDesc
{
    TEString Name;
    TETypeId OwnerTypeId = TE_INVALID_TYPE_ID;
    TEArray<TETypeId> ParamTypes;
};

class TE_API TEReflectedDelegateHub
{
public:
    static TEReflectedDelegateHub &Get()
    {
        static TEReflectedDelegateHub s_Instance;
        return s_Instance;
    }

    uint64_t Bind(void *instance, const TEString &delegateName, TEDelegateListenerFn listener)
    {
        if (!instance || delegateName.IsEmpty() || !listener)
            return 0;
        const uint64_t handle = m_NextHandle++;
        const TEString key = MakeKey(instance, delegateName);
        m_Buckets[key].Add({handle, TEMove(listener)});
        m_HandleToKey[handle] = key;
        return handle;
    }

    void Unbind(uint64_t handle)
    {
        if (handle == 0)
            return;
        const TEString *key = m_HandleToKey.Find(handle);
        if (!key)
            return;
        if (auto *list = m_Buckets.Find(*key))
        {
            for (int i = static_cast<int>(list->Num()) - 1; i >= 0; --i)
            {
                if ((*list)[static_cast<size_t>(i)].Key == handle)
                {
                    list->RemoveAt(static_cast<size_t>(i));
                    break;
                }
            }
            if (list->IsEmpty())
                m_Buckets.Remove(*key);
        }
        m_HandleToKey.Remove(handle);
    }

    void Broadcast(void *instance, const TEString &delegateName, TESpan<const TScriptValue> args = {})
    {
        if (!instance || delegateName.IsEmpty())
            return;
        const TEString key = MakeKey(instance, delegateName);
        const auto *list = m_Buckets.Find(key);
        if (!list || list->IsEmpty())
            return;
        // Copy listeners so callbacks may safely Bind/Unbind during broadcast
        TEArray<TEPair<uint64_t, TEDelegateListenerFn>> snapshot = *list;
        for (size_t i = 0; i < snapshot.Num(); ++i)
        {
            if (snapshot[i].Value)
                snapshot[i].Value(args);
        }
    }

    void ClearForInstance(void *instance)
    {
        if (!instance)
            return;
        const TEString prefix = TEString::FromInt64(static_cast<int64_t>(reinterpret_cast<uintptr_t>(instance))) + "::";
        TEArray<TEString> keysToRemove;
        for (const auto &[k, list] : m_Buckets)
        {
            if (k.StartsWith(prefix))
            {
                keysToRemove.Add(k);
                for (size_t i = 0; i < list.Num(); ++i)
                    m_HandleToKey.Remove(list[i].Key);
            }
        }
        for (size_t i = 0; i < keysToRemove.Num(); ++i)
            m_Buckets.Remove(keysToRemove[i]);
    }

    size_t GetListenerCount(void *instance, const TEString &delegateName) const
    {
        if (!instance || delegateName.IsEmpty())
            return 0;
        const auto *list = m_Buckets.Find(MakeKey(instance, delegateName));
        return list ? list->Num() : 0;
    }

private:
    TEReflectedDelegateHub() = default;

    static TEString MakeKey(void *instance, const TEString &delegateName)
    {
        return TEString::FromInt64(static_cast<int64_t>(reinterpret_cast<uintptr_t>(instance))) + "::" + delegateName;
    }

    uint64_t m_NextHandle = 1;
    TEMap<TEString, TEArray<TEPair<uint64_t, TEDelegateListenerFn>>> m_Buckets;
    TEMap<uint64_t, TEString> m_HandleToKey;
};

class TE_API TEClass
{
public:
    TEClass() = default;
    TEClass(const TEString &name, const TEString &parentName, size_t size,
            TEFunction<void *()> defaultConstructor = nullptr, TETypeSource source = TETypeSource::Native,
            const TEString &sourceAssetPath = "")
        : m_Name(name), m_ParentName(parentName), m_Size(size), m_Constructor(defaultConstructor), m_Source(source),
          m_SourceAssetPath(sourceAssetPath)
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

    void AddProperty(const TEProperty &prop)
    {
        TEProperty copy = prop;
        if (copy.IsReplicated() && copy.GetRepSlot() == UINT32_MAX)
        {
            copy.SetRepSlot(m_NextRepSlot++);
        }
        const int32_t slotIndex = static_cast<int32_t>(m_Properties.Num());
        m_PropertyHashToIndex[copy.GetNameHash()] = slotIndex;
        m_Properties.Add(TEMove(copy));
    }
    const TEArray<TEProperty> &GetProperties() const { return m_Properties; }
    TEArray<TEProperty> &GetProperties() { return m_Properties; }
    uint32_t GetReplicatedPropertyCount() const { return m_NextRepSlot; }

    int32_t FindPropertyIndexByHash(uint64_t nameHash) const
    {
        if (const int32_t *idx = m_PropertyHashToIndex.Find(nameHash))
            return *idx;
        return -1;
    }

    const TEProperty *FindPropertyByIndex(int32_t index) const
    {
        if (index >= 0 && static_cast<size_t>(index) < m_Properties.Num())
            return &m_Properties[static_cast<size_t>(index)];
        return nullptr;
    }

    void RebuildPropertyHashIndex()
    {
        m_PropertyHashToIndex.Clear();
        for (size_t i = 0; i < m_Properties.Num(); ++i)
        {
            m_PropertyHashToIndex[m_Properties[i].GetNameHash()] = static_cast<int32_t>(i);
        }
    }

    void AddMethod(const TEFunctionDesc &method) { m_Methods.Add(method); }
    const TEArray<TEFunctionDesc> &GetMethods() const { return m_Methods; }

    void AddDelegate(const TEDelegateDesc &del) { m_Delegates.Add(del); }
    const TEArray<TEDelegateDesc> &GetDelegates() const { return m_Delegates; }

    const TEDelegateDesc *FindDelegate(const TEString &name) const
    {
        for (size_t i = 0; i < m_Delegates.Num(); ++i)
        {
            if (m_Delegates[i].Name == name)
                return &m_Delegates[i];
        }
        return nullptr;
    }

    const TEFunctionDesc *FindMethod(const TEString &name) const
    {
        for (size_t i = 0; i < m_Methods.Num(); ++i)
        {
            if (m_Methods[i].Name == name)
                return &m_Methods[i];
        }
        return nullptr;
    }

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
    uint32_t m_NextRepSlot = 0;
    TETypeSource m_Source = TETypeSource::Native;
    TEString m_SourceAssetPath;
    TEArray<TEProperty> m_Properties;
    TEMap<uint64_t, int32_t> m_PropertyHashToIndex;
    TEArray<TEFunctionDesc> m_Methods;
    TEArray<TEDelegateDesc> m_Delegates;
    TEFunction<void *()> m_Constructor;
};

// =============================================================================
// C++20 Variadic Reflection Value Converter & Thunk Generators
// =============================================================================
template <typename T> struct TEValueConverter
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
        else if constexpr (std::is_same_v<T, TEVector>)
            return val.IsVec3() ? val.AsVec3() : TEVector(0.0f, 0.0f, 0.0f);
        else if constexpr (std::is_same_v<T, TEVector4>)
            return (val.IsVec4() || val.IsColor()) ? val.AsVec4() : TEVector4(0.0f, 0.0f, 0.0f, 0.0f);
        else if constexpr (std::is_same_v<T, TScriptEntityRef>)
            return val.IsEntity() ? val.AsEntity() : TScriptEntityRef{0};
        else if constexpr (std::is_enum_v<T>)
            return static_cast<T>(static_cast<int64_t>(val.IsNumber() ? val.AsNumber() : 0));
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
        else if constexpr (std::is_same_v<T, TEVector>)
            return TScriptValue::Vec3(val);
        else if constexpr (std::is_same_v<T, TEVector4>)
            return TScriptValue::Vec4(val);
        else if constexpr (std::is_same_v<T, TScriptEntityRef>)
            return TScriptValue::Entity(val.entityID);
        else if constexpr (requires {
                               val.GetID();
                               val.IsValid();
                           })
            return val.IsValid() ? TScriptValue::Entity(static_cast<uint64_t>(val.GetID())) : TScriptValue::Entity(0);
        else if constexpr (std::is_enum_v<T>)
            return TScriptValue::Number(static_cast<double>(static_cast<int64_t>(val)));
        else
            return TScriptValue::Nil();
    }
};

template <typename T> struct TEValueConverter<TEArray<T>>
{
    static TEArray<T> FromValue(const TScriptValue &val)
    {
        TEArray<T> out;
        if (const auto *elems = val.GetArray())
        {
            out.Reserve(elems->Num());
            for (size_t i = 0; i < elems->Num(); ++i)
                out.Add(TEValueConverter<T>::FromValue((*elems)[i]));
        }
        return out;
    }

    static TScriptValue ToValue(const TEArray<T> &arr)
    {
        TScriptValue out = TScriptValue::Array();
        auto &dst = out.EnsureComplex().arrayVal;
        dst.Reserve(arr.Num());
        for (size_t i = 0; i < arr.Num(); ++i)
            dst.Add(TEValueConverter<T>::ToValue(arr[i]));
        return out;
    }
};

template <typename K, typename V> struct TEValueConverter<TEMap<K, V>>
{
    static TEMap<K, V> FromValue(const TScriptValue &val)
    {
        TEMap<K, V> out;
        if (const auto *entries = val.GetMapEntries())
        {
            for (size_t i = 0; i < entries->Num(); ++i)
                out[TEValueConverter<K>::FromValue((*entries)[i].Key)] =
                    TEValueConverter<V>::FromValue((*entries)[i].Value);
        }
        return out;
    }

    static TScriptValue ToValue(const TEMap<K, V> &map)
    {
        TScriptValue out = TScriptValue::Map();
        map.ForEach([&](const K &k, const V &v)
                    { out.MapSet(TEValueConverter<K>::ToValue(k), TEValueConverter<V>::ToValue(v)); });
        return out;
    }
};

template <typename T> struct TEValueConverter<TESet<T>>
{
    static TESet<T> FromValue(const TScriptValue &val)
    {
        TESet<T> out;
        if (const auto *elems = val.GetSetElements())
        {
            for (size_t i = 0; i < elems->Num(); ++i)
                out.Add(TEValueConverter<T>::FromValue((*elems)[i]));
        }
        return out;
    }

    static TScriptValue ToValue(const TESet<T> &set)
    {
        TScriptValue out = TScriptValue::Set();
        for (const auto &elem : set)
            out.SetAdd(TEValueConverter<T>::ToValue(elem));
        return out;
    }
};

template <> struct TEValueConverter<TScriptValue>
{
    static TScriptValue FromValue(const TScriptValue &val) { return val; }
    static TScriptValue ToValue(const TScriptValue &val) { return val; }
};

template <typename T> struct TEValueConverter<T *>
{
    static T *FromValue(const TScriptValue &val)
    {
        if (val.IsObjectRef())
            return reinterpret_cast<T *>(static_cast<uintptr_t>(val.AsHandle().id));
        return nullptr;
    }

    static TScriptValue ToValue(T *ptr)
    {
        return ptr ? TScriptValue::ObjectRef(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(ptr)))
                   : TScriptValue::Nil();
    }
};

template <typename T> struct TETypeTraits
{
    static TEString GetName()
    {
        using CleanT = std::decay_t<T>;
        if constexpr (std::is_same_v<CleanT, void>)
            return "Void";
        else if constexpr (std::is_same_v<CleanT, bool>)
            return "Bool";
        else if constexpr (std::is_same_v<CleanT, int32_t>)
            return "Int";
        else if constexpr (std::is_same_v<CleanT, int64_t>)
            return "Int64";
        else if constexpr (std::is_same_v<CleanT, uint32_t>)
            return "UInt";
        else if constexpr (std::is_same_v<CleanT, uint64_t>)
            return "UInt64";
        else if constexpr (std::is_same_v<CleanT, float>)
            return "Float";
        else if constexpr (std::is_same_v<CleanT, double>)
            return "Double";
        else if constexpr (std::is_same_v<CleanT, TEString>)
            return "String";
        else if constexpr (std::is_same_v<CleanT, TEVector2>)
            return "Vector2";
        else if constexpr (std::is_same_v<CleanT, TEVector>)
            return "Vector3";
        else if constexpr (std::is_same_v<CleanT, TEVector4>)
            return "Vector4";
        else if constexpr (std::is_same_v<CleanT, TScriptEntityRef>)
            return "Entity";
        else if constexpr (requires { CleanT::StaticClassName; })
            return CleanT::StaticClassName;
        else if constexpr (requires { CleanT::StaticStructName; })
            return CleanT::StaticStructName;
        else
            return "";
    }

    static TEContainerKind GetContainerKind() { return TEContainerKind::Single; }
};

template <typename T> struct TETypeTraits<TEArray<T>>
{
    static TEString GetName() { return TETypeTraits<T>::GetName(); }
    static TEContainerKind GetContainerKind() { return TEContainerKind::Array; }
};

template <typename K, typename V> struct TETypeTraits<TEMap<K, V>>
{
    static TEString GetName() { return TETypeTraits<V>::GetName(); }
    static TEContainerKind GetContainerKind() { return TEContainerKind::Map; }
};

template <typename T> struct TETypeTraits<TESet<T>>
{
    static TEString GetName() { return TETypeTraits<T>::GetName(); }
    static TEContainerKind GetContainerKind() { return TEContainerKind::Set; }
};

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

    void RegisterAssetType(const TEString &typeName, const TEArray<TEString> &extensions, const TEString &iconPath,
                           const TEString &parentType = "Asset", TETypeSource source = TETypeSource::Native,
                           const TEString &sourceAssetPath = "");
    void UnregisterAssetType(const TEString &typeName);

    void UnregisterTypesBySourcePath(const TEString &assetPath);

    const TEClass *FindClass(const TEString &name) const;
    TEClass *FindClassMutable(const TEString &name);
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
    void SetRegistrationOwner(const TEString &ownerName);
    const TEString &GetRegistrationOwner() const;
    void UnregisterByOwner(const TEString &ownerName);
    void ClearPluginRegistrations();

    // Pluggable Network Serializers (indexed directly by TETypeId)
    void RegisterNetSerializer(TETypeId typeId, TENetTypeSerializer serializer);
    const TENetTypeSerializer *FindNetSerializer(TETypeId typeId) const;

    // Function Registration & Dense TEFuncId Table (with free-list recycling)
    TEFuncId RegisterFunctionDesc(const TEFunctionDesc &desc);
    void RegisterFunction(const TEString &name, TEFunctionThunk fn, uint32_t flags = TEFunc_ScriptCallable);
    void UnregisterFunction(const TEString &name);

    const TEFunctionDesc *FindFunction(const TEString &name) const;
    const TEFunctionDesc *FindFunctionById(TEFuncId funcId) const;
    TEFuncId FindFuncId(const TEString &name) const;
    const TEMap<TEString, TEFuncId> &GetAllFunctionIds() const { return m_NameToFuncId; }
    const TEArray<TEFunctionDesc> &GetAllFunctionDescs() const { return m_Functions; }

    TScriptValue CallUnifiedFunction(const TEString &name, TESpan<const TScriptValue> args) const;
    TScriptValue CallFunctionById(TEFuncId funcId, void *instance, TESpan<const TScriptValue> args) const;

private:
    TETypeId InternTypeIdLocked(const TEString &typeName);
    TEFuncId AllocFuncIdLocked();
    void RebuildDescriptorAncestorsLocked(TETypeId typeId);
    void RebuildAllAncestorsLocked();
    void UpsertDescriptorLocked(const TETypeDescriptor &desc, const TEString &parentName);
    void RemoveDescriptorLocked(const TEString &name);

    mutable TEMutex m_Mutex;
    uint64_t m_Generation = 1;
    bool m_PrimitivesRegistered = false;

    TEMap<TEString, TETypeId> m_NameToTypeId;
    TEArray<TETypeDescriptor> m_Descriptors; // Index 0 reserved invalid
    TEArray<TETypeId> m_FreeTypeIds;

    TEArray<TENetTypeSerializer> m_NetSerializers;

    TEMap<TEString, TEClass> m_Classes;
    TEMap<TEString, TEStruct> m_Structs;
    TEMap<TEString, TEReflectedEnum> m_Enums;
    TEMap<TEString, TEAssetTypeInfo> m_AssetTypes;

    TEMap<TEString, TEFuncId> m_NameToFuncId;
    TEArray<TEFunctionDesc> m_Functions; // Index 0 reserved invalid
    TEArray<TEFuncId> m_FreeFuncIds;

    TESet<TEString> m_PluginOwnedClasses;
    TESet<TEString> m_PluginOwnedStructs;
    TESet<TEString> m_PluginOwnedEnums;
    TESet<TEString> m_PluginOwnedAssetTypes;
    TESet<TEString> m_PluginOwnedFunctions;

    TEMap<TEString, TEString> m_ClassOwners;
    TEMap<TEString, TEString> m_StructOwners;
    TEMap<TEString, TEString> m_EnumOwners;
    TEMap<TEString, TEString> m_AssetTypeOwners;
    TEMap<TEString, TEString> m_FunctionOwners;
};

template <typename Arg> struct TEArgUnwrapper
{
    using Decayed = std::decay_t<Arg>;
    Decayed Value;
    bool Valid = true;

    explicit TEArgUnwrapper(const TScriptValue &v) : Value(TEValueConverter<Decayed>::FromValue(v)) {}
    Decayed &Get() { return Value; }
};

template <typename T> struct TEArgUnwrapper<const T &>
{
    using Decayed = std::decay_t<T>;
    Decayed Value;
    bool Valid = true;

    explicit TEArgUnwrapper(const TScriptValue &v) : Value(TEValueConverter<Decayed>::FromValue(v)) {}
    const Decayed &Get() const { return Value; }
};

template <typename T> struct TEArgUnwrapper<T &>
{
    T *Ptr = nullptr;
    bool Valid = false;

    explicit TEArgUnwrapper(const TScriptValue &v)
    {
        Ptr = TEValueConverter<T *>::FromValue(v);
        Valid = (Ptr != nullptr);
    }
    T &Get() { return *Ptr; }
};

template <typename Ret, typename Fn, typename... UnwrappedArgs>
inline TScriptValue TEInvokeUnwrapped(Fn &&fn, UnwrappedArgs &&...unwrapped)
{
    if (!(unwrapped.Valid && ...))
        return TScriptValue::Nil();
    if constexpr (std::is_void_v<Ret>)
    {
        fn(unwrapped.Get()...);
        return TScriptValue::Nil();
    }
    else
    {
        auto res = fn(unwrapped.Get()...);
        return TEValueConverter<std::decay_t<Ret>>::ToValue(res);
    }
}

template <typename Ret, typename... Args>
inline TEFunctionDesc MakeFunctionDesc(const TEString &name, Ret (*func)(Args...),
                                       uint32_t flags = TEFunc_ScriptCallable | TEFunc_Static)
{
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    auto &reg = TEReflectionRegistry::Get();
    TEString retName = TETypeTraits<Ret>::GetName();
    desc.ReturnTypeId = retName.IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(retName);
    (desc.Params.Add(TEFunctionParam(
         "",
         TETypeTraits<Args>::GetName().IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(TETypeTraits<Args>::GetName()),
         TETypeTraits<Args>::GetContainerKind())),
     ...);
    desc.Thunk = [func](void *, TESpan<const TScriptValue> rawArgs) -> TScriptValue
    {
        return [&]<std::size_t... I>(std::index_sequence<I...>) -> TScriptValue
        {
            return TEInvokeUnwrapped<Ret>(func,
                                          TEArgUnwrapper<Args>(I < rawArgs.size() ? rawArgs[I] : TScriptValue())...);
        }(std::index_sequence_for<Args...>{});
    };
    return desc;
}

template <typename Class, typename Ret, typename... Args>
inline TEFunctionDesc MakeFunctionDesc(const TEString &name, Ret (Class::*method)(Args...),
                                       uint32_t flags = TEFunc_ScriptCallable)
{
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    auto &reg = TEReflectionRegistry::Get();
    TEString ownerName = TETypeTraits<Class>::GetName();
    desc.OwnerTypeId = ownerName.IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(ownerName);
    TEString retName = TETypeTraits<Ret>::GetName();
    desc.ReturnTypeId = retName.IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(retName);
    (desc.Params.Add(TEFunctionParam(
         "",
         TETypeTraits<Args>::GetName().IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(TETypeTraits<Args>::GetName()),
         TETypeTraits<Args>::GetContainerKind())),
     ...);
    desc.Thunk = [method](void *instance, TESpan<const TScriptValue> rawArgs) -> TScriptValue
    {
        if (!instance)
            return TScriptValue::Nil();
        Class *obj = static_cast<Class *>(instance);
        return [&]<std::size_t... I>(std::index_sequence<I...>) -> TScriptValue
        {
            return TEInvokeUnwrapped<Ret>([obj, method](Args... a) -> Ret
                                          { return (obj->*method)(static_cast<Args>(a)...); },
                                          TEArgUnwrapper<Args>(I < rawArgs.size() ? rawArgs[I] : TScriptValue())...);
        }(std::index_sequence_for<Args...>{});
    };
    return desc;
}

template <typename Class, typename Ret, typename... Args>
inline TEFunctionDesc MakeFunctionDesc(const TEString &name, Ret (Class::*method)(Args...) const,
                                       uint32_t flags = TEFunc_ScriptCallable | TEFunc_Pure)
{
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    auto &reg = TEReflectionRegistry::Get();
    TEString ownerName = TETypeTraits<Class>::GetName();
    desc.OwnerTypeId = ownerName.IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(ownerName);
    TEString retName = TETypeTraits<Ret>::GetName();
    desc.ReturnTypeId = retName.IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(retName);
    (desc.Params.Add(TEFunctionParam(
         "",
         TETypeTraits<Args>::GetName().IsEmpty() ? TE_INVALID_TYPE_ID : reg.InternTypeId(TETypeTraits<Args>::GetName()),
         TETypeTraits<Args>::GetContainerKind())),
     ...);
    desc.Thunk = [method](void *instance, TESpan<const TScriptValue> rawArgs) -> TScriptValue
    {
        if (!instance)
            return TScriptValue::Nil();
        const Class *obj = static_cast<const Class *>(instance);
        return [&]<std::size_t... I>(std::index_sequence<I...>) -> TScriptValue
        {
            return TEInvokeUnwrapped<Ret>([obj, method](Args... a) -> Ret
                                          { return (obj->*method)(static_cast<Args>(a)...); },
                                          TEArgUnwrapper<Args>(I < rawArgs.size() ? rawArgs[I] : TScriptValue())...);
        }(std::index_sequence_for<Args...>{});
    };
    return desc;
}

template <typename Callable>
inline TEFunctionDesc MakeFunctionDesc(const TEString &name, Callable &&fn, uint32_t flags = TEFunc_ScriptCallable)
{
    using CleanT = std::decay_t<Callable>;
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    if constexpr (std::is_invocable_r_v<TScriptValue, CleanT, void *, TESpan<const TScriptValue>>)
    {
        desc.Thunk = TEFunctionThunk(TEForward<Callable>(fn));
    }
    else if constexpr (std::is_invocable_r_v<TScriptValue, CleanT, TESpan<const TScriptValue>>)
    {
        desc.Thunk = [callable = TEForward<Callable>(fn)](void *, TESpan<const TScriptValue> args) -> TScriptValue
        { return callable(args); };
    }
    else if constexpr (std::is_invocable_r_v<TScriptValue, CleanT, const TEArray<TScriptValue> &>)
    {
        desc.Thunk = [callable = TEForward<Callable>(fn)](void *, TESpan<const TScriptValue> args) -> TScriptValue
        {
            TEArray<TScriptValue> arr;
            arr.Reserve(args.size());
            for (size_t i = 0; i < args.size(); ++i)
                arr.Add(args[i]);
            return callable(arr);
        };
    }
    return desc;
}

// String codec used by TEHT-generated reflection files (Artifacts/Generated/Reflection/*.gen.cpp).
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

// =========================================================================
// Extensible Native Type Registry (Phase 8A — TE_NATIVE_TYPE)
// Allows engine and game modules to register first-class native types
// (e.g. GameplayTag, TECurveFloat, TERuntimeFloatCurve) with zero hardcoding.
// =========================================================================
struct TENativeTypeInfo
{
    TEString Name;
    size_t SizeBytes = 0;
    size_t Alignment = 0;
    TEString (*ToStringFn)(const void *ptr) = nullptr;
    bool (*FromStringFn)(void *ptr, const TEString &str) = nullptr;
};

class TENativeTypeRegistry
{
public:
    static TENativeTypeRegistry &Get()
    {
        static TENativeTypeRegistry s_Instance;
        return s_Instance;
    }

    void Register(const TENativeTypeInfo &info) { m_Types[info.Name] = info; }

    const TENativeTypeInfo *Find(const TEString &name) const { return m_Types.Find(name); }

    bool IsRegistered(const TEString &name) const { return m_Types.Find(name) != nullptr; }

    size_t GetCount() const { return m_Types.Size(); }

private:
    TEMap<TEString, TENativeTypeInfo> m_Types;
};

template <typename T> struct TENativeTypeAutoRegister
{
    TENativeTypeAutoRegister(const char *typeName, TEString (*toStr)(const void *) = nullptr,
                             bool (*fromStr)(void *, const TEString &) = nullptr)
    {
        TENativeTypeInfo info;
        info.Name = typeName;
        info.SizeBytes = sizeof(T);
        info.Alignment = alignof(T);
        info.ToStringFn = toStr;
        info.FromStringFn = fromStr;
        TENativeTypeRegistry::Get().Register(info);
    }
};

// Note: TE_NATIVE_TYPE(TypeName) is defined in PreRequisites.h alongside TE_CLASS, TE_STRUCT, TE_ENUM, and TE_FUNCTION.

// Legacy manual TE_REGISTER_CLASS_*, TE_REGISTER_STRUCT_*, TE_REGISTER_ENUM_*, and TE_REGISTER_FUNCTION macros
// have been deleted. Use TE_CLASS(), TE_STRUCT(), TE_ENUM(), TE_PROPERTY(), TE_FUNCTION(), and TEHT codegen.
