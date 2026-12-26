#include "TTSAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

static AssetTypeDescriptor MakeTTSAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "TTSAsset";
    desc.OwnerModule = "TextToAudioPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<TTSAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Text-to-Audio Speech Synthesis Asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<TTSAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<TTSAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<TTSAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<TTSAsset>(src);
        if (!srcAsset)
            return false;
        w.SetPayloadRef<TTSAsset>(dst, srcAsset->Clone());
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<TTSAsset>(name.IsEmpty() ? "NewTTSAsset" : name);
        w.SetPayloadRef<TTSAsset>(h, asset);
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(TTSAsset, MakeTTSAssetDescriptor())

TEString TTSAsset::SerializeToText() const
{
    TEString out;
    out += "TTSAsset: " + m_Name + "\n";
    out += "Text: " + Text + "\n";
    out += "Volume: " + TEString::FromFloat(Volume) + "\n";
    out += "Pitch: " + TEString::FromFloat(Pitch) + "\n";
    out += "Rate: " + TEString::FromFloat(Rate) + "\n";
    out += "EnableAcoustics: " + TEString(EnableAcoustics ? "true" : "false") + "\n";
    return out;
}

bool TTSAsset::SaveToFile(const TEString &path)
{
    return TEFileSystem::WriteAllText(path, SerializeToText());
}

bool TTSAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("TTSAsset::LoadFromFile: File does not exist: {0}", path.c_str());
        return false;
    }

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &rawLine)
                              {
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty())
                                      return true;

                                  if (line.StartsWith("TTSAsset:"))
                                      m_Name = line.Substr(9).Trim();
                                  else if (line.StartsWith("Text:"))
                                      Text = line.Substr(5).Trim();
                                  else if (line.StartsWith("Volume:"))
                                      Volume = line.Substr(7).Trim().ToFloat();
                                  else if (line.StartsWith("Pitch:"))
                                      Pitch = line.Substr(6).Trim().ToFloat();
                                  else if (line.StartsWith("Rate:"))
                                      Rate = line.Substr(5).Trim().ToFloat();
                                  else if (line.StartsWith("EnableAcoustics:"))
                                      EnableAcoustics = line.Substr(16).Trim().Equals("true", ESearchCase::IgnoreCase);

                                  return true;
                              });
    return true;
}
