#pragma once
#include "EngineTypes/TEPlumbing.hpp"
#include <memory>
#include <utility>

// ====================================================================================
// Core Smart Pointer Templates & Factory Functions (Global Namespace)
// ====================================================================================

// Unique Ownership (Exclusive, Move-Only) - Thin Template Wrapper
template <typename T, typename Deleter = std::default_delete<T>>
class TEScope : public std::unique_ptr<T, Deleter>
{
public:
    using Base = std::unique_ptr<T, Deleter>;
    using Base::unique_ptr;

    constexpr TEScope() noexcept : Base() {}
    constexpr TEScope(std::nullptr_t) noexcept : Base(nullptr) {}
    constexpr TEScope(Base &&other) noexcept : Base(std::move(other)) {}

    template <typename U, typename E>
    constexpr TEScope(std::unique_ptr<U, E> &&other) noexcept : Base(std::move(other)) {}

    constexpr TEScope &operator=(Base &&other) noexcept
    {
        Base::operator=(std::move(other));
        return *this;
    }

    template <typename U, typename E>
    constexpr TEScope &operator=(std::unique_ptr<U, E> &&other) noexcept
    {
        Base::operator=(std::move(other));
        return *this;
    }

    constexpr TEScope &operator=(std::nullptr_t) noexcept
    {
        Base::operator=(nullptr);
        return *this;
    }

    constexpr void Reset(T *ptr = nullptr) noexcept
    {
        this->reset(ptr);
    }

    constexpr bool IsValid() const noexcept
    {
        return this->get() != nullptr;
    }

    [[nodiscard]] constexpr T *Get() const noexcept
    {
        return this->get();
    }

    [[nodiscard]] constexpr T *Release() noexcept
    {
        return this->release();
    }
};

template <typename T, typename... Args>
constexpr TEScope<T> CreateScope(Args &&...args)
{
    return TEScope<T>(std::make_unique<T>(TEForward<Args>(args)...));
}

// Shared Ownership (Reference Counted) - Thin Template Wrapper
template <typename T>
class TERef : public std::shared_ptr<T>
{
public:
    using Base = std::shared_ptr<T>;
    using Base::shared_ptr;

    constexpr TERef() noexcept : Base() {}
    constexpr TERef(std::nullptr_t) noexcept : Base(nullptr) {}
    constexpr TERef(const Base &other) noexcept : Base(other) {}
    constexpr TERef(Base &&other) noexcept : Base(std::move(other)) {}

    template <typename U>
    constexpr TERef(const std::shared_ptr<U> &other) noexcept : Base(other) {}

    template <typename U>
    constexpr TERef(std::shared_ptr<U> &&other) noexcept : Base(std::move(other)) {}

    constexpr TERef &operator=(const Base &other) noexcept
    {
        Base::operator=(other);
        return *this;
    }

    constexpr TERef &operator=(Base &&other) noexcept
    {
        Base::operator=(std::move(other));
        return *this;
    }

    template <typename U>
    constexpr TERef &operator=(const std::shared_ptr<U> &other) noexcept
    {
        Base::operator=(other);
        return *this;
    }

    template <typename U>
    constexpr TERef &operator=(std::shared_ptr<U> &&other) noexcept
    {
        Base::operator=(std::move(other));
        return *this;
    }

    constexpr TERef &operator=(std::nullptr_t) noexcept
    {
        Base::operator=(nullptr);
        return *this;
    }

    constexpr void Reset(T *ptr = nullptr) noexcept
    {
        this->reset(ptr);
    }

    constexpr bool IsValid() const noexcept
    {
        return this->get() != nullptr;
    }

    [[nodiscard]] constexpr T *Get() const noexcept
    {
        return this->get();
    }

    [[nodiscard]] long UseCount() const noexcept
    {
        return this->use_count();
    }
};

template <typename T, typename... Args>
constexpr TERef<T> CreateRef(Args &&...args)
{
    return TERef<T>(std::make_shared<T>(TEForward<Args>(args)...));
}

// Weak Non-Owning Observer (Breaks Reference Cycles) - Thin Template Wrapper
template <typename T>
class TEWeakRef : public std::weak_ptr<T>
{
public:
    using Base = std::weak_ptr<T>;
    using Base::weak_ptr;

    constexpr TEWeakRef() noexcept : Base() {}
    constexpr TEWeakRef(const Base &other) noexcept : Base(other) {}
    constexpr TEWeakRef(Base &&other) noexcept : Base(std::move(other)) {}

    template <typename U>
    constexpr TEWeakRef(const std::weak_ptr<U> &other) noexcept : Base(other) {}

    template <typename U>
    constexpr TEWeakRef(const std::shared_ptr<U> &other) noexcept : Base(other) {}

    constexpr TEWeakRef &operator=(const Base &other) noexcept
    {
        Base::operator=(other);
        return *this;
    }

    constexpr TEWeakRef &operator=(Base &&other) noexcept
    {
        Base::operator=(std::move(other));
        return *this;
    }

    template <typename U>
    constexpr TEWeakRef &operator=(const std::weak_ptr<U> &other) noexcept
    {
        Base::operator=(other);
        return *this;
    }

    template <typename U>
    constexpr TEWeakRef &operator=(const std::shared_ptr<U> &other) noexcept
    {
        Base::operator=(other);
        return *this;
    }

    constexpr void Reset() noexcept
    {
        this->reset();
    }

    [[nodiscard]] bool Expired() const noexcept
    {
        return this->expired();
    }

    [[nodiscard]] bool IsValid() const noexcept
    {
        return !this->expired();
    }

    [[nodiscard]] TERef<T> Lock() const noexcept
    {
        return TERef<T>(this->lock());
    }
};

// Enable Shared From This
template <typename T> using TEEnableSharedFromThis = std::enable_shared_from_this<T>;

// Dynamic Cast Helper for Smart Pointers
template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> DynamicCastRef(const TERef<From> &ref) noexcept
{
    return TERef<To>(std::dynamic_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> DynamicCastRef(TERef<From> &&ref) noexcept
{
    return TERef<To>(std::dynamic_pointer_cast<To>(TEMove(ref)));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> DynamicCastRef(const std::shared_ptr<From> &ref) noexcept
{
    return TERef<To>(std::dynamic_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> DynamicCastRef(std::shared_ptr<From> &&ref) noexcept
{
    return TERef<To>(std::dynamic_pointer_cast<To>(std::move(ref)));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> DynamicPointerCast(const TERef<From> &ref) noexcept
{
    return TERef<To>(std::dynamic_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> DynamicPointerCast(const std::shared_ptr<From> &ref) noexcept
{
    return TERef<To>(std::dynamic_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> StaticCastRef(const TERef<From> &ref) noexcept
{
    return TERef<To>(std::static_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> StaticCastRef(TERef<From> &&ref) noexcept
{
    return TERef<To>(std::static_pointer_cast<To>(TEMove(ref)));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> StaticCastRef(const std::shared_ptr<From> &ref) noexcept
{
    return TERef<To>(std::static_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> StaticCastRef(std::shared_ptr<From> &&ref) noexcept
{
    return TERef<To>(std::static_pointer_cast<To>(std::move(ref)));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> StaticPointerCast(const TERef<From> &ref) noexcept
{
    return TERef<To>(std::static_pointer_cast<To>(ref));
}

template <typename To, typename From>
[[nodiscard]] constexpr TERef<To> StaticPointerCast(const std::shared_ptr<From> &ref) noexcept
{
    return TERef<To>(std::static_pointer_cast<To>(ref));
}

