#pragma once

#include "Asset.hpp"
#include "SoundDSP.hpp"

// ============================================================================
// SoundSynthAsset — First-Class Asset Subclass for Synthesizer Patches
// ============================================================================

TE_CLASS()
class SoundSynthAsset : public Asset
{
public:
    GENERATED_BODY(SoundSynthAsset)

    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "SoundSynth";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Config.Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Polyphonic Stereo Synthesizer Instrument Asset (.teasset)";
        return s_Desc;
    }

    SoundSynthConfig &GetConfig() { return m_Config; }
    const SoundSynthConfig &GetConfig() const { return m_Config; }

private:
    AssetHandle m_Handle = 0;
    SoundSynthConfig m_Config;
};
