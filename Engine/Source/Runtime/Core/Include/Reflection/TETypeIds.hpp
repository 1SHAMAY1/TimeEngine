#pragma once

#include <cstdint>
#include <cstddef>
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

using TETypeId = uint32_t;
using TEFuncId = uint32_t;
inline constexpr TETypeId TE_INVALID_TYPE_ID = 0;
inline constexpr TEFuncId TE_INVALID_FUNC_ID = 0;

enum class TEContainerKind : uint8_t
{
    Single,
    Array,
    Map,
    Set
};

enum class TEAccessLevel : uint8_t
{
    Public = 0
};

// Shared 1-byte packed modifier auto-detected from C++ / TScript syntax (True-ECS: reflected members are public)
struct TEMemberModifiers
{
    uint8_t Bits = 0; // bit 2 = Static (access bits reserved as Public = 0)

    static constexpr uint8_t kAccessMask = 0x03u;
    static constexpr uint8_t kStaticBit = 1u << 2;

    constexpr TEMemberModifiers() = default;
    constexpr explicit TEMemberModifiers(uint8_t rawBits) : Bits(static_cast<uint8_t>(rawBits & kStaticBit)) {}
    constexpr TEMemberModifiers(TEAccessLevel /*access*/, bool isStatic = false)
        : Bits(isStatic ? kStaticBit : 0u)
    {
    }

    static constexpr TEMemberModifiers Public(bool isStatic = false)
    {
        return TEMemberModifiers(TEAccessLevel::Public, isStatic);
    }

    constexpr TEAccessLevel GetAccess() const { return TEAccessLevel::Public; }
    constexpr void SetAccess(TEAccessLevel /*access*/) { Bits = static_cast<uint8_t>(Bits & ~kAccessMask); }

    constexpr bool IsPublic() const { return true; }

    constexpr bool IsStatic() const { return (Bits & kStaticBit) != 0; }
    constexpr void SetStatic(bool isStatic)
    {
        if (isStatic)
            Bits |= kStaticBit;
        else
            Bits &= static_cast<uint8_t>(~kStaticBit);
    }

    constexpr bool operator==(const TEMemberModifiers &other) const { return Bits == other.Bits; }
    constexpr bool operator!=(const TEMemberModifiers &other) const { return Bits != other.Bits; }
};
static_assert(sizeof(TEMemberModifiers) == 1, "TEMemberModifiers must remain 1 byte");

// Modular Property Specifier Enums (packed into 2 bytes on TEProperty)
enum class TEPropertyEditability : uint8_t
{
    EditAnywhere = 0,
    ReadOnly = 1
};

enum class TEPropertyPersistence : uint8_t
{
    Default = 0,
    Transient = 1,
    Config = 2
};

enum class TEPropertyRepType : uint8_t
{
    None = 0,
    Replicated = 1,
    OnRep = 2
};

enum class TEPropertyRepMethod : uint8_t
{
    Everyone = 0,
    RepOwnerOnly = 1,
    SimulatedOnly = 2,
    ServerOnly = 3
};

enum class TENetReliability : uint8_t
{
    Reliable = 0,
    Unreliable = 1
};

enum class TEPropertySliderType : uint8_t
{
    None = 0,
    Overlay = 1,
    LabelLeft = 2,
    LabelRight = 3,
    LabelAbove = 4,
    Bare = 5
};

enum class TEPropertySliderThumb : uint8_t
{
    Pill = 0,
    Circle = 1,
    Rect = 2,
    Image = 3
};

enum class TEPropertyBoolStyle : uint8_t
{
    Toggle = 0,
    Checkbox = 1
};

// Modular Function Execution & Network Config (packed into 2 bytes on TEFunctionDesc)
enum TEFunctionExecFlags : uint8_t
{
    TEFuncExec_None = 0,
    TEFuncExec_Pure = 1u << 0,
    TEFuncExec_MultiOut = 1u << 1,
    TEFuncExec_Async = 1u << 2,
    TEFuncExec_CallInEditor = 1u << 3
};

enum class TEFunctionCallWire : uint8_t
{
    Unset = 0,
    Server = 1,
    Client = 2,
    Multicast = 3
};

enum class TEFunctionAuthorityGuard : uint8_t
{
    Unset = 0,
    ServerOnly = 1,
    LocalOnly = 2
};

struct TEFunctionNetConfig
{
    uint8_t Bits = 0; // bits 0..1 = CallWire, bit 2 = Reliability (0=Reliable,1=Unreliable), bits 3..4 = AuthorityGuard

    static constexpr uint8_t kWireMask = 0x03u;
    static constexpr uint8_t kUnreliableBit = 1u << 2;
    static constexpr uint8_t kGuardShift = 3u;
    static constexpr uint8_t kGuardMask = 0x03u << kGuardShift;

    constexpr TEFunctionNetConfig() = default;
    constexpr explicit TEFunctionNetConfig(uint8_t rawBits) : Bits(rawBits) {}

    constexpr TEFunctionCallWire GetCallWire() const { return static_cast<TEFunctionCallWire>(Bits & kWireMask); }
    constexpr void SetCallWire(TEFunctionCallWire wire)
    {
        Bits = static_cast<uint8_t>((Bits & ~kWireMask) | (static_cast<uint8_t>(wire) & kWireMask));
    }
    constexpr bool HasCallWire() const { return GetCallWire() != TEFunctionCallWire::Unset; }
    constexpr bool IsServer() const { return GetCallWire() == TEFunctionCallWire::Server; }
    constexpr bool IsClient() const { return GetCallWire() == TEFunctionCallWire::Client; }
    constexpr bool IsMulticast() const { return GetCallWire() == TEFunctionCallWire::Multicast; }

    constexpr TENetReliability GetReliability() const
    {
        return (Bits & kUnreliableBit) != 0 ? TENetReliability::Unreliable : TENetReliability::Reliable;
    }
    constexpr void SetReliability(TENetReliability rel)
    {
        if (rel == TENetReliability::Unreliable)
            Bits |= kUnreliableBit;
        else
            Bits &= static_cast<uint8_t>(~kUnreliableBit);
    }
    constexpr bool IsReliable() const { return (Bits & kUnreliableBit) == 0; }
    constexpr bool IsUnreliable() const { return (Bits & kUnreliableBit) != 0; }

    constexpr TEFunctionAuthorityGuard GetAuthorityGuard() const
    {
        return static_cast<TEFunctionAuthorityGuard>((Bits & kGuardMask) >> kGuardShift);
    }
    constexpr void SetAuthorityGuard(TEFunctionAuthorityGuard guard)
    {
        Bits = static_cast<uint8_t>((Bits & ~kGuardMask) | ((static_cast<uint8_t>(guard) & 0x03u) << kGuardShift));
    }
    constexpr bool HasAuthorityGuard() const { return GetAuthorityGuard() != TEFunctionAuthorityGuard::Unset; }
    constexpr bool IsServerOnly() const { return GetAuthorityGuard() == TEFunctionAuthorityGuard::ServerOnly; }
    constexpr bool IsLocalOnly() const { return GetAuthorityGuard() == TEFunctionAuthorityGuard::LocalOnly; }

    constexpr bool operator==(const TEFunctionNetConfig &other) const { return Bits == other.Bits; }
    constexpr bool operator!=(const TEFunctionNetConfig &other) const { return Bits != other.Bits; }
};
static_assert(sizeof(TEFunctionNetConfig) == 1, "TEFunctionNetConfig must remain 1 byte");

enum TEPropFlags : uint32_t
{
    TEProp_None = 0,
    TEProp_EditAnywhere = 1u << 0,
    TEProp_ReadOnly = 1u << 1,
    TEProp_ScriptReadWrite = 1u << 2,
    TEProp_ScriptReadOnly = 1u << 3,
    TEProp_Transient = 1u << 4,
    TEProp_EditorOnly = 1u << 5,
    TEProp_Replicated = 1u << 6,
    TEProp_OnRep = 1u << 7,
    TEProp_InitialOnly = 1u << 8,
    TEProp_SkipOwner = 1u << 9,
    TEProp_OwnerOnly = 1u << 10,
    TEProp_Config = 1u << 11,
    TEProp_ServerOnly = 1u << 12,
    TEProp_Unreliable = 1u << 13
};

enum TEFuncFlags : uint32_t
{
    TEFunc_None = 0,
    TEFunc_ScriptCallable = 1u << 0,
    TEFunc_Pure = 1u << 1,
    TEFunc_MultiOut = 1u << 2,
    TEFunc_NetServer = 1u << 3,
    TEFunc_NetClient = 1u << 4,
    TEFunc_NetMulticast = 1u << 5,
    TEFunc_NetReliable = 1u << 6,
    TEFunc_Async = 1u << 7,
    TEFunc_ServerOnly = 1u << 8,
    TEFunc_LocalOnly = 1u << 9,
    TEFunc_NetUnreliable = 1u << 10,
    TEFunc_CallInEditor = 1u << 11
};

// Compact unbounded bitset:
// - Slots 0..63 live in an inline uint64_t (0 heap allocations, single-instruction bit-scan).
// - Slots 64..N seamlessly promote to packed TEArray<uint64_t> words with zero hard cap.
struct TEInlineBitset
{
    uint64_t InlineWord = 0;
    TEArray<uint64_t> ExtraWords;

    void SetBit(uint32_t bit)
    {
        if (bit < 64)
        {
            InlineWord |= (uint64_t(1) << bit);
            return;
        }
        uint32_t extraIdx = (bit - 64) >> 6;
        uint32_t bitInWord = (bit - 64) & 63u;
        if (extraIdx >= ExtraWords.Num())
            ExtraWords.Resize(extraIdx + 1, 0ULL);
        ExtraWords[extraIdx] |= (uint64_t(1) << bitInWord);
    }

    void ClearBit(uint32_t bit)
    {
        if (bit < 64)
        {
            InlineWord &= ~(uint64_t(1) << bit);
            return;
        }
        uint32_t extraIdx = (bit - 64) >> 6;
        if (extraIdx < ExtraWords.Num())
            ExtraWords[extraIdx] &= ~(uint64_t(1) << ((bit - 64) & 63u));
    }

    bool TestBit(uint32_t bit) const
    {
        if (bit < 64)
            return (InlineWord & (uint64_t(1) << bit)) != 0;
        uint32_t extraIdx = (bit - 64) >> 6;
        if (extraIdx < ExtraWords.Num())
            return (ExtraWords[extraIdx] & (uint64_t(1) << ((bit - 64) & 63u))) != 0;
        return false;
    }

    bool IsAnySet() const
    {
        if (InlineWord != 0)
            return true;
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
        {
            if (ExtraWords[i] != 0)
                return true;
        }
        return false;
    }

    void ClearAll()
    {
        InlineWord = 0;
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
            ExtraWords[i] = 0;
    }

    uint32_t GetWordCount() const { return static_cast<uint32_t>(1 + ExtraWords.Num()); }

    uint64_t GetWord(uint32_t wordIdx) const
    {
        if (wordIdx == 0)
            return InlineWord;
        size_t extraIdx = wordIdx - 1;
        return extraIdx < ExtraWords.Num() ? ExtraWords[extraIdx] : 0ULL;
    }

    void SetWord(uint32_t wordIdx, uint64_t value)
    {
        if (wordIdx == 0)
        {
            InlineWord = value;
            return;
        }
        uint32_t extraIdx = wordIdx - 1;
        if (extraIdx >= ExtraWords.Num())
            ExtraWords.Resize(extraIdx + 1, 0ULL);
        ExtraWords[extraIdx] = value;
    }

    static uint32_t CountTrailingZeros64(uint64_t value)
    {
#if defined(_MSC_VER)
        unsigned long idx = 0;
        _BitScanForward64(&idx, value);
        return static_cast<uint32_t>(idx);
#else
        return static_cast<uint32_t>(__builtin_ctzll(value));
#endif
    }

    template <typename Fn> void ForEachSetBit(Fn &&fn) const
    {
        uint64_t w = InlineWord;
        while (w != 0)
        {
            uint32_t bit = CountTrailingZeros64(w);
            fn(bit);
            w &= (w - 1);
        }
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
        {
            w = ExtraWords[i];
            uint32_t base = static_cast<uint32_t>(64 + i * 64);
            while (w != 0)
            {
                uint32_t bit = CountTrailingZeros64(w);
                fn(base + bit);
                w &= (w - 1);
            }
        }
    }

    template <typename Fn> void ConsumeSetBits(Fn &&fn)
    {
        uint64_t w = InlineWord;
        InlineWord = 0;
        while (w != 0)
        {
            uint32_t bit = CountTrailingZeros64(w);
            fn(bit);
            w &= (w - 1);
        }
        for (size_t i = 0; i < ExtraWords.Num(); ++i)
        {
            w = ExtraWords[i];
            ExtraWords[i] = 0;
            uint32_t base = static_cast<uint32_t>(64 + i * 64);
            while (w != 0)
            {
                uint32_t bit = CountTrailingZeros64(w);
                fn(base + bit);
                w &= (w - 1);
            }
        }
    }
};

// =============================================================================
// Zero-Allocation Category Path Utilities & Specifier Validation
// =============================================================================
template <typename Fn> inline void ForEachCategorySegment(TEStringView category, Fn &&fn)
{
    size_t start = 0;
    const size_t len = category.size();
    while (start <= len)
    {
        size_t pipe = category.find('|', start);
        size_t end = (pipe == TEStringView::npos) ? len : pipe;
        size_t segStart = start;
        size_t segEnd = end;
        while (segStart < segEnd &&
               (category[segStart] == ' ' || category[segStart] == '\t' || category[segStart] == '\r' ||
                category[segStart] == '\n'))
            ++segStart;
        while (segEnd > segStart &&
               (category[segEnd - 1] == ' ' || category[segEnd - 1] == '\t' || category[segEnd - 1] == '\r' ||
                category[segEnd - 1] == '\n'))
            --segEnd;
        if (segEnd > segStart)
            fn(category.substr(segStart, segEnd - segStart));
        if (pipe == TEStringView::npos)
            break;
        start = pipe + 1;
    }
}

TE_API bool TEValidateCategoryPath(TEStringView category, TEString *outError = nullptr);

// Organized Specifier Structs (shared by C++ TEHT, TScript, and Declaration Containers)
struct TE_API TEPropertySpec
{
    TEString DisplayName;
    TEString Tooltip;
    TEString Category;
    TEPropertyEditability Editability = TEPropertyEditability::EditAnywhere;
    TEPropertyPersistence Persistence = TEPropertyPersistence::Default;
    TEPropertyRepType RepType = TEPropertyRepType::None;
    TEPropertyRepMethod RepMethod = TEPropertyRepMethod::Everyone;
    TENetReliability Reliability = TENetReliability::Reliable;
    bool InitialOnly = false;
    TEString OnRepFunc;
    TEString EditCondition;
    bool EditConditionHides = false;
    bool HasClampMin = false;
    bool HasClampMax = false;
    double ClampMin = 0.0;
    double ClampMax = 0.0;
    TEPropertySliderType SliderType = TEPropertySliderType::None;
    TEPropertySliderThumb SliderThumb = TEPropertySliderThumb::Pill;
    bool HasExplicitThumb = false;
    TEPropertyBoolStyle BoolStyle = TEPropertyBoolStyle::Toggle;

    bool IsDefault() const
    {
        return DisplayName.IsEmpty() && Tooltip.IsEmpty() && Category.IsEmpty() &&
               Editability == TEPropertyEditability::EditAnywhere && Persistence == TEPropertyPersistence::Default &&
               RepType == TEPropertyRepType::None && RepMethod == TEPropertyRepMethod::Everyone &&
               Reliability == TENetReliability::Reliable && !InitialOnly && OnRepFunc.IsEmpty() &&
               EditCondition.IsEmpty() && !EditConditionHides && !HasClampMin && !HasClampMax &&
               SliderType == TEPropertySliderType::None && SliderThumb == TEPropertySliderThumb::Pill &&
               !HasExplicitThumb && BoolStyle == TEPropertyBoolStyle::Toggle;
    }
};

struct TE_API TEFunctionSpec
{
    TEString DisplayName;
    TEString Tooltip;
    TEString Category;
    uint8_t ExecFlags = TEFuncExec_None;
    TEFunctionNetConfig Net;

    bool IsDefault() const
    {
        return DisplayName.IsEmpty() && Tooltip.IsEmpty() && Category.IsEmpty() && ExecFlags == TEFuncExec_None &&
               Net.Bits == 0;
    }
};

TE_API bool TEValidatePropertySpec(const TEPropertySpec &spec, TEMemberModifiers modifiers,
                                   TEString *outError = nullptr, TEStringView typeName = "");
TE_API bool TEValidateFunctionSpec(const TEFunctionSpec &spec, TEMemberModifiers modifiers,
                                   TEString *outError = nullptr);
