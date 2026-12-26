#pragma once

#include "EngineTypes/TENumeric.hpp"
#include "EngineTypes/TEString.hpp"

// ====================================================================================
// Pure-Data Object & Class Handle Pointers (ECS-Friendly, Zero Aliases)
// ====================================================================================

using AssetHandle = uint64;
inline constexpr AssetHandle NullAssetHandle = 0;

// Hard Object Reference (8 bytes, trivially copyable — ideal for hot ECS components)
template <typename T> struct TEObjectPtr
{
    AssetHandle Handle = NullAssetHandle;

    constexpr TEObjectPtr() noexcept = default;
    constexpr explicit TEObjectPtr(AssetHandle handle) noexcept : Handle(handle) {}

    [[nodiscard]] constexpr bool IsValid() const noexcept { return Handle != NullAssetHandle; }
    constexpr void Reset() noexcept { Handle = NullAssetHandle; }
    constexpr bool operator==(const TEObjectPtr &other) const noexcept { return Handle == other.Handle; }
    constexpr bool operator!=(const TEObjectPtr &other) const noexcept { return Handle != other.Handle; }
};

// Hard Class Reference (8 bytes, trivially copyable — ideal for hot ECS components)
template <typename T> struct TEClassPtr
{
    AssetHandle Handle = NullAssetHandle;

    constexpr TEClassPtr() noexcept = default;
    constexpr explicit TEClassPtr(AssetHandle handle) noexcept : Handle(handle) {}

    [[nodiscard]] constexpr bool IsValid() const noexcept { return Handle != NullAssetHandle; }
    constexpr void Reset() noexcept { Handle = NullAssetHandle; }
    constexpr bool operator==(const TEClassPtr &other) const noexcept { return Handle == other.Handle; }
    constexpr bool operator!=(const TEClassPtr &other) const noexcept { return Handle != other.Handle; }
};

// Soft Object Reference (lazy handle + asset path — use for optional/on-demand/serialized refs, not hot loops)
template <typename T> struct TESoftObjectPtr
{
    AssetHandle Handle = NullAssetHandle;
    TEString Path;

    TESoftObjectPtr() = default;
    explicit TESoftObjectPtr(const TEString &path) : Path(path) {}
    TESoftObjectPtr(AssetHandle handle, const TEString &path) : Handle(handle), Path(path) {}

    [[nodiscard]] bool IsValid() const noexcept { return Handle != NullAssetHandle || !Path.IsEmpty(); }
    [[nodiscard]] bool IsLoaded() const noexcept { return Handle != NullAssetHandle; }
    void Reset()
    {
        Handle = NullAssetHandle;
        Path.Clear();
    }
};

// Soft Class Reference (lazy handle + asset path — use for optional/on-demand/serialized class refs, not hot loops)
template <typename T> struct TESoftClassPtr
{
    AssetHandle Handle = NullAssetHandle;
    TEString Path;

    TESoftClassPtr() = default;
    explicit TESoftClassPtr(const TEString &path) : Path(path) {}
    TESoftClassPtr(AssetHandle handle, const TEString &path) : Handle(handle), Path(path) {}

    [[nodiscard]] bool IsValid() const noexcept { return Handle != NullAssetHandle || !Path.IsEmpty(); }
    [[nodiscard]] bool IsLoaded() const noexcept { return Handle != NullAssetHandle; }
    void Reset()
    {
        Handle = NullAssetHandle;
        Path.Clear();
    }
};
