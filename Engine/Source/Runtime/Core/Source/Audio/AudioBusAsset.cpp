#include "PreRequisites.h"
#include "Audio/AudioBusAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

bool AudioBusAsset::LoadFromFile(AudioBusAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    outAsset.Name = path.GetStem();
    outAsset.BusName = outAsset.Name;
    bool sawLegacyDataAssetHeader = false;

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &line)
                              {
                                  if (line.StartsWith("DataAsset: "))
                                      sawLegacyDataAssetHeader = true;
                                  else if (line.StartsWith("AudioBusAsset: "))
                                      outAsset.Name = line.Mid(15).Trim();
                                  else if (line.StartsWith("BusName: "))
                                      outAsset.BusName = line.Mid(9).Trim();
                                  else if (line.StartsWith("ParentBusName: "))
                                      outAsset.ParentBusName = line.Mid(15).Trim();
                                  else if (line.StartsWith("ParentBusPath: "))
                                      outAsset.ParentBusPath = line.Mid(15).Trim();
                                  else if (line.StartsWith("Volume: "))
                                      outAsset.Volume = line.Mid(8).Trim().ToFloat();
                                  else if (line.StartsWith("Pitch: "))
                                      outAsset.Pitch = line.Mid(7).Trim().ToFloat();
                                  else if (line.StartsWith("Muted: "))
                                      outAsset.bMuted = (line.Mid(7).Trim() == "true");
                                  else if (line.StartsWith("Solo: "))
                                      outAsset.bSolo = (line.Mid(6).Trim() == "true");
                                  else if (line.StartsWith("MaxConcurrentVoices: "))
                                      outAsset.MaxConcurrentVoices = line.Mid(21).Trim().ToInt();
                                  else if (line.StartsWith("DuckingTargetBus: "))
                                      outAsset.DuckingTargetBus = line.Mid(18).Trim();
                                  else if (line.StartsWith("DuckingAmount: "))
                                      outAsset.DuckingAmount = line.Mid(15).Trim().ToFloat();
                                  return true;
                              });

    if (sawLegacyDataAssetHeader)
    {
        TE_CORE_WARN("AudioBusAsset::LoadFromFile: Legacy DataAsset stub header in '{0}'. Re-save to migrate to "
                     "'AudioBusAsset:' format.",
                     path.c_str());
    }

    return true;
}

bool AudioBusAsset::SaveToFile(const AudioBusAsset &asset, const TEString &path)
{
    TEString content = "AudioBusAsset: " + asset.Name + "\n";
    content += "BusName: " + asset.BusName + "\n";
    content += "ParentBusName: " + asset.ParentBusName + "\n";
    content += "ParentBusPath: " + asset.ParentBusPath + "\n";
    content += "Volume: " + TEString::FromFloat(asset.Volume) + "\n";
    content += "Pitch: " + TEString::FromFloat(asset.Pitch) + "\n";
    content += "Muted: " + TEString(asset.bMuted ? "true" : "false") + "\n";
    content += "Solo: " + TEString(asset.bSolo ? "true" : "false") + "\n";
    content += "MaxConcurrentVoices: " + TEString::FromInt(asset.MaxConcurrentVoices) + "\n";
    content += "DuckingTargetBus: " + asset.DuckingTargetBus + "\n";
    content += "DuckingAmount: " + TEString::FromFloat(asset.DuckingAmount) + "\n";

    return TEFileSystem::WriteAllText(path, content);
}

static AssetTypeDescriptor MakeAudioBusAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "AudioBusAsset";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<AudioBusAsset>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/AudioIcon.png";
    desc.DefaultHoverDescription =
        "AudioBus Asset: Defines mix routing, volume/pitch attenuation, mute/solo, and ducking.";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<AudioBusAsset>(h);
        if (!data)
            data = w.AddData<AudioBusAsset>(h);
        return data && AudioBusAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<AudioBusAsset>(h);
        return data && AudioBusAsset::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<AudioBusAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<AudioBusAsset>(dst);
        if (!dstData)
            dstData = w.AddData<AudioBusAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<AudioBusAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewAudioBus" : name;
        data->BusName = data->Name;
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &, AssetHandle, const TEString &dirPath)
    {
        TEFileSystem::CreateDirectories(dirPath);
        TEString baseName = "NewAudioBus";
        TEString finalPath = dirPath / (baseName + ".teasset");
        int32 counter = 1;
        while (TEFileSystem::Exists(finalPath))
            finalPath = dirPath / (baseName + "_" + TEString::FromInt(counter++) + ".teasset");

        AudioBusAsset bus;
        bus.Name = finalPath.GetStem();
        bus.BusName = bus.Name;
        AudioBusAsset::SaveToFile(bus, finalPath);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(AudioBusAsset, MakeAudioBusAssetDescriptor())
