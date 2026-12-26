#include "PreRequisites.h"
#include "SaveGame.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

SaveGame::SaveGame()
{
    Name = "NewSaveGame";
    Timestamp = TECast<uint64>(TETimePoint::Now().TicksNanoseconds / 1000000000LL);
}

SaveGame::SaveGame(const TEString &name) : SlotName(name), Name(name)
{
    Timestamp = TECast<uint64>(TETimePoint::Now().TicksNanoseconds / 1000000000LL);
}

bool SaveGame::SaveToFile(SaveGame &asset, const TEString &path)
{
    asset.Timestamp = TECast<uint64>(TETimePoint::Now().TicksNanoseconds / 1000000000LL);
    return SaveToFile(const_cast<const SaveGame &>(asset), path);
}

bool SaveGame::SaveToFile(const SaveGame &asset, const TEString &path)
{
    TEString content;
    content += "SaveGame: " + (asset.SlotName.IsEmpty() ? asset.Name : asset.SlotName) + "\n";
    content += "[TimeEngine.SaveGame]\n";
    content += "Version=" + TEString::FromInt(TECast<int32>(asset.Version)) + "\n";
    content += "SlotName=" + asset.SlotName + "\n";
    content += "Timestamp=" + TEString::FromInt64(TECast<int64>(asset.Timestamp)) + "\n";
    content += "PlaytimeSeconds=" + TEString::FromFloat(asset.PlaytimeSeconds) + "\n";

    content += "[IntData]\n";
    for (const auto &pair : asset.IntData)
    {
        content += pair.first + "=" + TEString::FromInt64(pair.second) + "\n";
    }

    content += "[FloatData]\n";
    for (const auto &pair : asset.FloatData)
    {
        content += pair.first + "=" + TEString::FromFloat(TECast<float32>(pair.second)) + "\n";
    }

    content += "[StringData]\n";
    for (const auto &pair : asset.StringData)
    {
        content += pair.first + "=" + pair.second + "\n";
    }

    content += "[BoolData]\n";
    for (const auto &pair : asset.BoolData)
    {
        content += pair.first + "=" + (pair.second ? "true" : "false") + "\n";
    }

    content += "[Script]\n";
    content += asset.SourceText + "\n";

    content += "[WorldState]\n";
    content += asset.SerializedWorldState + "\n";

    return TEFileSystem::WriteAllText(path, content);
}

bool SaveGame::LoadFromFile(SaveGame &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("SaveGame::LoadFromFile: File does not exist: {}", path.c_str());
        return false;
    }

    outAsset.Clear();

    TEString currentSection = "";
    bool inWorldState = false;
    bool inScript = false;
    TEString worldStateBuffer;
    TEString scriptBuffer;

    bool success = TEFileSystem::ForEachLine(path,
                                             [&](const TEString &line) -> bool
                                             {
                                                 TEString trimmed = line.Trim();

                                                 if (trimmed.StartsWith("[") && trimmed.EndsWith("]"))
                                                 {
                                                     if (inWorldState)
                                                     {
                                                         outAsset.SerializedWorldState = worldStateBuffer.Trim();
                                                         inWorldState = false;
                                                     }
                                                     if (inScript)
                                                     {
                                                         outAsset.SourceText = scriptBuffer;
                                                         inScript = false;
                                                     }

                                                     currentSection = trimmed.Substr(1, trimmed.Length() - 2);
                                                     if (currentSection == "WorldState")
                                                     {
                                                         inWorldState = true;
                                                         worldStateBuffer = "";
                                                     }
                                                     else if (currentSection == "Script")
                                                     {
                                                         inScript = true;
                                                         scriptBuffer = "";
                                                     }
                                                     return true;
                                                 }

                                                 if (inWorldState)
                                                 {
                                                     worldStateBuffer += line + "\n";
                                                     return true;
                                                 }

                                                 if (inScript)
                                                 {
                                                     scriptBuffer += line + "\n";
                                                     return true;
                                                 }

                                                 if (trimmed.IsEmpty())
                                                     return true;

                                                 int32 eqIdx = trimmed.Find("=");
                                                 if (eqIdx == -1)
                                                     return true;

                                                 TEString key = trimmed.Substr(0, eqIdx).Trim();
                                                 TEString val = trimmed.Substr(eqIdx + 1).Trim();

                                                 if (currentSection == "TimeEngine.SaveGame")
                                                 {
                                                     if (key == "Version")
                                                         outAsset.Version = TECast<uint32>(val.ToInt());
                                                     else if (key == "SlotName")
                                                         outAsset.SlotName = val;
                                                     else if (key == "Timestamp")
                                                         outAsset.Timestamp = TECast<uint64>(val.ToInt64());
                                                     else if (key == "PlaytimeSeconds")
                                                         outAsset.PlaytimeSeconds = val.ToFloat();
                                                 }
                                                 else if (currentSection == "IntData")
                                                 {
                                                     outAsset.IntData[key] = val.ToInt64();
                                                 }
                                                 else if (currentSection == "FloatData")
                                                 {
                                                     outAsset.FloatData[key] = TECast<float64>(val.ToFloat());
                                                 }
                                                 else if (currentSection == "StringData")
                                                 {
                                                     outAsset.StringData[key] = val;
                                                 }
                                                 else if (currentSection == "BoolData")
                                                 {
                                                     outAsset.BoolData[key] =
                                                         (val.ToLower() == "true" || val == "1");
                                                 }

                                                 return true;
                                             });

    if (inWorldState)
    {
        outAsset.SerializedWorldState = worldStateBuffer.Trim();
    }
    if (inScript)
    {
        outAsset.SourceText = scriptBuffer;
    }

    return success;
}

static AssetTypeDescriptor MakeSaveGameAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "SaveGame";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<SaveGame>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/SaveGameIcon.png";
    desc.DefaultHoverDescription = "TimeEngine runtime game state save asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<SaveGame>(h);
        if (!data)
            data = w.AddData<SaveGame>(h);
        return data && SaveGame::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<SaveGame>(h);
        return data && SaveGame::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<SaveGame>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<SaveGame>(dst);
        if (!dstData)
            dstData = w.AddData<SaveGame>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<SaveGame>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewSaveGame" : name;
        data->SlotName = data->Name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        SaveGame save(path.GetStem());
        SaveGame::SaveToFile(save, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(SaveGame, MakeSaveGameAssetDescriptor())
