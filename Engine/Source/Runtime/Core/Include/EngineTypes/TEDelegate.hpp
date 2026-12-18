#pragma once

#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include <type_traits>

// ============================================================================
// TimeEngine Native Delegate System (Single-Cast & Multi-Cast Delegates)
// Standalone decentralized delegate and event binding architecture
// ============================================================================

template <typename Signature>
struct TDelegate;

template <typename Signature>
using TEDelegate = TDelegate<Signature>;

template <typename Signature>
struct TMulticastDelegate;

template <typename Signature>
using TEMulticastDelegate = TMulticastDelegate<Signature>;

template <typename Ret, typename... Args>
struct TDelegate<Ret(Args...)>
{
    TEFunction<Ret(Args...)> Func;

    constexpr TDelegate() = default;
    constexpr TDelegate(const TEFunction<Ret(Args...)> &f) : Func(f) {}
    constexpr TDelegate(TEFunction<Ret(Args...)> &&f) : Func(TEMove(f)) {}

    void Bind(const TEFunction<Ret(Args...)> &f) { Func = f; }
    void Bind(TEFunction<Ret(Args...)> &&f) { Func = TEMove(f); }
    void Unbind() { Func = nullptr; }

    Ret Execute(Args... args) const
    {
        return Func(TEForward<Args>(args)...);
    }

    Ret ExecuteIfBound(Args... args) const
    {
        if (Func)
            return Func(TEForward<Args>(args)...);
        if constexpr (!std::is_void_v<Ret>)
            return Ret{};
    }

    void Broadcast(Args... args) const
    {
        if (Func)
            Func(TEForward<Args>(args)...);
    }

    Ret operator()(Args... args) const
    {
        return Execute(TEForward<Args>(args)...);
    }

    [[nodiscard]] bool IsBound() const { return static_cast<bool>(Func); }
    explicit operator bool() const { return IsBound(); }
};

template <typename Signature>
struct TMulticastDelegate;

template <typename... Args>
struct TMulticastDelegate<void(Args...)>
{
    TEArray<TEFunction<void(Args...)>> Listeners;

    void Add(const TEFunction<void(Args...)> &listener) { Listeners.Add(listener); }
    void Add(TEFunction<void(Args...)> &&listener) { Listeners.Add(TEMove(listener)); }

    void Broadcast(Args... args) const
    {
        for (size_t i = 0; i < Listeners.Num(); ++i)
            Listeners[i](TEForward<Args>(args)...);
    }

    void operator()(Args... args) const
    {
        Broadcast(TEForward<Args>(args)...);
    }

    void Clear() { Listeners.Clear(); }
    [[nodiscard]] bool IsBound() const { return !Listeners.IsEmpty(); }
    explicit operator bool() const { return IsBound(); }
    [[nodiscard]] size_t Num() const { return Listeners.Num(); }
};

// ----------------------------------------------------------------------------
// Declarative Macro Helpers
// ----------------------------------------------------------------------------
#define DECLARE_DELEGATE(Name) using Name = TDelegate<void()>;
#define DECLARE_DELEGATE_ONE_PARAM(Name, Param1) using Name = TDelegate<void(Param1)>;
#define DECLARE_DELEGATE_TWO_PARAMS(Name, Param1, Param2) using Name = TDelegate<void(Param1, Param2)>;
#define DECLARE_DELEGATE_RET(Name, RetType) using Name = TDelegate<RetType()>;
#define DECLARE_DELEGATE_RET_ONE_PARAM(Name, RetType, Param1) using Name = TDelegate<RetType(Param1)>;

#define DECLARE_MULTICAST_DELEGATE(Name) using Name = TMulticastDelegate<void()>;
#define DECLARE_MULTICAST_DELEGATE_ONE_PARAM(Name, Param1) using Name = TMulticastDelegate<void(Param1)>;
#define DECLARE_MULTICAST_DELEGATE_TWO_PARAMS(Name, Param1, Param2) using Name = TMulticastDelegate<void(Param1, Param2)>;

// Event declaration with owning class context
#define DECLARE_EVENT(OwningType, EventName, ...) \
    class EventName : public TMulticastDelegate<void(__VA_ARGS__)> \
    { \
        friend class OwningType; \
    };

// ----------------------------------------------------------------------------
// Binding Helpers
// ----------------------------------------------------------------------------

// Single-Cast Delegate Binders
#define BIND_FN_SINGLE(delegate, obj, func) \
    delegate.Bind([obj](auto&&... args) { obj->func(TEForward<decltype(args)>(args)...); })

#define BIND_FN_SINGLE_ARGS(delegate, obj, func) \
    delegate.Bind([obj](auto&&... args) { obj->func(TEForward<decltype(args)>(args)...); })

#define BIND_FN_SINGLE_CONST(delegate, obj, func) \
    delegate.Bind([obj](auto&&... args) { obj->func(TEForward<decltype(args)>(args)...); })

#define BIND_LAMBDA_SINGLE(delegate, lambda) delegate.Bind(lambda)

// Multi-Cast Delegate Binders
#define BIND_FN_MULTI(delegate, obj, func) \
    delegate.Add([obj](auto&&... args) { obj->func(TEForward<decltype(args)>(args)...); })

#define BIND_FN_MULTI_ARGS(delegate, obj, func) \
    delegate.Add([obj](auto&&... args) { obj->func(TEForward<decltype(args)>(args)...); })

#define BIND_FN_MULTI_CONST(delegate, obj, func) \
    delegate.Add([obj](auto&&... args) { obj->func(TEForward<decltype(args)>(args)...); })

#define BIND_LAMBDA_MULTI(delegate, lambda) delegate.Add(lambda)
