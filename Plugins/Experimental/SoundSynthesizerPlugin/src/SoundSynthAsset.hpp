#pragma once

#include "SoundDSP.hpp"

// ============================================================================
// SoundSynthAsset — First-Class Asset Type for Synthesizer Patches
// ============================================================================

TE_CLASS()
class SoundSynthAsset
{
public:
    GENERATED_BODY(SoundSynthAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "SoundSynth";
        return s_Type;
    }
    const TEString &GetName() const { return m_Config.Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Polyphonic Stereo Synthesizer Instrument Asset (.teasset)";
        return s_Desc;
    }

    SoundSynthConfig &GetConfig() { return m_Config; }
    const SoundSynthConfig &GetConfig() const { return m_Config; }

    bool LoadFromFile(const TEString &path)
    {
        SoundSynthEngine eng;
        if (!eng.LoadFromFile(path))
            return false;
        m_Config = eng.Config;
        return true;
    }

    bool SaveToFile(const TEString &path) const
    {
        SoundSynthEngine eng;
        eng.Config = m_Config;
        return eng.SaveToFile(path);
    }

private:
    SoundSynthConfig m_Config;
};
