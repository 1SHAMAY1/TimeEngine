#pragma once

#include "PreRequisites.h"
#include "AssetWorld.hpp"
#include "AssetTypeRegistry.hpp"

class TE_API AssetLoadSystem
{
public:
    static AssetHandle Load(AssetWorld &world, AssetHandle handle, const TEString &path, const TEString &typeName);
    static AssetHandle CreateDefault(AssetWorld &world, AssetHandle handle, const TEString &typeName,
                                     const TEString &name, const TEString &path = "");
};

class TE_API AssetReloadSystem
{
public:
    static bool Reload(AssetWorld &world, AssetHandle handle);
    static bool Reimport(AssetWorld &world, AssetHandle handle, const TEString &path);
};

class TE_API AssetSaveSystem
{
public:
    static bool Save(AssetWorld &world, AssetHandle handle, const TEString &path = "");
    static uint32 SaveAllDirty(AssetWorld &world);
};

class TE_API AssetStreamingSystem
{
public:
    static uint32 LoadDependencies(AssetWorld &world, AssetHandle rootHandle);
};

class TE_API AssetGCSystem
{
public:
    static uint32 CollectUnused(AssetWorld &world);
};
