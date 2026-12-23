#pragma once

#include <type_traits>
#include <cstddef>

// ============================================================================
// TEEnum<E> - Advanced Smart Enum & Bitflag Wrapper
// ============================================================================
template <typename E> class TEEnum
{
    static_assert(std::is_enum_v<E>, "TEEnum<E> requires an enumeration type.");

public:
    using UnderlyingType = std::underlying_type_t<E>;

private:
    UnderlyingType m_Value = 0;

public:
    constexpr TEEnum() noexcept = default;
    constexpr TEEnum(E value) noexcept : m_Value(static_cast<UnderlyingType>(value)) {}
    constexpr explicit TEEnum(UnderlyingType rawValue) noexcept : m_Value(rawValue) {}

    [[nodiscard]] constexpr E Value() const noexcept { return static_cast<E>(m_Value); }
    [[nodiscard]] constexpr UnderlyingType Underlying() const noexcept { return m_Value; }
    [[nodiscard]] constexpr explicit operator E() const noexcept { return Value(); }
    [[nodiscard]] constexpr explicit operator UnderlyingType() const noexcept { return m_Value; }

    // Bitflag Queries
    [[nodiscard]] constexpr bool HasFlag(E flag) const noexcept
    {
        UnderlyingType f = static_cast<UnderlyingType>(flag);
        return (m_Value & f) == f;
    }

    [[nodiscard]] constexpr bool HasFlag(TEEnum flag) const noexcept
    {
        return (m_Value & flag.m_Value) == flag.m_Value;
    }

    [[nodiscard]] constexpr bool HasAnyFlags(TEEnum flags) const noexcept { return (m_Value & flags.m_Value) != 0; }

    [[nodiscard]] constexpr bool HasAllFlags(TEEnum flags) const noexcept
    {
        return (m_Value & flags.m_Value) == flags.m_Value;
    }

    [[nodiscard]] constexpr bool IsEmpty() const noexcept { return m_Value == 0; }

    // Flag Mutations
    constexpr TEEnum &SetFlag(E flag) noexcept
    {
        m_Value |= static_cast<UnderlyingType>(flag);
        return *this;
    }

    constexpr TEEnum &ClearFlag(E flag) noexcept
    {
        m_Value &= ~static_cast<UnderlyingType>(flag);
        return *this;
    }

    constexpr TEEnum &ToggleFlag(E flag) noexcept
    {
        m_Value ^= static_cast<UnderlyingType>(flag);
        return *this;
    }

    // Fluent Modifiers
    [[nodiscard]] constexpr TEEnum WithFlag(E flag) const noexcept
    {
        return TEEnum(m_Value | static_cast<UnderlyingType>(flag));
    }

    [[nodiscard]] constexpr TEEnum WithoutFlag(E flag) const noexcept
    {
        return TEEnum(m_Value & ~static_cast<UnderlyingType>(flag));
    }

    // Bitwise Operators
    constexpr TEEnum operator|(TEEnum other) const noexcept { return TEEnum(m_Value | other.m_Value); }
    constexpr TEEnum operator&(TEEnum other) const noexcept { return TEEnum(m_Value & other.m_Value); }
    constexpr TEEnum operator^(TEEnum other) const noexcept { return TEEnum(m_Value ^ other.m_Value); }
    constexpr TEEnum operator~() const noexcept { return TEEnum(~m_Value); }

    constexpr TEEnum operator|(E other) const noexcept { return TEEnum(m_Value | static_cast<UnderlyingType>(other)); }
    constexpr TEEnum operator&(E other) const noexcept { return TEEnum(m_Value & static_cast<UnderlyingType>(other)); }
    constexpr TEEnum operator^(E other) const noexcept { return TEEnum(m_Value ^ static_cast<UnderlyingType>(other)); }

    constexpr TEEnum &operator|=(TEEnum other) noexcept
    {
        m_Value |= other.m_Value;
        return *this;
    }
    constexpr TEEnum &operator&=(TEEnum other) noexcept
    {
        m_Value &= other.m_Value;
        return *this;
    }
    constexpr TEEnum &operator^=(TEEnum other) noexcept
    {
        m_Value ^= other.m_Value;
        return *this;
    }

    constexpr auto operator<=>(const TEEnum &) const = default;
    constexpr bool operator==(const TEEnum &) const = default;
};
