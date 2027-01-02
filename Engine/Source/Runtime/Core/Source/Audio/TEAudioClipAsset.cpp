#include "PreRequisites.h"
#include "Audio/TEAudioClipAsset.hpp"
#include "AssetManager.hpp"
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
        outAsset.Name = path.GetStem();
        TEString sourcePath;
        bool parsedAnyField = false;

        TEFileSystem::ForEachLine(path,
                                  [&](const TEString &rawLine)
                                  {
                                      TEString ln = rawLine.Trim();
                                      if (ln.IsEmpty() || ln.StartsWith("//") || ln.StartsWith("---"))
                                          return true;

                                      if (ln.StartsWith("sound_cue "))
                                      {
                                          const int q1 = ln.Find("\"");
                                          if (q1 >= 0)
                                          {
                                              const int q2 = ln.Find("\"", q1 + 1);
                                              if (q2 > q1)
                                              {
                                                  outAsset.Name = ln.Mid(q1 + 1, q2 - q1 - 1);
                                                  parsedAnyField = true;
                                              }
                                          }
                                          return true;
                                      }

                                      const int eq = ln.Find("=");
                                      if (eq > 0)
                                      {
                                          TEString key = ln.Mid(0, eq).Trim();
                                          TEString val = ln.Mid(eq + 1).Trim();
                                          if (val.Length() >= 2 && val[0] == '"' && val[val.Length() - 1] == '"')
                                              val = val.Mid(1, val.Length() - 2);

                                          if (key == "clip")
                                          {
                                              sourcePath = val;
                                              parsedAnyField = true;
                                          }
                                          else if (key == "bus")
                                          {
                                              outAsset.BusName = val;
                                              parsedAnyField = true;
                                          }
                                          else if (key == "volume")
                                          {
                                              outAsset.Volume = val.ToFloat();
                                              parsedAnyField = true;
                                          }
                                          else if (key == "pitch")
                                          {
                                              outAsset.Pitch = val.ToFloat();
                                              parsedAnyField = true;
                                          }
                                          else if (key == "loop")
                                          {
                                              outAsset.Loop = val.Equals("true", ESearchCase::IgnoreCase);
                                              parsedAnyField = true;
                                          }
                                          else if (key == "spatial")
                                          {
                                              outAsset.Spatial = val.Equals("true", ESearchCase::IgnoreCase);
                                              parsedAnyField = true;
                                          }
                                          else if (key == "stream")
                                          {
                                              outAsset.Stream = val.Equals("true", ESearchCase::IgnoreCase);
                                              parsedAnyField = true;
                                          }
                                          else if (key == "normalize")
                                          {
                                              outAsset.Normalize = val.Equals("true", ESearchCase::IgnoreCase);
                                              parsedAnyField = true;
                                          }
                                      }
                                      return true;
                                  });

        if (!sourcePath.IsEmpty())
        {
            outAsset.SourceFilePath = sourcePath;
            if (AudioEngine::IsInitialized())
            {
                if (outAsset.ClipHandle != InvalidAudioClip)
                    AudioEngine::UnloadClip(outAsset.ClipHandle);
                const TEString resolvedPath = AudioEngine::ResolveAudioClipSourcePath(sourcePath, path.GetParentPath());
                if (TEFileSystem::Exists(resolvedPath))
                    outAsset.ClipHandle = AudioEngine::LoadClip(resolvedPath, outAsset.Stream);
            }
            return true;
        }
        return parsedAnyField;
    }

    outAsset.SourceFilePath = path;
    outAsset.Name = path.GetStem();
    if (AudioEngine::IsInitialized())
    {
        if (outAsset.ClipHandle != InvalidAudioClip)
            AudioEngine::UnloadClip(outAsset.ClipHandle);
        outAsset.ClipHandle = AudioEngine::LoadClip(path, outAsset.Stream);
        return outAsset.ClipHandle != InvalidAudioClip;
    }
    return true;
}

bool TEAudioClipAsset::SaveToFile(const TEAudioClipAsset &asset, const TEString &path)
{
    if (path.IsEmpty())
        return false;

    const TEString cueName = asset.Name.IsEmpty() ? path.GetStem() : asset.Name;
    TEString content = "// AssetType: AudioClip\n";
    content += "---BeginTScript---\n";
    content += "sound_cue \"" + cueName + "\" {\n";
    content += "    clip = \"" + asset.SourceFilePath.Replace("\\", "/") + "\"\n";
    if (!asset.BusName.IsEmpty())
        content += "    bus = \"" + asset.BusName + "\"\n";
    content += "    volume = " + TEString::FromFloat(asset.Volume) + "\n";
    content += "    pitch = " + TEString::FromFloat(asset.Pitch) + "\n";
    content += "    loop = " + TEString(asset.Loop ? "true" : "false") + "\n";
    content += "    spatial = " + TEString(asset.Spatial ? "true" : "false") + "\n";
    content += "    stream = " + TEString(asset.Stream ? "true" : "false") + "\n";
    content += "    normalize = " + TEString(asset.Normalize ? "true" : "false") + "\n";
    content += "}\n";
    content += "---EndTScript---\n";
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
    desc.ImportFn = [](AssetWorld &, const TEString &srcPath, const AssetImportConfig &config,
                       const TEString &dstPath) -> bool
    {
        auto getStr = [&](const TEString &key, const TEString &defVal) -> TEString
        {
            if (const TEString *v = config.CustomSettings.Find(key))
                return *v;
            return defVal;
        };

        TEAudioClipAsset clip;
        clip.Name = dstPath.GetStem();
        clip.SourceFilePath = srcPath.Replace("\\", "/");
        clip.Volume = getStr("Volume", "1.0").ToFloat();
        clip.Pitch = getStr("Pitch", "1.0").ToFloat();
        clip.Loop = getStr("Loop", "false").Equals("true", ESearchCase::IgnoreCase);
        clip.Spatial = getStr("Spatial", "false").Equals("true", ESearchCase::IgnoreCase);
        clip.Stream = getStr("Stream", "false").Equals("true", ESearchCase::IgnoreCase);
        clip.Normalize = getStr("Normalize", "false").Equals("true", ESearchCase::IgnoreCase);

        if (AudioEngine::IsInitialized())
        {
            clip.ClipHandle = AudioEngine::LoadClip(srcPath, clip.Stream);
            if (clip.ClipHandle == InvalidAudioClip)
            {
                TE_CORE_ERROR("TEAudioClipAsset::ImportFn - Failed to load audio from {0}", srcPath);
                return false;
            }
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
