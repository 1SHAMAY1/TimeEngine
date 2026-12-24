#include "PreRequisites.h"
#include "AssetRegistry.hpp"
#include "Reflection/TEReflection.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TEMap<AssetHandle, TEString> &AssetRegistry::GetHandleToPath()
{
    static TEMap<AssetHandle, TEString> s_HandleToPath;
    return s_HandleToPath;
}

TEMap<TEString, AssetHandle> &AssetRegistry::GetPathToHandle()
{
    static TEMap<TEString, AssetHandle> s_PathToHandle;
    return s_PathToHandle;
}
AssetHandle AssetRegistry::s_NextHandle = 1;
uint64_t AssetRegistry::s_Generation = 1;

void AssetRegistry::RegisterBuiltinAssetTypes()
{
    auto &reg = TEReflectionRegistry::Get();
    reg.RegisterPrimitives();
    // Asset types now self-register via TE_REGISTER_ASSET / AssetManager::RegisterAssetType.
}

AssetHandle AssetRegistry::RegisterPath(const TEString &path)
{
    if (path.IsEmpty())
    {
        return 0;
    }

    auto &pathToHandle = GetPathToHandle();
    auto *found = pathToHandle.Find(path);
    if (found)
    {
        return *found;
    }

    AssetHandle handle = s_NextHandle++;
    GetHandleToPath()[handle] = path;
    pathToHandle[path] = handle;
    ++s_Generation;
    return handle;
}

TEString AssetRegistry::GetPath(AssetHandle handle)
{
    auto *found = GetHandleToPath().Find(handle);
    if (found)
    {
        return *found;
    }
    return "";
}

bool AssetRegistry::Exists(AssetHandle handle) { return GetHandleToPath().Find(handle) != nullptr; }

bool AssetRegistry::Exists(const TEString &path) { return GetPathToHandle().Find(path) != nullptr; }

void AssetRegistry::Unregister(AssetHandle handle)
{
    auto &handleToPath = GetHandleToPath();
    auto *found = handleToPath.Find(handle);
    if (found)
    {
        TEString path = *found;
        GetPathToHandle().Remove(path);
        handleToPath.Remove(handle);
        TEReflectionRegistry::Get().UnregisterTypesBySourcePath(path);
        ++s_Generation;
    }
}

void AssetRegistry::Clear()
{
    GetHandleToPath().Clear();
    GetPathToHandle().Clear();
    s_NextHandle = 1;
    ++s_Generation;
}

TEArray<TEPair<AssetHandle, TEString>> AssetRegistry::GetAllAssets()
{
    TEArray<TEPair<AssetHandle, TEString>> list;
    for (auto const &[handle, p] : GetHandleToPath())
    {
        list.Add({handle, p});
    }
    return list;
}

TEArray<TEPair<AssetHandle, TEString>> AssetRegistry::GetAssetsByExtensions(const TEArray<TEString> &exts)
{
    TEArray<TEPair<AssetHandle, TEString>> list;
    for (auto const &[handle, p] : GetHandleToPath())
    {
        TEString ext = p.GetExtension();
        for (const auto &e : exts)
        {
            if (ext.Equals(e, ESearchCase::IgnoreCase))
            {
                list.Add({handle, p});
                break;
            }
        }
    }
    return list;
}

TEArray<TEPair<AssetHandle, TEString>> AssetRegistry::GetAssetsByType(const TEString &reflectedTypeName)
{
    if (reflectedTypeName.IsEmpty() || reflectedTypeName == "Asset" || reflectedTypeName == "Any")
    {
        return GetAllAssets();
    }

    TEArray<TEString> exts = TEReflectionRegistry::Get().GetExtensionsForAssetType(reflectedTypeName);
    if (exts.Num() == 0)
        return {};
    return GetAssetsByExtensions(exts);
}

void AssetRegistry::Save(const TEString &path)
{
    TEString out;
    for (auto const &[handle, p] : GetHandleToPath())
    {
        out += TEString::FromUInt64(handle) + ": " + p + "\n";
    }
    TEFileSystem::WriteAllText(path, out);
}

void AssetRegistry::Load(const TEString &path)
{
    auto &handleToPath = GetHandleToPath();
    auto &pathToHandle = GetPathToHandle();
    handleToPath.Clear();
    pathToHandle.Clear();

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &line)
                              {
                                  int colonPos = line.Find(": ");
                                  if (colonPos >= 0)
                                  {
                                      AssetHandle handle = static_cast<AssetHandle>(line.Left(colonPos).ToUInt64());
                                      TEString p = line.Mid(colonPos + 2);
                                      handleToPath[handle] = p;
                                      pathToHandle[p] = handle;
                                      if (handle >= s_NextHandle)
                                          s_NextHandle = handle + 1;
                                  }
                                  return true;
                              });
    ++s_Generation;
}
