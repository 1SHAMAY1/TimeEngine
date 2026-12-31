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
class TEClass;

// =============================================================================
// Inline Zero-Alloc EditCondition Evaluator (supports bool vars, zero-arg bool
// functions, !, &&, ||, ==, !=, parentheses)
// =============================================================================
enum class TECondOp : uint8_t
{
    LoadSymbol,
    PushLiteral,
    Not,
    And,
    Or,
    Eq,
    NotEq
};

struct TE_API TECondInstr
{
    TECondOp Op = TECondOp::LoadSymbol;
    int32_t SlotIndex = -1;
    TEFuncId FuncId = TE_INVALID_FUNC_ID;
    TEString Symbol;
};

struct TE_API TECompiledCondition
{
    TEFixedArray<TECondInstr, 8> Ops{};
    uint8_t Count = 0;
    bool Valid = false;

    bool Compile(TEStringView expr, const TEClass *ownerClass = nullptr);
    bool Evaluate(const TEClass *ownerClass, void *instance) const;
    bool EvaluateWithResolver(const TEFunction<bool(const TEString &, TEString &outVal)> &resolver) const;
};

// Compile-time reflection scalar type traits (strictly built on TEPlumbing.hpp)
template <typename T> inline constexpr bool TEIsReflectedBool_v = TEIsSame_v<TERemoveCV_t<T>, bool>;

template <typename T>
inline constexpr bool TEIsReflectedChar_v =
    TEIsSame_v<TERemoveCV_t<T>, char> || TEIsSame_v<TERemoveCV_t<T>, wchar_t> ||
    TEIsSame_v<TERemoveCV_t<T>, char16_t> || TEIsSame_v<TERemoveCV_t<T>, char32_t>;

template <typename T>
inline constexpr bool TEIsReflectedNumeric_v =
    (TEIsIntegral_v<TERemoveCV_t<T>> || TEIsFloatingPoint_v<TERemoveCV_t<T>>) && !TEIsReflectedBool_v<T> &&
    !TEIsReflectedChar_v<T>;

// Cold rare metadata allocated lazily ONLY when Tooltip / OnRepFunc / EditCondition / UI hints are used
struct TE_API TEPropertyRareMeta
{
    TEString Tooltip;
    TEString OnRepFunc;
    TEString EditConditionExpr;
    TECompiledCondition CompiledCondition;
    bool HasClampMin = false;
    bool HasClampMax = false;
    double ClampMin = 0.0;
    double ClampMax = 0.0;
    TEPropertySliderType SliderType = TEPropertySliderType::None;
    TEPropertySliderThumb SliderThumb = TEPropertySliderThumb::Pill;
    bool HasExplicitThumb = false;
    TEPropertyBoolStyle BoolStyle = TEPropertyBoolStyle::Toggle;
};

struct TE_API TEFunctionRareMeta
{
    TEString Tooltip;
};

using TENetAuthorityHook =
    TEFunction<bool(TEFunctionAuthorityGuard guard, void *instance, const TEString &funcName)>;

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

enum TEContainerMaskFlags : uint8
{
    TEContainerMask_None = 0,
    TEContainerMask_Single = 1u << 0,
    TEContainerMask_Array = 1u << 1,
    TEContainerMask_Set = 1u << 2,
    TEContainerMask_Map = 1u << 3,
    TEContainerMask_All = TEContainerMask_Single | TEContainerMask_Array | TEContainerMask_Set | TEContainerMask_Map
};

class TEReflectionRegistry;

struct TE_API TENetTypeSerializer
{
    TEFunction<void(const void *, BitStreamWriter &)> SerializeFn;
    TEFunction<void(void *, BitStreamReader &)> DeserializeFn;
};

using TEPropToStringAtFn = TEString (*)(const void *fieldPtr);
using TEPropFromStringAtFn = bool (*)(void *fieldPtr, const TEString &str);

enum class TEPropScalarTag : uint8_t
{
    Custom = 0,
    Bool,
    Int32,
    UInt32,
    Int64,
    UInt64,
    Float,
    Double,
    String,
    Vec2,
    Vec3,
    Vec4
};

class TE_API TEProperty
{
public:
    static constexpr uint8_t kCoreAccessStaticMask = 0x07u;
    static constexpr uint8_t kCoreReadOnlyBit = 1u << 3;
    static constexpr uint8_t kCorePersistShift = 4u;
    static constexpr uint8_t kCorePersistMask = 0x03u << kCorePersistShift;
    static constexpr uint8_t kCoreRepTypeShift = 6u;
    static constexpr uint8_t kCoreRepTypeMask = 0x03u << kCoreRepTypeShift;

    static constexpr uint8_t kNetRepMethodMask = 0x03u;
    static constexpr uint8_t kNetInitialOnlyBit = 1u << 2;
    static constexpr uint8_t kNetUnreliableBit = 1u << 3;
    static constexpr uint8_t kNetCondHidesBit = 1u << 4;

    TEProperty() = default;
    TEProperty(const TEProperty &other)
        : m_Name(other.m_Name), m_DisplayName(other.m_DisplayName), m_Category(other.m_Category),
          m_TypeName(other.m_TypeName), m_Offset(other.m_Offset), m_Size(other.m_Size), m_StaticPtr(other.m_StaticPtr),
          m_NameHash(other.m_NameHash), m_TypeNameHash(other.m_TypeNameHash), m_TypeId(other.m_TypeId),
          m_KeyTypeId(other.m_KeyTypeId), m_Container(other.m_Container), m_CoreBits(other.m_CoreBits),
          m_NetUIBits(other.m_NetUIBits), m_ScalarTag(other.m_ScalarTag), m_Flags(other.m_Flags), m_RepSlot(other.m_RepSlot),
          m_DefaultValue(other.m_DefaultValue), m_ToStringAtFn(other.m_ToStringAtFn),
          m_FromStringAtFn(other.m_FromStringAtFn), m_ToStringFn(other.m_ToStringFn),
          m_FromStringFn(other.m_FromStringFn), m_ToValueFn(other.m_ToValueFn), m_FromValueFn(other.m_FromValueFn),
          m_NetSerializeFn(other.m_NetSerializeFn), m_NetDeserializeFn(other.m_NetDeserializeFn),
          m_OnRepFn(other.m_OnRepFn)
#if !defined(TE_SHIPPING)
          , m_EditCondition(other.m_EditCondition), m_DrawFn(other.m_DrawFn)
#endif
    {
        if (other.m_RareMeta)
            m_RareMeta = CreateScope<TEPropertyRareMeta>(*other.m_RareMeta);
    }

    TEProperty &operator=(const TEProperty &other)
    {
        if (this == &other)
            return *this;
        m_Name = other.m_Name;
        m_DisplayName = other.m_DisplayName;
        m_Category = other.m_Category;
        m_TypeName = other.m_TypeName;
        m_Offset = other.m_Offset;
        m_Size = other.m_Size;
        m_StaticPtr = other.m_StaticPtr;
        m_NameHash = other.m_NameHash;
        m_TypeNameHash = other.m_TypeNameHash;
        m_TypeId = other.m_TypeId;
        m_KeyTypeId = other.m_KeyTypeId;
        m_Container = other.m_Container;
        m_CoreBits = other.m_CoreBits;
        m_NetUIBits = other.m_NetUIBits;
        m_ScalarTag = other.m_ScalarTag;
        m_Flags = other.m_Flags;
        m_RepSlot = other.m_RepSlot;
        m_DefaultValue = other.m_DefaultValue;
        m_ToStringAtFn = other.m_ToStringAtFn;
        m_FromStringAtFn = other.m_FromStringAtFn;
        m_ToStringFn = other.m_ToStringFn;
        m_FromStringFn = other.m_FromStringFn;
        m_ToValueFn = other.m_ToValueFn;
        m_FromValueFn = other.m_FromValueFn;
        m_NetSerializeFn = other.m_NetSerializeFn;
        m_NetDeserializeFn = other.m_NetDeserializeFn;
        m_OnRepFn = other.m_OnRepFn;
#if !defined(TE_SHIPPING)
        m_EditCondition = other.m_EditCondition;
        m_DrawFn = other.m_DrawFn;
#endif
        if (other.m_RareMeta)
            m_RareMeta = CreateScope<TEPropertyRareMeta>(*other.m_RareMeta);
        else
            m_RareMeta.Reset();
        return *this;
    }

    TEProperty(TEProperty &&) noexcept = default;
    TEProperty &operator=(TEProperty &&) noexcept = default;

    // Fast path for TEHT-generated native properties: uses shared per-type raw codec pointers (zero std::function
    // instantiations or lambdas) and defers TypeId interning until RegisterType/RegisterStruct under one lock.
    static TEProperty MakeNative(const char *name, const char *typeName, size_t offset, size_t size,
                                 TEPropToStringAtFn toStrAt, TEPropFromStringAtFn fromStrAt,
                                 void *staticPtr = nullptr)
    {
        TEProperty prop;
        prop.m_Name = name;
        prop.m_DisplayName = name;
        prop.m_TypeName = typeName;
        prop.m_Offset = offset;
        prop.m_Size = size;
        prop.m_StaticPtr = staticPtr;
        prop.m_NameHash = TEHashId(name);
        prop.m_TypeNameHash = TEHashId(typeName);
        prop.m_ToStringAtFn = toStrAt;
        prop.m_FromStringAtFn = fromStrAt;
        prop.RefreshScalarTag();
        return prop;
    }

    TEProperty(const TEString &name, const TEString &typeName, size_t offset = 0, size_t size = 0,
               TEFunction<TEString(const void *)> toStringFn = nullptr,
               TEFunction<bool(void *, const TEString &)> fromStringFn = nullptr,
               TEContainerKind container = TEContainerKind::Single, const TEString &defaultValue = "",
               uint32_t flags = TEProp_EditAnywhere | TEProp_ScriptReadWrite, const TEString &displayName = "",
               const TEString &category = "", TEMemberModifiers modifiers = TEMemberModifiers::Public())
        : m_Name(name), m_DisplayName(displayName.IsEmpty() ? name : displayName), m_Category(category),
          m_TypeName(typeName), m_Offset(offset), m_Size(size), m_NameHash(TEHashId(name)),
          m_TypeNameHash(TEHashId(typeName)), m_Container(container), m_Flags(flags), m_DefaultValue(defaultValue),
          m_ToStringFn(toStringFn), m_FromStringFn(fromStringFn)
    {
        SetModifiers(modifiers);
        SyncBitsFromFlags(flags);
        RefreshScalarTag();
    }

    const TEString &GetName() const { return m_Name; }
    uint64_t GetNameHash() const { return m_NameHash; }
    uint64_t GetTypeNameHash() const { return m_TypeNameHash; }
    void SetTypeNameHash(uint64_t hash)
    {
        m_TypeNameHash = hash;
        RefreshScalarTag();
    }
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

    // Packed 1B Modifiers (Access + Static)
    TEMemberModifiers GetModifiers() const { return TEMemberModifiers(static_cast<uint8_t>(m_CoreBits & kCoreAccessStaticMask)); }
    void SetModifiers(TEMemberModifiers mods)
    {
        m_CoreBits = static_cast<uint8_t>((m_CoreBits & ~kCoreAccessStaticMask) | (mods.Bits & kCoreAccessStaticMask));
    }
    TEAccessLevel GetAccess() const { return GetModifiers().GetAccess(); }
    bool IsPublic() const { return GetModifiers().IsPublic(); }
    bool IsStatic() const { return GetModifiers().IsStatic(); }

    // Packed Property Specifier Accessors
    TEPropertyEditability GetEditability() const
    {
        return (m_CoreBits & kCoreReadOnlyBit) != 0 ? TEPropertyEditability::ReadOnly
                                                    : TEPropertyEditability::EditAnywhere;
    }
    void SetEditability(TEPropertyEditability edit)
    {
        if (edit == TEPropertyEditability::ReadOnly)
        {
            m_CoreBits |= kCoreReadOnlyBit;
            m_Flags = (m_Flags & ~TEProp_EditAnywhere) | TEProp_ReadOnly;
        }
        else
        {
            m_CoreBits &= static_cast<uint8_t>(~kCoreReadOnlyBit);
            m_Flags = (m_Flags & ~TEProp_ReadOnly) | TEProp_EditAnywhere;
        }
    }
    bool IsReadOnly() const { return GetEditability() == TEPropertyEditability::ReadOnly; }

    TEPropertyPersistence GetPersistence() const
    {
        return static_cast<TEPropertyPersistence>((m_CoreBits & kCorePersistMask) >> kCorePersistShift);
    }
    void SetPersistence(TEPropertyPersistence persist)
    {
        m_CoreBits = static_cast<uint8_t>((m_CoreBits & ~kCorePersistMask) |
                                          ((static_cast<uint8_t>(persist) & 0x03u) << kCorePersistShift));
        m_Flags &= ~(TEProp_Transient | TEProp_Config);
        if (persist == TEPropertyPersistence::Transient)
            m_Flags |= TEProp_Transient;
        else if (persist == TEPropertyPersistence::Config)
            m_Flags |= TEProp_Config;
    }
    bool IsTransient() const { return GetPersistence() == TEPropertyPersistence::Transient; }
    bool IsConfig() const { return GetPersistence() == TEPropertyPersistence::Config; }

    TEPropertyRepType GetRepType() const
    {
        return static_cast<TEPropertyRepType>((m_CoreBits & kCoreRepTypeMask) >> kCoreRepTypeShift);
    }
    void SetRepType(TEPropertyRepType repType)
    {
        m_CoreBits = static_cast<uint8_t>((m_CoreBits & ~kCoreRepTypeMask) |
                                          ((static_cast<uint8_t>(repType) & 0x03u) << kCoreRepTypeShift));
        m_Flags &= ~(TEProp_Replicated | TEProp_OnRep);
        if (repType == TEPropertyRepType::Replicated)
            m_Flags |= TEProp_Replicated;
        else if (repType == TEPropertyRepType::OnRep)
            m_Flags |= (TEProp_Replicated | TEProp_OnRep);
    }

    TEPropertyRepMethod GetRepMethod() const { return static_cast<TEPropertyRepMethod>(m_NetUIBits & kNetRepMethodMask); }
    void SetRepMethod(TEPropertyRepMethod method)
    {
        m_NetUIBits = static_cast<uint8_t>((m_NetUIBits & ~kNetRepMethodMask) | (static_cast<uint8_t>(method) & kNetRepMethodMask));
        m_Flags &= ~(TEProp_OwnerOnly | TEProp_SkipOwner | TEProp_ServerOnly);
        if (method == TEPropertyRepMethod::RepOwnerOnly)
            m_Flags |= TEProp_OwnerOnly;
        else if (method == TEPropertyRepMethod::SimulatedOnly)
            m_Flags |= TEProp_SkipOwner;
        else if (method == TEPropertyRepMethod::ServerOnly)
            m_Flags |= TEProp_ServerOnly;
    }
    bool IsOwnerOnly() const { return GetRepMethod() == TEPropertyRepMethod::RepOwnerOnly; }
    bool IsSimulatedOnly() const { return GetRepMethod() == TEPropertyRepMethod::SimulatedOnly; }
    bool IsServerOnly() const { return GetRepMethod() == TEPropertyRepMethod::ServerOnly; }

    bool IsInitialOnly() const { return (m_NetUIBits & kNetInitialOnlyBit) != 0; }
    void SetInitialOnly(bool v)
    {
        if (v)
        {
            m_NetUIBits |= kNetInitialOnlyBit;
            m_Flags |= TEProp_InitialOnly;
        }
        else
        {
            m_NetUIBits &= static_cast<uint8_t>(~kNetInitialOnlyBit);
            m_Flags &= ~TEProp_InitialOnly;
        }
    }

    TENetReliability GetReliability() const
    {
        return (m_NetUIBits & kNetUnreliableBit) != 0 ? TENetReliability::Unreliable : TENetReliability::Reliable;
    }
    void SetReliability(TENetReliability rel)
    {
        if (rel == TENetReliability::Unreliable)
        {
            m_NetUIBits |= kNetUnreliableBit;
            m_Flags |= TEProp_Unreliable;
        }
        else
        {
            m_NetUIBits &= static_cast<uint8_t>(~kNetUnreliableBit);
            m_Flags &= ~TEProp_Unreliable;
        }
    }
    bool IsReliable() const { return GetReliability() == TENetReliability::Reliable; }
    bool IsUnreliable() const { return GetReliability() == TENetReliability::Unreliable; }

    bool IsEditConditionHides() const { return (m_NetUIBits & kNetCondHidesBit) != 0; }
    void SetEditConditionHides(bool hides)
    {
        if (hides)
            m_NetUIBits |= kNetCondHidesBit;
        else
            m_NetUIBits &= static_cast<uint8_t>(~kNetCondHidesBit);
    }

    // Lazy Cold Metadata (0 heap allocs until Tooltip / OnRepFunc / EditCondition is set)
    bool HasRareMeta() const { return m_RareMeta != nullptr; }
    const TEPropertyRareMeta *GetRareMeta() const { return m_RareMeta.Get(); }

    const TEString &GetTooltip() const
    {
        static const TEString s_Empty;
        return m_RareMeta ? m_RareMeta->Tooltip : s_Empty;
    }
    void SetTooltip(const TEString &tooltip)
    {
        if (tooltip.IsEmpty())
        {
            if (m_RareMeta)
                m_RareMeta->Tooltip.Clear();
            return;
        }
        EnsureRareMeta().Tooltip = tooltip;
    }

    const TEString &GetOnRepFunc() const
    {
        static const TEString s_Empty;
        return m_RareMeta ? m_RareMeta->OnRepFunc : s_Empty;
    }
    void SetOnRepFunc(const TEString &fnName)
    {
        if (fnName.IsEmpty())
        {
            if (m_RareMeta)
                m_RareMeta->OnRepFunc.Clear();
            return;
        }
        EnsureRareMeta().OnRepFunc = fnName;
        SetRepType(TEPropertyRepType::OnRep);
    }

    const TEString &GetEditConditionExpr() const
    {
        static const TEString s_Empty;
        return m_RareMeta ? m_RareMeta->EditConditionExpr : s_Empty;
    }
    void SetEditConditionExpr(const TEString &expr, bool hides = false, const TEClass *ownerClass = nullptr)
    {
        SetEditConditionHides(hides && !expr.IsEmpty());
        if (expr.IsEmpty())
        {
            if (m_RareMeta)
            {
                m_RareMeta->EditConditionExpr.Clear();
                m_RareMeta->CompiledCondition = TECompiledCondition{};
            }
            return;
        }
        TEPropertyRareMeta &meta = EnsureRareMeta();
        meta.EditConditionExpr = expr;
        meta.CompiledCondition.Compile(TEStringView(expr.c_str(), expr.Len()), ownerClass);
    }

    bool EvaluateEditCondition(const TEClass *ownerClass, void *instance) const
    {
        if (m_RareMeta && !m_RareMeta->EditConditionExpr.IsEmpty())
            return m_RareMeta->CompiledCondition.Evaluate(ownerClass, instance);
#if !defined(TE_SHIPPING)
        if (m_EditCondition)
            return m_EditCondition(instance);
#endif
        return true;
    }

    bool EvaluateEditConditionWithResolver(const TEFunction<bool(const TEString &, TEString &outVal)> &resolver,
                                           void *instance) const
    {
        if (m_RareMeta && !m_RareMeta->EditConditionExpr.IsEmpty())
            return m_RareMeta->CompiledCondition.EvaluateWithResolver(resolver);
#if !defined(TE_SHIPPING)
        if (m_EditCondition)
            return m_EditCondition(instance);
#endif
        return true;
    }

    bool HasClampMin() const { return m_RareMeta && m_RareMeta->HasClampMin; }
    bool HasClampMax() const { return m_RareMeta && m_RareMeta->HasClampMax; }
    double GetClampMin() const { return m_RareMeta ? m_RareMeta->ClampMin : 0.0; }
    double GetClampMax() const { return m_RareMeta ? m_RareMeta->ClampMax : 0.0; }
    TEPropertySliderType GetSliderType() const
    {
        return m_RareMeta ? m_RareMeta->SliderType : TEPropertySliderType::None;
    }
    TEPropertySliderThumb GetSliderThumb() const
    {
        return m_RareMeta ? m_RareMeta->SliderThumb : TEPropertySliderThumb::Pill;
    }
    bool HasExplicitSliderThumb() const { return m_RareMeta && m_RareMeta->HasExplicitThumb; }
    TEPropertyBoolStyle GetBoolStyle() const
    {
        return m_RareMeta ? m_RareMeta->BoolStyle : TEPropertyBoolStyle::Toggle;
    }

    void SetClampRange(bool hasMin, double minVal, bool hasMax, double maxVal)
    {
        if (!hasMin && !hasMax)
        {
            if (m_RareMeta)
            {
                m_RareMeta->HasClampMin = false;
                m_RareMeta->HasClampMax = false;
                m_RareMeta->ClampMin = 0.0;
                m_RareMeta->ClampMax = 0.0;
            }
            return;
        }
        TEPropertyRareMeta &meta = EnsureRareMeta();
        meta.HasClampMin = hasMin;
        meta.HasClampMax = hasMax;
        meta.ClampMin = hasMin ? minVal : 0.0;
        meta.ClampMax = hasMax ? maxVal : 0.0;
    }

    void SetSliderStyle(TEPropertySliderType type, TEPropertySliderThumb thumb = TEPropertySliderThumb::Pill,
                        bool explicitThumb = false)
    {
        if (type == TEPropertySliderType::None && !explicitThumb)
        {
            if (m_RareMeta)
            {
                m_RareMeta->SliderType = TEPropertySliderType::None;
                m_RareMeta->SliderThumb = TEPropertySliderThumb::Pill;
                m_RareMeta->HasExplicitThumb = false;
            }
            return;
        }
        TEPropertyRareMeta &meta = EnsureRareMeta();
        meta.SliderType = type;
        meta.SliderThumb = thumb;
        meta.HasExplicitThumb = explicitThumb;
    }

    void SetBoolStyle(TEPropertyBoolStyle style)
    {
        if (style == TEPropertyBoolStyle::Toggle)
        {
            if (m_RareMeta)
                m_RareMeta->BoolStyle = TEPropertyBoolStyle::Toggle;
            return;
        }
        EnsureRareMeta().BoolStyle = style;
    }

    void ApplySpec(const TEPropertySpec &spec, TEMemberModifiers mods, const TEClass *ownerClass = nullptr)
    {
        SetModifiers(mods);
        if (!spec.DisplayName.IsEmpty())
            m_DisplayName = spec.DisplayName;
        m_Category = spec.Category;
        SetEditability(spec.Editability);
        SetPersistence(spec.Persistence);
        SetRepType(spec.RepType);
        SetRepMethod(spec.RepMethod);
        SetInitialOnly(spec.InitialOnly);
        SetReliability(spec.Reliability);
        if (!spec.Tooltip.IsEmpty())
            SetTooltip(spec.Tooltip);
        if (!spec.OnRepFunc.IsEmpty())
            SetOnRepFunc(spec.OnRepFunc);
        if (!spec.EditCondition.IsEmpty())
            SetEditConditionExpr(spec.EditCondition, spec.EditConditionHides, ownerClass);
        else
            SetEditConditionHides(false);
        SetClampRange(spec.HasClampMin, spec.ClampMin, spec.HasClampMax, spec.ClampMax);
        SetSliderStyle(spec.SliderType, spec.SliderThumb, spec.HasExplicitThumb);
        SetBoolStyle(spec.BoolStyle);
    }

    TEPropertySpec ToSpec() const
    {
        TEPropertySpec spec;
        if (m_DisplayName != m_Name)
            spec.DisplayName = m_DisplayName;
        spec.Category = m_Category;
        spec.Editability = GetEditability();
        spec.Persistence = GetPersistence();
        spec.RepType = GetRepType();
        spec.RepMethod = GetRepMethod();
        spec.InitialOnly = IsInitialOnly();
        spec.Reliability = GetReliability();
        spec.EditConditionHides = IsEditConditionHides();
        if (m_RareMeta)
        {
            spec.Tooltip = m_RareMeta->Tooltip;
            spec.OnRepFunc = m_RareMeta->OnRepFunc;
            spec.EditCondition = m_RareMeta->EditConditionExpr;
            spec.HasClampMin = m_RareMeta->HasClampMin;
            spec.HasClampMax = m_RareMeta->HasClampMax;
            spec.ClampMin = m_RareMeta->ClampMin;
            spec.ClampMax = m_RareMeta->ClampMax;
            spec.SliderType = m_RareMeta->SliderType;
            spec.SliderThumb = m_RareMeta->SliderThumb;
            spec.HasExplicitThumb = m_RareMeta->HasExplicitThumb;
            spec.BoolStyle = m_RareMeta->BoolStyle;
        }
        return spec;
    }

    void SetDisplayName(const TEString &displayName) { m_DisplayName = displayName; }
    void SetCategory(const TEString &category) { m_Category = category; }
    void SetTypeId(TETypeId id) { m_TypeId = id; }
    void SetKeyTypeId(TETypeId id) { m_KeyTypeId = id; }
    void SetFlags(uint32_t flags)
    {
        m_Flags = flags;
        SyncBitsFromFlags(flags);
    }
    void SetRepSlot(uint32_t slot) { m_RepSlot = slot; }

    bool HasFlag(uint32_t flag) const { return (m_Flags & flag) != 0; }
    bool IsReplicated() const { return GetRepType() != TEPropertyRepType::None || HasFlag(TEProp_Replicated); }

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

    void SetOnRepCallback(TEFunction<void(void *, const void *)> onRep) { m_OnRepFn = TEMove(onRep); }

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

    TEPropScalarTag GetScalarTag() const { return m_ScalarTag; }

    bool ReadAt(const void *instance, TScriptValue &outVal) const
    {
        if (m_ScalarTag == TEPropScalarTag::Custom)
            return false;
        const void *fieldPtr =
            IsStatic() ? m_StaticPtr : (instance ? static_cast<const uint8_t *>(instance) + m_Offset : nullptr);
        if (!fieldPtr)
            return false;
        switch (m_ScalarTag)
        {
        case TEPropScalarTag::Bool:
            outVal = TScriptValue::Bool(*static_cast<const bool *>(fieldPtr));
            return true;
        case TEPropScalarTag::Int32:
            outVal = TScriptValue::Number(static_cast<double>(*static_cast<const int32_t *>(fieldPtr)));
            return true;
        case TEPropScalarTag::UInt32:
            outVal = TScriptValue::Number(static_cast<double>(*static_cast<const uint32_t *>(fieldPtr)));
            return true;
        case TEPropScalarTag::Int64:
            outVal = TScriptValue::Number(static_cast<double>(*static_cast<const int64_t *>(fieldPtr)));
            return true;
        case TEPropScalarTag::UInt64:
            outVal = TScriptValue::Number(static_cast<double>(*static_cast<const uint64_t *>(fieldPtr)));
            return true;
        case TEPropScalarTag::Float:
            outVal = TScriptValue::Number(static_cast<double>(*static_cast<const float *>(fieldPtr)));
            return true;
        case TEPropScalarTag::Double:
            outVal = TScriptValue::Number(*static_cast<const double *>(fieldPtr));
            return true;
        case TEPropScalarTag::String:
            outVal = TScriptValue::String(*static_cast<const TEString *>(fieldPtr));
            return true;
        case TEPropScalarTag::Vec2:
            outVal = TScriptValue::Vec2(*static_cast<const TEVector2 *>(fieldPtr));
            return true;
        case TEPropScalarTag::Vec3:
            outVal = TScriptValue::Vec3(*static_cast<const TEVector *>(fieldPtr));
            return true;
        case TEPropScalarTag::Vec4:
            outVal = TScriptValue::Vec4(*static_cast<const TEVector4 *>(fieldPtr));
            return true;
        case TEPropScalarTag::Custom:
            break;
        }
        return false;
    }

    bool WriteAt(void *instance, const TScriptValue &val) const
    {
        if (m_ScalarTag == TEPropScalarTag::Custom || IsReadOnly())
            return false;
        if (m_ToStringAtFn && !m_FromStringAtFn && !m_FromStringFn && !m_FromValueFn)
            return false;
        void *fieldPtr = IsStatic() ? m_StaticPtr : (instance ? static_cast<uint8_t *>(instance) + m_Offset : nullptr);
        if (!fieldPtr)
            return false;
        switch (m_ScalarTag)
        {
        case TEPropScalarTag::Bool:
            *static_cast<bool *>(fieldPtr) =
                val.IsBool() ? val.AsBool() : (val.IsNumber() ? (val.AsNumber() != 0.0) : val.IsTruthy());
            return true;
        case TEPropScalarTag::Int32:
            *static_cast<int32_t *>(fieldPtr) = static_cast<int32_t>(val.AsNumber());
            return true;
        case TEPropScalarTag::UInt32:
            *static_cast<uint32_t *>(fieldPtr) = static_cast<uint32_t>(val.AsNumber());
            return true;
        case TEPropScalarTag::Int64:
            *static_cast<int64_t *>(fieldPtr) = static_cast<int64_t>(val.AsNumber());
            return true;
        case TEPropScalarTag::UInt64:
            *static_cast<uint64_t *>(fieldPtr) = static_cast<uint64_t>(val.AsNumber());
            return true;
        case TEPropScalarTag::Float:
            *static_cast<float *>(fieldPtr) = static_cast<float>(val.AsNumber());
            return true;
        case TEPropScalarTag::Double:
            *static_cast<double *>(fieldPtr) = val.AsNumber();
            return true;
        case TEPropScalarTag::String:
            *static_cast<TEString *>(fieldPtr) = val.IsString() ? val.AsStringRef() : val.ToString();
            return true;
        case TEPropScalarTag::Vec2:
            *static_cast<TEVector2 *>(fieldPtr) = val.AsVec2();
            return true;
        case TEPropScalarTag::Vec3:
            *static_cast<TEVector *>(fieldPtr) = val.AsVec3();
            return true;
        case TEPropScalarTag::Vec4:
            *static_cast<TEVector4 *>(fieldPtr) = val.AsVec4();
            return true;
        case TEPropScalarTag::Custom:
            break;
        }
        return false;
    }

    TEString ToString(const void *instance) const
    {
        if (m_ToStringAtFn)
        {
            const void *fieldPtr = IsStatic() ? m_StaticPtr
                                              : (instance ? static_cast<const uint8_t *>(instance) + m_Offset
                                                          : nullptr);
            return fieldPtr ? m_ToStringAtFn(fieldPtr) : TEString();
        }
        if (m_ToStringFn)
            return m_ToStringFn(instance);
        return "";
    }

    bool FromString(void *instance, const TEString &str) const
    {
        if (m_FromStringAtFn)
        {
            void *fieldPtr = IsStatic() ? m_StaticPtr
                                        : (instance ? static_cast<uint8_t *>(instance) + m_Offset : nullptr);
            return fieldPtr ? m_FromStringAtFn(fieldPtr, str) : false;
        }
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
    void RefreshScalarTag()
    {
        m_ScalarTag = TEPropScalarTag::Custom;
        if (m_Container != TEContainerKind::Single)
            return;
        const uint64_t h = m_TypeNameHash;
        if (m_Size == sizeof(bool) && (h == TEHashId("bool") || h == TEHashId("Bool")))
            m_ScalarTag = TEPropScalarTag::Bool;
        else if (m_Size == sizeof(int32_t) &&
                 (h == TEHashId("int") || h == TEHashId("Int") || h == TEHashId("int32") || h == TEHashId("int32_t")))
            m_ScalarTag = TEPropScalarTag::Int32;
        else if (m_Size == sizeof(uint32_t) && (h == TEHashId("uint") || h == TEHashId("UInt") ||
                                                h == TEHashId("uint32") || h == TEHashId("uint32_t")))
            m_ScalarTag = TEPropScalarTag::UInt32;
        else if (m_Size == sizeof(int64_t) && (h == TEHashId("int64") || h == TEHashId("Int64") ||
                                               h == TEHashId("int64_t")))
            m_ScalarTag = TEPropScalarTag::Int64;
        else if (m_Size == sizeof(uint64_t) && (h == TEHashId("uint64") || h == TEHashId("UInt64") ||
                                                h == TEHashId("uint64_t")))
            m_ScalarTag = TEPropScalarTag::UInt64;
        else if (m_Size == sizeof(float) &&
                 (h == TEHashId("float") || h == TEHashId("Float") || h == TEHashId("float32")))
            m_ScalarTag = TEPropScalarTag::Float;
        else if (m_Size == sizeof(double) &&
                 (h == TEHashId("double") || h == TEHashId("Double") || h == TEHashId("float64")))
            m_ScalarTag = TEPropScalarTag::Double;
        else if (m_Size == sizeof(TEString) &&
                 (h == TEHashId("string") || h == TEHashId("String") || h == TEHashId("TEString")))
            m_ScalarTag = TEPropScalarTag::String;
        else if (m_Size == sizeof(TEVector2) &&
                 (h == TEHashId("vec2") || h == TEHashId("Vector2") || h == TEHashId("TEVector2")))
            m_ScalarTag = TEPropScalarTag::Vec2;
        else if (m_Size == sizeof(TEVector) && (h == TEHashId("vec3") || h == TEHashId("Vector3") ||
                                                h == TEHashId("Vector") || h == TEHashId("TEVector")))
            m_ScalarTag = TEPropScalarTag::Vec3;
        else if (m_Size == sizeof(TEVector4) &&
                 (h == TEHashId("vec4") || h == TEHashId("Vector4") || h == TEHashId("TEVector4")))
            m_ScalarTag = TEPropScalarTag::Vec4;
    }

    TEPropertyRareMeta &EnsureRareMeta()
    {
        if (!m_RareMeta)
            m_RareMeta = CreateScope<TEPropertyRareMeta>();
        return *m_RareMeta;
    }

    void SyncBitsFromFlags(uint32_t flags)
    {
        if ((flags & TEProp_ReadOnly) != 0)
            m_CoreBits |= kCoreReadOnlyBit;
        else
            m_CoreBits &= static_cast<uint8_t>(~kCoreReadOnlyBit);

        TEPropertyPersistence persist = TEPropertyPersistence::Default;
        if ((flags & TEProp_Transient) != 0)
            persist = TEPropertyPersistence::Transient;
        else if ((flags & TEProp_Config) != 0)
            persist = TEPropertyPersistence::Config;
        m_CoreBits = static_cast<uint8_t>((m_CoreBits & ~kCorePersistMask) |
                                          ((static_cast<uint8_t>(persist) & 0x03u) << kCorePersistShift));

        TEPropertyRepType repType = TEPropertyRepType::None;
        if ((flags & TEProp_OnRep) != 0)
            repType = TEPropertyRepType::OnRep;
        else if ((flags & TEProp_Replicated) != 0)
            repType = TEPropertyRepType::Replicated;
        m_CoreBits = static_cast<uint8_t>((m_CoreBits & ~kCoreRepTypeMask) |
                                          ((static_cast<uint8_t>(repType) & 0x03u) << kCoreRepTypeShift));

        TEPropertyRepMethod method = TEPropertyRepMethod::Everyone;
        if ((flags & TEProp_ServerOnly) != 0)
            method = TEPropertyRepMethod::ServerOnly;
        else if ((flags & TEProp_OwnerOnly) != 0)
            method = TEPropertyRepMethod::RepOwnerOnly;
        else if ((flags & TEProp_SkipOwner) != 0)
            method = TEPropertyRepMethod::SimulatedOnly;
        m_NetUIBits = static_cast<uint8_t>((m_NetUIBits & ~kNetRepMethodMask) | (static_cast<uint8_t>(method) & kNetRepMethodMask));

        if ((flags & TEProp_InitialOnly) != 0)
            m_NetUIBits |= kNetInitialOnlyBit;
        else
            m_NetUIBits &= static_cast<uint8_t>(~kNetInitialOnlyBit);

        if ((flags & TEProp_Unreliable) != 0)
            m_NetUIBits |= kNetUnreliableBit;
        else
            m_NetUIBits &= static_cast<uint8_t>(~kNetUnreliableBit);
    }

    TEString m_Name;
    TEString m_DisplayName;
    TEString m_Category;
    TEString m_TypeName;
    size_t m_Offset = 0;
    size_t m_Size = 0;
    void *m_StaticPtr = nullptr;
    uint64_t m_NameHash = 0;
    uint64_t m_TypeNameHash = 0;
    TETypeId m_TypeId = TE_INVALID_TYPE_ID;
    TETypeId m_KeyTypeId = TE_INVALID_TYPE_ID;
    TEContainerKind m_Container = TEContainerKind::Single;
    uint8_t m_CoreBits = 0;
    uint8_t m_NetUIBits = 0;
    TEPropScalarTag m_ScalarTag = TEPropScalarTag::Custom;
    uint32_t m_Flags = TEProp_EditAnywhere | TEProp_ScriptReadWrite;
    uint32_t m_RepSlot = UINT32_MAX;
    TEString m_DefaultValue;
    TEScope<TEPropertyRareMeta> m_RareMeta;
    TEPropToStringAtFn m_ToStringAtFn = nullptr;
    TEPropFromStringAtFn m_FromStringAtFn = nullptr;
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
    void AddProperty(TEProperty &&prop) { Properties.Add(TEMove(prop)); }
    void ReserveProperties(size_t count) { Properties.Reserve(count); }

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

struct TE_API TETypePickerFilter
{
    uint32_t KindFlags = TETypeFilter_All;
    uint8 ContainerMask = TEContainerMask_All;
    TEArray<TEString> AllowedTypes; // Empty = all types matching KindFlags
    bool AllowDerivedTypes = true;
    TEFunction<bool(const TETypeDescriptor &desc)> PredicateFn;

    bool IsRestricted() const
    {
        return !AllowedTypes.IsEmpty() || PredicateFn != nullptr || KindFlags != TETypeFilter_All ||
               ContainerMask != TEContainerMask_All;
    }

    bool AllowsContainer(TEContainerKind kind) const
    {
        switch (kind)
        {
        case TEContainerKind::Single:
            return (ContainerMask & TEContainerMask_Single) != 0;
        case TEContainerKind::Array:
            return (ContainerMask & TEContainerMask_Array) != 0;
        case TEContainerKind::Set:
            return (ContainerMask & TEContainerMask_Set) != 0;
        case TEContainerKind::Map:
            return (ContainerMask & TEContainerMask_Map) != 0;
        }
        return false;
    }

    void AddAllowedType(const TEString &typeName);
    bool Matches(const TETypeDescriptor &desc, const TEReflectionRegistry &reg) const;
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
    TEMemberModifiers Modifiers;
    uint8_t ExecFlags = TEFuncExec_None;
    TEFunctionNetConfig Net;
    TEScope<TEFunctionRareMeta> RareMeta;
    TEFunctionThunk Thunk;

    TEFunctionDesc() = default;
    TEFunctionDesc(const TEFunctionDesc &other)
        : FuncId(other.FuncId), Name(other.Name), DisplayName(other.DisplayName), Category(other.Category),
          OwnerTypeId(other.OwnerTypeId), ReturnTypeId(other.ReturnTypeId), Params(other.Params), Flags(other.Flags),
          Modifiers(other.Modifiers), ExecFlags(other.ExecFlags), Net(other.Net), Thunk(other.Thunk)
    {
        if (other.RareMeta)
            RareMeta = CreateScope<TEFunctionRareMeta>(*other.RareMeta);
    }

    TEFunctionDesc &operator=(const TEFunctionDesc &other)
    {
        if (this == &other)
            return *this;
        FuncId = other.FuncId;
        Name = other.Name;
        DisplayName = other.DisplayName;
        Category = other.Category;
        OwnerTypeId = other.OwnerTypeId;
        ReturnTypeId = other.ReturnTypeId;
        Params = other.Params;
        Flags = other.Flags;
        Modifiers = other.Modifiers;
        ExecFlags = other.ExecFlags;
        Net = other.Net;
        Thunk = other.Thunk;
        if (other.RareMeta)
            RareMeta = CreateScope<TEFunctionRareMeta>(*other.RareMeta);
        else
            RareMeta.Reset();
        return *this;
    }

    TEFunctionDesc(TEFunctionDesc &&) noexcept = default;
    TEFunctionDesc &operator=(TEFunctionDesc &&) noexcept = default;

    bool HasFlag(uint32_t flag) const { return (Flags & flag) != 0; }

    TEAccessLevel GetAccess() const { return Modifiers.GetAccess(); }
    bool IsPublic() const { return Modifiers.IsPublic(); }
    bool IsStatic() const { return Modifiers.IsStatic(); }

    bool IsPure() const { return (ExecFlags & TEFuncExec_Pure) != 0 || HasFlag(TEFunc_Pure); }
    bool IsMultiOut() const { return (ExecFlags & TEFuncExec_MultiOut) != 0 || HasFlag(TEFunc_MultiOut); }
    bool IsAsync() const { return (ExecFlags & TEFuncExec_Async) != 0 || HasFlag(TEFunc_Async); }
    bool IsCallInEditor() const
    {
        return (ExecFlags & TEFuncExec_CallInEditor) != 0 || HasFlag(TEFunc_CallInEditor);
    }
    bool IsServerOnly() const { return Net.IsServerOnly() || HasFlag(TEFunc_ServerOnly); }
    bool IsLocalOnly() const { return Net.IsLocalOnly() || HasFlag(TEFunc_LocalOnly); }

    bool HasRareMeta() const { return RareMeta != nullptr; }
    const TEString &GetTooltip() const
    {
        static const TEString s_Empty;
        return RareMeta ? RareMeta->Tooltip : s_Empty;
    }
    void SetTooltip(const TEString &tooltip)
    {
        if (tooltip.IsEmpty())
        {
            if (RareMeta)
                RareMeta->Tooltip.Clear();
            return;
        }
        if (!RareMeta)
            RareMeta = CreateScope<TEFunctionRareMeta>();
        RareMeta->Tooltip = tooltip;
    }

    void SyncFlagsFromSpec()
    {
        Flags &= ~(TEFunc_Pure | TEFunc_MultiOut | TEFunc_Async | TEFunc_CallInEditor | TEFunc_NetServer |
                   TEFunc_NetClient | TEFunc_NetMulticast | TEFunc_NetReliable | TEFunc_NetUnreliable |
                   TEFunc_ServerOnly | TEFunc_LocalOnly);
        if ((ExecFlags & TEFuncExec_Pure) != 0)
            Flags |= TEFunc_Pure;
        if ((ExecFlags & TEFuncExec_MultiOut) != 0)
            Flags |= TEFunc_MultiOut;
        if ((ExecFlags & TEFuncExec_Async) != 0)
            Flags |= TEFunc_Async;
        if ((ExecFlags & TEFuncExec_CallInEditor) != 0)
            Flags |= TEFunc_CallInEditor;
        if (Net.IsServer())
            Flags |= TEFunc_NetServer;
        else if (Net.IsClient())
            Flags |= TEFunc_NetClient;
        else if (Net.IsMulticast())
            Flags |= TEFunc_NetMulticast;
        if (Net.HasCallWire())
        {
            if (Net.IsUnreliable())
                Flags |= TEFunc_NetUnreliable;
            else
                Flags |= TEFunc_NetReliable;
        }
        if (Net.IsServerOnly())
            Flags |= TEFunc_ServerOnly;
        else if (Net.IsLocalOnly())
            Flags |= TEFunc_LocalOnly;
    }

    void ApplySpec(const TEFunctionSpec &spec, TEMemberModifiers mods)
    {
        Modifiers = mods;
        if (!spec.DisplayName.IsEmpty())
            DisplayName = spec.DisplayName;
        Category = spec.Category;
        ExecFlags = spec.ExecFlags;
        Net = spec.Net;
        if (!spec.Tooltip.IsEmpty())
            SetTooltip(spec.Tooltip);
        SyncFlagsFromSpec();
    }

    TScriptValue Call(TESpan<const TScriptValue> args) const;
    TScriptValue CallOn(void *instance, TESpan<const TScriptValue> args) const;

    TScriptValue operator()(const TEArray<TScriptValue> &args) const
    {
        return Call(TESpan<const TScriptValue>(args.Data(), args.Num()));
    }

    TScriptValue operator()(TESpan<const TScriptValue> args) const { return Call(args); }

    bool IsValid() const { return Thunk != nullptr; }
    bool IsNetRPC() const
    {
        return Net.HasCallWire() || (Flags & (TEFunc_NetServer | TEFunc_NetClient | TEFunc_NetMulticast)) != 0;
    }
};

// =============================================================================
// Unified Reflected Delegate Bridge (Zero Per-Instance Overhead)
// Any reflected ECS component or asset delegate works automatically with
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
    void AddProperty(TEProperty &&prop)
    {
        if (prop.IsReplicated() && prop.GetRepSlot() == UINT32_MAX)
        {
            prop.SetRepSlot(m_NextRepSlot++);
        }
        const int32_t slotIndex = static_cast<int32_t>(m_Properties.Num());
        m_PropertyHashToIndex[prop.GetNameHash()] = slotIndex;
        m_Properties.Add(TEMove(prop));
    }
    void ReserveProperties(size_t count) { m_Properties.Reserve(count); }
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

    void AddMethod(const TEFunctionDesc &method)
    {
        const uint32_t idx = static_cast<uint32_t>(m_Methods.Num());
        m_Methods.Add(method);
        if (m_Methods[idx].IsCallInEditor() && m_Methods[idx].Params.IsEmpty() && !m_Methods[idx].IsStatic())
            m_EditorMethodIndices.Add(idx);
    }
    void AddMethod(TEFunctionDesc &&method)
    {
        const uint32_t idx = static_cast<uint32_t>(m_Methods.Num());
        m_Methods.Add(TEMove(method));
        if (m_Methods[idx].IsCallInEditor() && m_Methods[idx].Params.IsEmpty() && !m_Methods[idx].IsStatic())
            m_EditorMethodIndices.Add(idx);
    }
    void ReserveMethods(size_t count) { m_Methods.Reserve(count); }
    const TEArray<TEFunctionDesc> &GetMethods() const { return m_Methods; }
    const TEArray<uint32_t> &GetEditorMethodIndices() const { return m_EditorMethodIndices; }
    bool HasEditorMethods() const { return !m_EditorMethodIndices.IsEmpty(); }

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

    TEProperty *FindPropertyMutable(const TEString &name)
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
    TEArray<uint32_t> m_EditorMethodIndices;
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
    void RegisterNativeType(const TEString &typeName, const TEString &category = "Native Types");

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

    // Optional Network authority hook (registered by NetworkManager so Core has no Network dependency)
    void SetNetAuthorityHook(TENetAuthorityHook hook);
    bool CheckNetAuthority(TEFunctionAuthorityGuard guard, void *instance, const TEString &funcName) const;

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
    TENetAuthorityHook m_NetAuthorityHook;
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
                                       uint32_t flags = TEFunc_ScriptCallable)
{
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    desc.Modifiers = TEMemberModifiers::Public(true);
    if ((flags & TEFunc_Pure) != 0)
        desc.ExecFlags |= TEFuncExec_Pure;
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
    desc.ExecFlags |= TEFuncExec_Pure;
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
    static TEString ToStringAt(const void *fieldPtr) { return ToString(*static_cast<const T *>(fieldPtr)); }
    static bool FromStringAt(void *fieldPtr, const TEString &str)
    {
        return FromString(*static_cast<T *>(fieldPtr), str);
    }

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

class TE_API TENativeTypeRegistry
{
public:
    static TENativeTypeRegistry &Get();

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
        TEReflectionRegistry::Get().RegisterNativeType(typeName);
    }
};

// Note: TE_NATIVE_TYPE(TypeName) is defined in PreRequisites.h alongside TE_CLASS, TE_STRUCT, TE_ENUM, and TE_FUNCTION.

// Legacy manual TE_REGISTER_CLASS_*, TE_REGISTER_STRUCT_*, TE_REGISTER_ENUM_*, and TE_REGISTER_FUNCTION macros
// have been deleted. Use TE_CLASS(), TE_STRUCT(), TE_ENUM(), TE_PROPERTY(), TE_FUNCTION(), and TEHT codegen.
