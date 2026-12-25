#pragma once
#include "Asset.hpp"
#include "GameplayUtils.hpp"

class TE_API AssetRegistry
{
public:
    static AssetHandle RegisterPath(const TEString &path);
    static TEString GetPath(AssetHandle handle);
    static bool Exists(AssetHandle handle);
    static bool Exists(const TEString &path);
    static void Unregister(AssetHandle handle);
    static void Clear();

    static uint64_t GetGeneration() { return s_Generation; }
    static void RegisterBuiltinAssetTypes();

    static TEArray<TEPair<AssetHandle, TEString>> GetAllAssets();
    static TEArray<TEPair<AssetHandle, TEString>> GetAssetsByExtensions(const TEArray<TEString> &exts);
    static TEArray<TEPair<AssetHandle, TEString>> GetAssetsByType(const TEString &reflectedTypeName);
    static TEString GetAssetType(const TEString &path);
    static void InvalidateAssetType(const TEString &path);
    static bool AreAssetTypesEquivalent(const TEString &typeA, const TEString &typeB);
    static bool MatchesAssetType(const TEString &path, const TEString &expectedType);

    static void Save(const TEString &path);
    static void Load(const TEString &path);

private:
    static TEMap<AssetHandle, TEString> &GetHandleToPath();
    static TEMap<TEString, AssetHandle> &GetPathToHandle();
    static TEMap<TEString, TEString> &GetPathToAssetType();
    static AssetHandle s_NextHandle;
    static uint64_t s_Generation;
};
