#pragma once

#include "Asset.hpp"
#include "Utils/TEFileSystem.hpp"

// ============================================================================
// SoundModuleAsset — Reusable TScript DSP / Music Modulation Module Asset
// ============================================================================

TE_CLASS()
class SoundModuleAsset : public Asset
{
public:
    GENERATED_BODY(SoundModuleAsset)

    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "SoundModule";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Reusable TScript DSP / Music Module Asset (.teasset)";
        return s_Desc;
    }

    bool SaveToFile(const TEString &path) override
    {
        SetAssetPath(path);
        return TEFileSystem::WriteAllText(path, "SoundModule: " + m_Name + "\n---TSCRIPT---\n" + m_TScriptCode);
    }

    TEString m_Name = "NewSoundModule";
    TEString m_TScriptCode;

private:
    AssetHandle m_Handle = 0;
};
