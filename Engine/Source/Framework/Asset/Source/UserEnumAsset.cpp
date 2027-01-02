#include "PreRequisites.h"
#include "UserEnumAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

void UserEnumAsset::AddEntry(const TEString &name, int64 value, const TEString &displayName)
{
    Entries.Add(TEEnumEntry(name, value, displayName));
}

void UserEnumAsset::RemoveEntry(size_t index)
{
    if (index < Entries.Num())
        Entries.RemoveAt(index);
}

void UserEnumAsset::RegisterInReflection() const
{
    if (Name.IsEmpty())
        return;

    auto &reg = TEReflectionRegistry::Get();
    if (!SourcePath.IsEmpty())
        reg.UnregisterTypesBySourcePath(SourcePath);

    TEReflectedEnum en(Name, TETypeSource::EditorAsset, SourcePath);
    en.Entries = Entries;
    en.IsBitmask = IsBitmask;
    reg.RegisterEnum(en);
}

bool UserEnumAsset::LoadFromFile(UserEnumAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("UserEnumAsset: Failed to open file for reading: {0}", path);
        return false;
    }

    outAsset.SourcePath = path;
    outAsset.Entries.Clear();
    outAsset.IsBitmask = false;

    bool ok = TEFileSystem::ForEachLine(path,
                                        [&](const TEString &line)
                                        {
                                            if (line.StartsWith("UserEnum: "))
                                            {
                                                outAsset.Name = line.Mid(10).Trim();
                                            }
                                            else if (line.StartsWith("Bitmask: "))
                                            {
                                                TEString bStr = line.Mid(9).Trim();
                                                outAsset.IsBitmask =
                                                    (bStr == "1" || bStr.Equals("true", ESearchCase::IgnoreCase));
                                            }
                                            else if (line.StartsWith("Entry: "))
                                            {
                                                TEArray<TEString> parts = line.Mid(7).Split('|');
                                                if (parts.Num() >= 2)
                                                {
                                                    TEString name = parts[0];
                                                    int64 value = parts[1].ToInt64();
                                                    TEString display = parts.Num() >= 3 ? parts[2] : name;
                                                    outAsset.Entries.Add(TEEnumEntry(name, value, display));
                                                }
                                            }
                                            return true;
                                        });
    if (ok)
        outAsset.RegisterInReflection();
    return ok;
}

bool UserEnumAsset::SaveToFile(UserEnumAsset &asset, const TEString &path)
{
    asset.SourcePath = path;
    TEString content;
    content += "UserEnum: " + asset.Name + "\n";
    content += TEString("Bitmask: ") + (asset.IsBitmask ? "1" : "0") + "\n";
    content += "EntryCount: " + TEString::FromInt(TECast<int32>(asset.Entries.Num())) + "\n";
    for (size_t i = 0; i < asset.Entries.Num(); ++i)
    {
        const TEEnumEntry &e = asset.Entries[i];
        content += "Entry: " + e.Name + "|" + TEString::FromInt64(e.Value) + "|" + e.DisplayName + "\n";
    }

    if (!TEFileSystem::WriteAllText(path, content))
    {
        TE_CORE_ERROR("UserEnumAsset: Failed to write file: {0}", path);
        return false;
    }

    asset.RegisterInReflection();
    return true;
}

static AssetTypeDescriptor MakeUserEnumAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "UserEnum";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<UserEnumAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Data/UserEnumIcon.png";
    desc.DefaultHoverDescription = "User-defined reflected enum asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<UserEnumAsset>(h);
        if (!data)
            data = w.AddData<UserEnumAsset>(h);
        return data && UserEnumAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<UserEnumAsset>(h);
        if (!data)
            return false;
        UserEnumAsset copy = *data;
        return UserEnumAsset::SaveToFile(copy, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<UserEnumAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<UserEnumAsset>(dst);
        if (!dstData)
            dstData = w.AddData<UserEnumAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<UserEnumAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewEnum" : name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &path)
    {
        UserEnumAsset en;
        en.Name = path.GetStem();
        UserEnumAsset::SaveToFile(en, path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(UserEnum, MakeUserEnumAssetDescriptor())
