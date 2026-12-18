#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <limits>
#include <cmath>

// Forward declarations
class TEString;
template <typename T, typename E> class TEResult;

// ============================================================================
// Exact-Width Primitive Numeric Aliases (Direct Hardware-Mapped Types)
// ============================================================================

// Exact-width signed integers
using int8   = std::int8_t;
using int16  = std::int16_t;
using int32  = std::int32_t;
using int64  = std::int64_t;

// Exact-width unsigned integers
using uint8  = std::uint8_t;
using uint16 = std::uint16_t;
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;

// Floating-point aliases
using float32 = float;
using float64 = double;

// Standard TimeEngine Aliases
using TEInt8      = int8;
using TEUInt8     = uint8;
using TEByte      = uint8;
using TEInt16     = int16;
using TEUInt16    = uint16;
using TEInt32     = int32;
using TEUInt32    = uint32;
using TEInt64     = int64;
using TEUInt64    = uint64;
using TELong      = long;
using TEULong     = unsigned long;
using TELongLong  = long long;
using TEULongLong = unsigned long long;
using TEISize     = std::ptrdiff_t;
using TEUSize     = std::size_t;
using TEPtrDiff   = std::ptrdiff_t;
using TEIntPtr    = std::intptr_t;
using TEUIntPtr   = std::uintptr_t;

using TEFloat32    = float32;
using TEFloat64    = float64;
using TEDouble     = float64;
using TELongDouble = long double;

// ============================================================================
// TECast - Universal Zero/Least-Overhead Cast System
// ============================================================================
namespace Detail {
    template <typename To, typename From>
    struct CastDispatcher {
        static constexpr bool is_same = std::is_same_v<std::decay_t<To>, std::decay_t<From>>;
        static constexpr bool is_both_arithmetic = std::is_arithmetic_v<std::decay_t<To>> && std::is_arithmetic_v<std::decay_t<From>>;
        static constexpr bool is_ptr_both = std::is_pointer_v<std::decay_t<From>> && std::is_pointer_v<std::decay_t<To>>;
        static constexpr bool is_enum_to_int = std::is_enum_v<std::decay_t<From>> && std::is_integral_v<std::decay_t<To>>;
        static constexpr bool is_int_to_enum = std::is_integral_v<std::decay_t<From>> && std::is_enum_v<std::decay_t<To>>;
    };
}

// Universal TECast<To>(from) Function Template
template <typename To, typename From>
[[nodiscard]] constexpr decltype(auto) TECast(From&& from) noexcept
{
    using DecayedFrom = std::decay_t<From>;
    using DecayedTo = std::decay_t<To>;

    // 1. Identity Cast
    if constexpr (Detail::CastDispatcher<To, From>::is_same) {
        return static_cast<From&&>(from);
    }
    // 2. Arithmetic Primitives (Zero-overhead inline static_cast)
    else if constexpr (Detail::CastDispatcher<To, From>::is_both_arithmetic) {
        return static_cast<To>(from);
    }
    // 3. Enum Conversions (Zero-overhead inline static_cast)
    else if constexpr (Detail::CastDispatcher<To, From>::is_enum_to_int || Detail::CastDispatcher<To, From>::is_int_to_enum) {
        return static_cast<To>(from);
    }
    // 4. Raw Pointer Polymorphic Downcast
    else if constexpr (Detail::CastDispatcher<To, From>::is_ptr_both) {
        using BaseType = std::remove_pointer_t<DecayedFrom>;
        if constexpr (std::is_polymorphic_v<BaseType>) {
            return dynamic_cast<To>(from);
        } else {
            return static_cast<To>(from);
        }
    }
    // 5. Generic Fallback
    else {
        return static_cast<To>(static_cast<From&&>(from));
    }
}

// SafeCast shorthand
template <typename To, typename From>
[[nodiscard]] constexpr decltype(auto) SafeCast(From&& from) noexcept
{
    return TECast<To>(static_cast<From&&>(from));
}
