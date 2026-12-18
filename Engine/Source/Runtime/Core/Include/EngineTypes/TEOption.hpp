#pragma once
#include <optional>
#include <utility>

struct TENone_t
{
    explicit constexpr TENone_t(int) {}
};
inline constexpr TENone_t TENone{0};

template <typename T>
class TEOption
{
private:
    std::optional<T> m_Opt;

public:
    using value_type = T;

    constexpr TEOption() noexcept : m_Opt(std::nullopt) {}
    constexpr TEOption(TENone_t) noexcept : m_Opt(std::nullopt) {}
    constexpr TEOption(const T &val) : m_Opt(val) {}
    constexpr TEOption(T &&val) noexcept(std::is_nothrow_move_constructible_v<T>) : m_Opt(std::move(val)) {}
    constexpr TEOption(const std::optional<T> &opt) : m_Opt(opt) {}
    constexpr TEOption(std::optional<T> &&opt) noexcept(std::is_nothrow_move_constructible_v<T>) : m_Opt(std::move(opt)) {}

    TEOption(const TEOption &) = default;
    TEOption(TEOption &&) noexcept = default;
    TEOption &operator=(const TEOption &) = default;
    TEOption &operator=(TEOption &&) noexcept = default;

    TEOption &operator=(TENone_t) noexcept
    {
        m_Opt = std::nullopt;
        return *this;
    }

    TEOption &operator=(const T &val)
    {
        m_Opt = val;
        return *this;
    }

    TEOption &operator=(T &&val) noexcept(std::is_nothrow_move_assignable_v<T>)
    {
        m_Opt = std::move(val);
        return *this;
    }

    [[nodiscard]] constexpr bool HasValue() const noexcept { return m_Opt.has_value(); }
    [[nodiscard]] constexpr bool has_value() const noexcept { return m_Opt.has_value(); }
    [[nodiscard]] constexpr explicit operator bool() const noexcept { return m_Opt.has_value(); }

    [[nodiscard]] constexpr T &Value() & { return m_Opt.value(); }
    [[nodiscard]] constexpr const T &Value() const & { return m_Opt.value(); }
    [[nodiscard]] constexpr T &&Value() && { return std::move(m_Opt).value(); }
    [[nodiscard]] constexpr const T &&Value() const && { return std::move(m_Opt).value(); }

    [[nodiscard]] constexpr T &value() & { return m_Opt.value(); }
    [[nodiscard]] constexpr const T &value() const & { return m_Opt.value(); }
    [[nodiscard]] constexpr T &&value() && { return std::move(m_Opt).value(); }
    [[nodiscard]] constexpr const T &&value() const && { return std::move(m_Opt).value(); }

    [[nodiscard]] constexpr T &operator*() & noexcept { return *m_Opt; }
    [[nodiscard]] constexpr const T &operator*() const & noexcept { return *m_Opt; }
    [[nodiscard]] constexpr T &&operator*() && noexcept { return *std::move(m_Opt); }
    [[nodiscard]] constexpr const T &&operator*() const && noexcept { return *std::move(m_Opt); }

    [[nodiscard]] constexpr T *operator->() noexcept { return &(*m_Opt); }
    [[nodiscard]] constexpr const T *operator->() const noexcept { return &(*m_Opt); }

    template <typename U>
    [[nodiscard]] constexpr T ValueOr(U &&defaultVal) const &
    {
        return m_Opt.value_or(std::forward<U>(defaultVal));
    }

    template <typename U>
    [[nodiscard]] constexpr T value_or(U &&defaultVal) const &
    {
        return m_Opt.value_or(std::forward<U>(defaultVal));
    }

    void Reset() noexcept { m_Opt.reset(); }
    void reset() noexcept { m_Opt.reset(); }

    template <typename... Args>
    T &Emplace(Args &&...args)
    {
        return m_Opt.emplace(std::forward<Args>(args)...);
    }

    template <typename... Args>
    T &emplace(Args &&...args)
    {
        return m_Opt.emplace(std::forward<Args>(args)...);
    }

    constexpr bool operator==(const TEOption &other) const { return m_Opt == other.m_Opt; }
    constexpr bool operator!=(const TEOption &other) const { return m_Opt != other.m_Opt; }
    constexpr bool operator==(TENone_t) const noexcept { return !m_Opt.has_value(); }
    constexpr bool operator!=(TENone_t) const noexcept { return m_Opt.has_value(); }
};
