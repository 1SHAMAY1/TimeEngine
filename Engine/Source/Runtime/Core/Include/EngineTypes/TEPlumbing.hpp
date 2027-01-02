#pragma once

#include <cstddef>
#include <type_traits>
#include <initializer_list>

// ============================================================================
// TimeEngine Language Plumbing (Native Move, Forward, Pair, FixedArray)
// ============================================================================

// Type trait: Remove reference
template <typename T> struct TERemoveRef
{
    using Type = T;
};

template <typename T> struct TERemoveRef<T &>
{
    using Type = T;
};

template <typename T> struct TERemoveRef<T &&>
{
    using Type = T;
};

template <typename T> using TERemoveRef_t = typename TERemoveRef<T>::Type;

// Type trait: Remove const
template <typename T> struct TERemoveConst
{
    using Type = T;
};

template <typename T> struct TERemoveConst<const T>
{
    using Type = T;
};

template <typename T> using TERemoveConst_t = typename TERemoveConst<T>::Type;

// Type trait: Remove CV
template <typename T> struct TERemoveCV
{
    using Type = std::remove_cv_t<T>;
};

template <typename T> using TERemoveCV_t = typename TERemoveCV<T>::Type;

// Type trait: Remove pointer
template <typename T> struct TERemovePointer
{
    using Type = std::remove_pointer_t<T>;
};

template <typename T> using TERemovePointer_t = typename TERemovePointer<T>::Type;

// Type trait: Decay
template <typename T> struct TEDecay
{
    using Type = std::decay_t<T>;
};

template <typename T> using TEDecay_t = typename TEDecay<T>::Type;

// Generic TEHash struct template
template <typename T> struct TEHash
{
    size_t operator()(const T &key) const noexcept { return std::hash<T>{}(key); }
};

// Type trait: Is Same
template <typename T, typename U> struct TEIsSame
{
    static constexpr bool Value = false;
};

template <typename T> struct TEIsSame<T, T>
{
    static constexpr bool Value = true;
};

template <typename T, typename U> inline constexpr bool TEIsSame_v = TEIsSame<T, U>::Value;

// Type trait: Is Base Of
template <typename Base, typename Derived> struct TEIsBaseOf
{
    static constexpr bool Value = std::is_base_of_v<Base, Derived>;
};

template <typename Base, typename Derived> inline constexpr bool TEIsBaseOf_v = TEIsBaseOf<Base, Derived>::Value;

// Type trait: Is Trivially Copyable
template <typename T> inline constexpr bool TEIsTriviallyCopyable_v = std::is_trivially_copyable_v<T>;

// Type trait: Is Integral
template <typename T> inline constexpr bool TEIsIntegral_v = std::is_integral_v<T>;

// Type trait: Is Signed
template <typename T> inline constexpr bool TEIsSigned_v = std::is_signed_v<T>;

// Type trait: Is Unsigned
template <typename T> inline constexpr bool TEIsUnsigned_v = std::is_unsigned_v<T>;

// Type trait: Is Floating Point
template <typename T> inline constexpr bool TEIsFloatingPoint_v = std::is_floating_point_v<T>;

// Type trait: Is Enum
template <typename T> inline constexpr bool TEIsEnum_v = std::is_enum_v<T>;

// Type trait: Is Pointer
template <typename T> inline constexpr bool TEIsPointer_v = std::is_pointer_v<T>;

// Native TEMove: Cast an expression to an rvalue reference (Zero-cost compile-time cast)
template <typename T> [[nodiscard]] constexpr TERemoveRef_t<T> &&TEMove(T &&arg) noexcept
{
    return static_cast<TERemoveRef_t<T> &&>(arg);
}

// Native TEForward: Universal reference forwarding (Zero-cost compile-time cast)
template <typename T> [[nodiscard]] constexpr T &&TEForward(TERemoveRef_t<T> &arg) noexcept
{
    return static_cast<T &&>(arg);
}

template <typename T> [[nodiscard]] constexpr T &&TEForward(TERemoveRef_t<T> &&arg) noexcept
{
    static_assert(!std::is_lvalue_reference_v<T>, "TEForward cannot forward an rvalue as an lvalue reference.");
    return static_cast<T &&>(arg);
}

// Native TESwap: In-place generic value swap using move semantics
template <typename T>
constexpr void TESwap(T &a,
                      T &b) noexcept(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>)
{
    T temp = TEMove(a);
    a = TEMove(b);
    b = TEMove(temp);
}

template <typename T>
constexpr void Swap(T &a,
                    T &b) noexcept(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>)
{
    TESwap(a, b);
}

// Native Memory Operations (Unified under TEMemory)
struct TEMemory
{
    static inline void *Copy(void *dest, const void *src, std::size_t count) noexcept
    {
        unsigned char *d = static_cast<unsigned char *>(dest);
        const unsigned char *s = static_cast<const unsigned char *>(src);
        while (count--)
        {
            *d++ = *s++;
        }
        return dest;
    }

    static inline void *Set(void *dest, int ch, std::size_t count) noexcept
    {
        unsigned char *d = static_cast<unsigned char *>(dest);
        unsigned char val = static_cast<unsigned char>(ch);
        while (count--)
        {
            *d++ = val;
        }
        return dest;
    }

    static inline void *Zero(void *dest, std::size_t count) noexcept { return Set(dest, 0, count); }

    static inline void *Move(void *dest, const void *src, std::size_t count) noexcept
    {
        unsigned char *d = static_cast<unsigned char *>(dest);
        const unsigned char *s = static_cast<const unsigned char *>(src);
        if (d < s)
        {
            while (count--)
                *d++ = *s++;
        }
        else if (d > s)
        {
            d += count;
            s += count;
            while (count--)
                *--d = *--s;
        }
        return dest;
    }

    static inline int Compare(const void *lhs, const void *rhs, std::size_t count) noexcept
    {
        const unsigned char *l = static_cast<const unsigned char *>(lhs);
        const unsigned char *r = static_cast<const unsigned char *>(rhs);
        while (count--)
        {
            if (*l != *r)
                return *l - *r;
            l++;
            r++;
        }
        return 0;
    }
};

// Native Cast Utilities
template <typename To, typename From> [[nodiscard]] constexpr To StaticCast(From &&from) noexcept
{
    return static_cast<To>(TEForward<From>(from));
}

template <typename To, typename From> [[nodiscard]] inline To TEDynamicCast(From *from) noexcept
{
    return dynamic_cast<To>(from);
}

template <typename To, typename From> [[nodiscard]] inline To DynamicCast(From *from) noexcept
{
    return dynamic_cast<To>(from);
}

template <typename To, typename From> [[nodiscard]] constexpr To ReinterpretCast(From &&from) noexcept
{
    return reinterpret_cast<To>(TEForward<From>(from));
}

template <typename To, typename From> [[nodiscard]] constexpr To ConstCast(From &&from) noexcept
{
    return const_cast<To>(TEForward<From>(from));
}

// Native TEPair: Lightweight key-value element pair
template <typename T1, typename T2> struct TEPair
{
    using KeyType = T1;
    using ValueType = T2;

    T1 Key{};
    T2 Value{};

    constexpr TEPair() = default;
    constexpr TEPair(const T1 &key, const T2 &value) : Key(key), Value(value) {}
    constexpr TEPair(T1 &&key, T2 &&value) : Key(TEMove(key)), Value(TEMove(value)) {}

    template <typename U1, typename U2>
    constexpr TEPair(U1 &&key, U2 &&value) : Key(TEForward<U1>(key)), Value(TEForward<U2>(value))
    {
    }

    constexpr bool operator==(const TEPair &other) const { return Key == other.Key && Value == other.Value; }

    constexpr bool operator!=(const TEPair &other) const { return !(*this == other); }
};

// Helper factory for TEPair
template <typename T1, typename T2>
[[nodiscard]] constexpr TEPair<TERemoveRef_t<T1>, TERemoveRef_t<T2>> TEMakePair(T1 &&key, T2 &&value)
{
    return TEPair<TERemoveRef_t<T1>, TERemoveRef_t<T2>>(TEForward<T1>(key), TEForward<T2>(value));
}

// Native TEFixedArray: Zero-overhead, stack-allocated fixed-capacity array
template <typename T, std::size_t N> struct TEFixedArray
{
    T Elements[N > 0 ? N : 1];

    using value_type = T;
    using size_type = std::size_t;
    using pointer = T *;
    using const_pointer = const T *;
    using reference = T &;
    using const_reference = const T &;
    using iterator = T *;
    using const_iterator = const T *;

    [[nodiscard]] constexpr size_type Size() const noexcept { return N; }
    [[nodiscard]] constexpr size_type Num() const noexcept { return N; }
    [[nodiscard]] constexpr bool IsEmpty() const noexcept { return N == 0; }

    [[nodiscard]] constexpr reference operator[](size_type index) noexcept { return Elements[index]; }
    [[nodiscard]] constexpr const_reference operator[](size_type index) const noexcept { return Elements[index]; }

    [[nodiscard]] constexpr pointer Data() noexcept { return Elements; }
    [[nodiscard]] constexpr const_pointer Data() const noexcept { return Elements; }

    [[nodiscard]] constexpr iterator begin() noexcept { return Elements; }
    [[nodiscard]] constexpr const_iterator begin() const noexcept { return Elements; }
    [[nodiscard]] constexpr iterator end() noexcept { return Elements + N; }
    [[nodiscard]] constexpr const_iterator end() const noexcept { return Elements + N; }

    constexpr void Fill(const T &val) noexcept
    {
        for (size_t i = 0; i < (N > 0 ? N : 1); ++i)
        {
            Elements[i] = val;
        }
    }
};
