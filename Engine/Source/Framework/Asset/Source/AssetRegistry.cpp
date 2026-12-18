#include "PreRequisites.h"
#include "AssetRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TEMap<AssetHandle, TEString> AssetRegistry::s_HandleToPath;
TEMap<TEString, AssetHandle> AssetRegistry::s_PathToHandle;
AssetHandle AssetRegistry::s_NextHandle = 1;

AssetHandle AssetRegistry::RegisterPath(const TEString &path)
{
    auto *found = s_PathToHandle.Find(path);
    if (found)
    {
        return *found;
    }

    AssetHandle handle = s_NextHandle++;
    s_HandleToPath[handle] = path;
    s_PathToHandle[path] = handle;
    return handle;
}

TEString AssetRegistry::GetPath(AssetHandle handle)
{
    auto *found = s_HandleToPath.Find(handle);
    if (found)
    {
        return *found;
    }
    return "";
}

bool AssetRegistry::Exists(AssetHandle handle) { return s_HandleToPath.Find(handle) != nullptr; }

bool AssetRegistry::Exists(const TEString &path) { return s_PathToHandle.Find(path) != nullptr; }

void AssetRegistry::Unregister(AssetHandle handle)
{
    auto *found = s_HandleToPath.Find(handle);
    if (found)
    {
        s_PathToHandle.Remove(*found);
        s_HandleToPath.Remove(handle);
    }
}

void AssetRegistry::Clear()
{
    s_HandleToPath.Clear();
    s_PathToHandle.Clear();
    s_NextHandle = 1;
}

TEArray<TEPair<AssetHandle, TEString>> AssetRegistry::GetAllAssets()
{
    TEArray<TEPair<AssetHandle, TEString>> list;
    for (auto const &[handle, p] : s_HandleToPath)
    {
        list.Add({handle, p});
    }
    return list;
}

TEArray<TEPair<AssetHandle, TEString>> AssetRegistry::GetAssetsByExtensions(const TEArray<TEString> &exts)
{
    TEArray<TEPair<AssetHandle, TEString>> list;
    for (auto const &[handle, p] : s_HandleToPath)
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

void AssetRegistry::Save(const TEString &path)
{
    TEString out;
    for (auto const &[handle, p] : s_HandleToPath)
    {
        out += TEString::FromUInt64(handle) + ": " + p + "\n";
    }
    TEFileSystem::WriteAllText(path, out);
}

void AssetRegistry::Load(const TEString &path)
{
    s_HandleToPath.Clear();
    s_PathToHandle.Clear();

    TEFileSystem::ForEachLine(path,
                              [](const TEString &line)
                              {
                                  int colonPos = line.Find(": ");
                                  if (colonPos >= 0)
                                  {
                                      AssetHandle handle = static_cast<AssetHandle>(line.Left(colonPos).ToUInt64());
                                      TEString p = line.Mid(colonPos + 2);
                                      s_HandleToPath[handle] = p;
                                      s_PathToHandle[p] = handle;
                                      if (handle >= s_NextHandle)
                                          s_NextHandle = handle + 1;
                                  }
                                  return true;
                              });
}
