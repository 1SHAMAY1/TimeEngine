#pragma once

#include "Utils/TEFileSystem.hpp"

// ============================================================================
// SoundModuleAsset — Reusable TScript DSP / Music Modulation Module Asset
// ============================================================================

TE_CLASS()
class SoundModuleAsset
{
public:
    GENERATED_BODY(SoundModuleAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "SoundModule";
        return s_Type;
    }
    const TEString &GetName() const { return m_Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Reusable TScript DSP / Music Module Asset (.teasset)";
        return s_Desc;
    }

    bool SaveToFile(const TEString &path)
    {
        return TEFileSystem::WriteAllText(path, "SoundModule: " + m_Name + "\n---TSCRIPT---\n" + m_TScriptCode);
    }

    TEString m_Name = "NewSoundModule";
    TEString m_TScriptCode;
};
