#pragma once

#ifdef __cplusplus
// ====================================================================================
// Core Foundation Includes
// ====================================================================================
#include <cstdint>
#include <cstddef>
#include <cassert>
#include <type_traits>
#include <functional>
#include <atomic>

// ====================================================================================
// Platform Detection & API Export Macros
// ====================================================================================
// Used to support DLL export/import on Windows.

#if defined(_WIN32) || defined(_WIN64) || defined(__WIN32__) || defined(__WINDOWS__)
#ifndef TE_PLATFORM_WINDOWS
#define TE_PLATFORM_WINDOWS
#endif
#elif defined(__APPLE__) || defined(__MACH__)
#ifndef TE_PLATFORM_MACOS
#define TE_PLATFORM_MACOS
#endif
#elif defined(__linux__) || defined(__gnu_linux__)
#ifndef TE_PLATFORM_LINUX
#define TE_PLATFORM_LINUX
#endif
#endif

#ifdef _MSC_VER
#pragma warning(disable : 4251) // class 'xxx' needs to have dll-interface to be used by clients of class 'yyy'
#pragma warning(disable : 4275) // non dll-interface class 'xxx' used as base for dll-interface class 'yyy'
#endif

#ifdef TE_PLATFORM_WINDOWS
#ifdef TE_BUILD_DLL
#define TE_API __declspec(dllexport)
#else
#define TE_API __declspec(dllimport)
#endif
#else
#define TE_API __attribute__((visibility("default")))
#endif

// ====================================================================================
// Core Engine Types & Containers
// ====================================================================================
#include "EngineTypes/EngineTypes.hpp"

// ====================================================================================
// Common Macros
// ====================================================================================
// Bit masking macro to set a specific bit (used for flags, event categories, etc.)
#define BIT(x) (1 << x)

#define TE_EXPAND(x) x
#define TE_CONCAT_INNER(a, b) a##b
#define TE_CONCAT(a, b) TE_CONCAT_INNER(a, b)

// === [Meta Marker Macros for Classes, Structs, Enums, Functions, Native Types] ===
#define TE_CLASS(...)
#define TE_STRUCT(...)
#define TE_ENUM(...)
#define TE_FUNCTION(...)
#define TE_NATIVE_TYPE(TypeName)                                                                                       \
    inline TENativeTypeAutoRegister<TypeName> s_TENativeTypeReg_##TypeName(#TypeName);

// === [Generated Bodies — keep standalone TEString + TEHT reflector access] ===
#define GENERATED_BODY(Class)                                                                                          \
    using SelfType = Class;                                                                                            \
    inline static const TEString StaticClassName = #Class;                                                             \
    friend struct TEHT_##Class##_Reflector;

#define GENERATED_STRUCT_BODY(Struct)                                                                                  \
    using SelfType = Struct;                                                                                           \
    inline static const TEString StaticStructName = #Struct;                                                           \
    friend struct TEHT_##Struct##_Reflector;

// === [Unified TE_PROPERTY Declaration & Marker Macro] ===
// 0-3 args: metadata marker ([[maybe_unused]])
// 4-5 args: (Type, Var, DisplayName, Default[, Flags]) -> member declaration
// 6 args:   (Type, Var, DisplayName, Default, Get, Set) -> member + Get/Set accessors
// 7 args:   (Type, Var, DisplayName, Default, Get, Set, Const) -> member + const Get/Set accessors
#define TE_PROP_SELECT(_0, _1, _2, _3, _4, _5, _6, _7, NAME, ...) NAME
#define TE_PROP_0(...) [[maybe_unused]]
#define TE_PROP_1(...) [[maybe_unused]]
#define TE_PROP_2(...) [[maybe_unused]]
#define TE_PROP_3(...) [[maybe_unused]]
#define TE_PROP_4(Type, Var, DName, Default) Type Var = Default;
#define TE_PROP_5(Type, Var, DName, Default, Flags) Type Var = Default;
#define TE_PROP_6(Type, Var, DName, Default, Get, Set)                                                                 \
    Type Var = Default;                                                                                                \
    Type Get##Get() { return Var; }                                                                                    \
    void Set##Set(Type val) { Var = val; }
#define TE_PROP_7(Type, Var, DName, Default, Get, Set, Const)                                                          \
    Type Var = Default;                                                                                                \
    Type Get##Get() Const { return Var; }                                                                              \
    void Set##Set(Type val) { Var = val; }
#define TE_PROPERTY(...)                                                                                               \
    TE_EXPAND(TE_PROP_SELECT(dummy, ##__VA_ARGS__, TE_PROP_7, TE_PROP_6, TE_PROP_5, TE_PROP_4, TE_PROP_3, TE_PROP_2,  \
                             TE_PROP_1, TE_PROP_0)(__VA_ARGS__))

// ====================================================================================
// Cross-Platform Compiler Helpers
// ====================================================================================
#ifndef _WIN32
#include <cstring>
template <size_t Size> inline int strcpy_s(char (&dest)[Size], const char *src)
{
    if (src == nullptr)
        return 22; // EINVAL
    size_t src_len = std::strlen(src);
    if (src_len >= Size)
    {
        if (Size > 0)
            dest[0] = '\0';
        return 34; // ERANGE
    }
    std::strncpy(dest, src, Size - 1);
    dest[src_len] = '\0';
    return 0;
}

template <size_t Size> inline int strncpy_s(char (&dest)[Size], const char *src, size_t count)
{
    if (src == nullptr)
        return 22; // EINVAL
    size_t copy_len = count < Size ? count : Size - 1;
    std::strncpy(dest, src, copy_len);
    dest[copy_len] = '\0';
    return 0;
}
#endif

#ifndef _MSC_VER
#if defined(__i386__) || defined(__x86_64__)
#define __debugbreak() __asm__ volatile("int $3")
#elif defined(__aarch64__)
#define __debugbreak() __asm__ volatile("brk #0xf000")
#elif defined(__arm__)
#define __debugbreak() __asm__ volatile("udf #254")
#else
#include <signal.h>
#define __debugbreak() raise(SIGTRAP)
#endif
#endif

// ====================================================================================
// Centralized Cross-Platform OS Workarounds
// ====================================================================================
#ifdef TE_PLATFORM_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#ifdef ERROR
#undef ERROR
#endif
#ifdef GetClassName
#undef GetClassName
#endif
#ifdef GetObject
#undef GetObject
#endif
#ifdef Yield
#undef Yield
#endif
#ifdef small
#undef small
#endif
#ifdef SendMessage
#undef SendMessage
#endif
#ifdef PostMessage
#undef PostMessage
#endif
#ifdef DrawText
#undef DrawText
#endif
#ifdef CreateWindow
#undef CreateWindow
#endif
#endif

#if defined(__APPLE__) && !defined(__clang__)
// GCC on macOS compatibility fix for SDK assertions
#define xnu_static_assert_struct_size(...)
#define xnu_static_assert_struct_size_kernel_user(...)
#define xnu_static_assert_struct_size_kernel_user64_user32(...)
#endif

#ifndef TE_PLATFORM_WINDOWS
#include <cstdlib>
#include <dlfcn.h>
using HMODULE = void *;
#define GetProcAddress dlsym
#define FreeLibrary dlclose

inline HMODULE LoadLibraryW(const wchar_t *wpath)
{
    if (!wpath)
        return nullptr;
    char path[1024];
    wcstombs(path, wpath, sizeof(path));
    path[sizeof(path) - 1] = '\0';
    return dlopen(path, RTLD_NOW);
}
#endif

// ====================================================================================
// Packaging & Shipping Gameplay Macros
// ====================================================================================
#if defined(TE_SHIPPING)
#define TE_DEVELOPMENT_ONLY(code)
#define TE_SHIPPING_ONLY(code) code
#else
#define TE_DEVELOPMENT_ONLY(code) code
#define TE_SHIPPING_ONLY(code)
#endif

// ====================================================================================
// Centralized Graphics API Support Detection
// ====================================================================================
#if defined(TE_PLATFORM_MACOS)
    // macOS strictly supports only Metal
    #if defined(TE_TARGET_API_DX11) || defined(TE_TARGET_API_OPENGL) || defined(TE_TARGET_API_VULKAN) || defined(TE_TARGET_API_OPENGLES)
        #error "macOS strictly supports only the Metal graphics backend. Other graphics backends cannot be targeted on macOS."
    #else
        #define TE_SUPPORT_METAL
    #endif
#else
    // Non-macOS Platforms (Windows & Linux)
    #if defined(TE_TARGET_API_DX11)
        #if defined(TE_PLATFORM_WINDOWS)
            #define TE_SUPPORT_DIRECTX11
        #else
            #error "DirectX 11 backend is only supported on Windows platforms."
        #endif
    #elif defined(TE_TARGET_API_OPENGL)
        #define TE_SUPPORT_OPENGL
    #elif defined(TE_TARGET_API_VULKAN)
        #define TE_SUPPORT_VULKAN
    #elif defined(TE_TARGET_API_OPENGLES)
        #define TE_SUPPORT_OPENGLES
    #elif defined(TE_TARGET_API_METAL)
        #error "Metal backend is only supported on macOS."
    #else
        // Default (All): Multi-Backend Support based on Host Platform
        #if defined(TE_PLATFORM_WINDOWS)
            #define TE_SUPPORT_OPENGL
            #define TE_SUPPORT_OPENGLES
            #define TE_SUPPORT_DIRECTX11
            #define TE_SUPPORT_VULKAN
        #elif defined(TE_PLATFORM_LINUX)
            #define TE_SUPPORT_OPENGL
            #define TE_SUPPORT_OPENGLES
            #define TE_SUPPORT_VULKAN
        #endif
    #endif
#endif

// ====================================================================================
// Global Engine Namespace Exposure
// ====================================================================================
namespace TE
{
}
using namespace TE;
#endif // __cplusplus
