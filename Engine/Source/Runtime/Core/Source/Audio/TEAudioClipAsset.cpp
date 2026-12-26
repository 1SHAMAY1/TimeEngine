#include "PreRequisites.h"
#include "Audio/TEAudioClipAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

bool TEAudioClipAsset::LoadFromFile(TEAudioClipAsset &outAsset, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("TEAudioClipAsset: Failed to open file: {0}", path);
        return false;
    }

    if (path.EndsWith(".teasset", ESearchCase::IgnoreCase))
    {
        TEString sourcePath;
        TEFileSystem::ForEachLine(path,
                                  [&](const TEString &line)
                                  {
                                      if (line.StartsWith("Name: "))
                                          outAsset.Name = line.Mid(6).Trim();
                                      else if (line.StartsWith("Source: "))
                                          sourcePath = line.Mid(8).Trim();
                                      return true;
                                  });

        if (!sourcePath.IsEmpty())
        {
            outAsset.SourceFilePath = sourcePath;
            if (outAsset.ClipHandle != InvalidAudioClip)
                AudioEngine::UnloadClip(outAsset.ClipHandle);
            outAsset.ClipHandle = AudioEngine::LoadClip(sourcePath);
            return outAsset.ClipHandle != InvalidAudioClip;
        }
        return false;
    }

    outAsset.SourceFilePath = path;
    outAsset.Name = path.GetStem();
    if (outAsset.ClipHandle != InvalidAudioClip)
        AudioEngine::UnloadClip(outAsset.ClipHandle);
    outAsset.ClipHandle = AudioEngine::LoadClip(path);
    return outAsset.ClipHandle != InvalidAudioClip;
}

bool TEAudioClipAsset::SaveToFile(const TEAudioClipAsset &asset, const TEString &path)
{
    TEString content = "AudioClip: " + asset.Name + "\n";
    content += "Name: " + asset.Name + "\n";
    content += "Source: " + asset.SourceFilePath + "\n";
    return TEFileSystem::WriteAllText(path, content);
}

static AssetTypeDescriptor MakeAudioClipAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "AudioClip";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<TEAudioClipAsset>();
    desc.SupportedImportExts.Add(".wav");
    desc.SupportedImportExts.Add(".mp3");
    desc.SupportedImportExts.Add(".ogg");
    desc.SupportedImportExts.Add(".flac");
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Core/AudioIcon.png";
    desc.DefaultHoverDescription = "TimeEngine sound asset (.wav, .ogg, .mp3, .flac, .teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<TEAudioClipAsset>(h);
        if (!data)
            data = w.AddData<TEAudioClipAsset>(h);
        return data && TEAudioClipAsset::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<TEAudioClipAsset>(h);
        return data && TEAudioClipAsset::SaveToFile(*data, path);
    };
    desc.ImportFn = [](AssetWorld &, const TEString &srcPath, const AssetImportConfig &,
                       const TEString &dstPath) -> bool
    {
        TEAudioClipAsset clip;
        clip.Name = dstPath.GetStem();
        clip.SourceFilePath = srcPath;
        clip.ClipHandle = AudioEngine::LoadClip(srcPath);
        if (clip.ClipHandle == InvalidAudioClip)
        {
            TE_CORE_ERROR("TEAudioClipAsset::ImportFn - Failed to load audio from {0}", srcPath);
            return false;
        }
        return TEAudioClipAsset::SaveToFile(clip, dstPath);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<TEAudioClipAsset>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<TEAudioClipAsset>(dst);
        if (!dstData)
            dstData = w.AddData<TEAudioClipAsset>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<TEAudioClipAsset>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewAudioClip" : name;
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(AudioClip, MakeAudioClipAssetDescriptor())
