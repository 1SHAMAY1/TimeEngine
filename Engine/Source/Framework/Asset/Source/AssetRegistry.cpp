#include "PreRequisites.h"
#include "AssetRegistry.hpp"
#include "Reflection/TEReflection.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TEMap<AssetHandle, TEString> AssetRegistry::s_HandleToPath;
TEMap<TEString, AssetHandle> AssetRegistry::s_PathToHandle;
AssetHandle AssetRegistry::s_NextHandle = 1;
uint64_t AssetRegistry::s_Generation = 1;

void AssetRegistry::RegisterBuiltinAssetTypes()
{
    auto &reg = TEReflectionRegistry::Get();
    reg.RegisterPrimitives();

    auto registerBuiltIn = [&](const char *typeName, const char *exts, const char *icon)
    {
        reg.RegisterAssetType(typeName, TEString(exts).Split(';'), icon, "Asset", TETypeSource::Native, "");
    };

    registerBuiltIn("Texture", ".tetexture;.png;.jpg;.jpeg;.bmp;.tga", "Assets/Visual/TextureIcon");
    registerBuiltIn("Sprite", ".tesprite", "Assets/Visual/SpriteIcon");
    registerBuiltIn("SpriteSheet", ".tespritesheet;.tesheet", "Assets/Visual/SpriteSheetIcon");
    registerBuiltIn("TileSet", ".tetileset", "Assets/World/TileSetIcon");
    registerBuiltIn("FlipBook", ".teflipbook", "Assets/Visual/FlipBookIcon");
    registerBuiltIn("FlipBookAnimation", ".teflipbook", "Assets/Visual/FlipBookIcon");
    registerBuiltIn("AudioClip", ".teaudio;.wav;.ogg;.mp3;.flac", "Assets/Audio/AudioIcon");
    registerBuiltIn("AudioBus", ".teaudiobus;.tebus", "Assets/Audio/AudioBusIcon");
    registerBuiltIn("Font", ".tefont;.ttf;.otf", "Assets/UI/FontIcon");
    registerBuiltIn("Material", ".tematerial;.temat", "Assets/Visual/MaterialIcon");
    registerBuiltIn("DataAsset", ".tedata", "Assets/Data/DataAssetIcon");
    registerBuiltIn("DataTable", ".tedatatable;.tetable", "Assets/Data/DataTableIcon");
    registerBuiltIn("StringTable", ".testrtable", "Assets/Data/StringTableIcon");
    registerBuiltIn("TScript", ".tscript", "Assets/Code/TScriptIcon");
    registerBuiltIn("SaveGame", ".tesave", "Assets/Gameplay/SaveGameIcon");
    registerBuiltIn("AnimationStateMachine", ".teanimstate;.teanimstate2d;.teanim", "Assets/Animation/AnimSMIcon");
    registerBuiltIn("StateTree", ".testatetree", "Assets/AI/StateTreeIcon");
    registerBuiltIn("UserStruct", ".testruct", "Assets/Data/UserStructIcon");
    registerBuiltIn("UserEnum", ".teenum", "Assets/Data/UserEnumIcon");
    registerBuiltIn("InputMappingContext", ".teimc", "Assets/Input/InputIcon");
    registerBuiltIn("Player", ".teplayer", "Assets/Gameplay/PlayerIcon");
    registerBuiltIn("PlayerController", ".tecontroller", "Assets/Gameplay/PlayerControllerIcon");
    registerBuiltIn("GameManager", ".tegamemanager", "Assets/Gameplay/GameManagerIcon");
}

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
    ++s_Generation;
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
        TEString path = *found;
        s_PathToHandle.Remove(path);
        s_HandleToPath.Remove(handle);
        TEReflectionRegistry::Get().UnregisterTypesBySourcePath(path);
        ++s_Generation;
    }
}

void AssetRegistry::Clear()
{
    s_HandleToPath.Clear();
    s_PathToHandle.Clear();
    s_NextHandle = 1;
    ++s_Generation;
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
    ++s_Generation;
}
