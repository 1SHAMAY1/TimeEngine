#pragma once

#include "Asset.hpp"
#include "SoundSequencer.hpp"

// ============================================================================
// SoundScoreAsset — First-Class Asset Subclass for Multi-Track Scores
// ============================================================================

TE_CLASS()
class SoundScoreAsset : public Asset
{
public:
    GENERATED_BODY(SoundScoreAsset)

    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "SoundScore";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Multi-Track Musical Score Asset (.teasset)";
        return s_Desc;
    }

    SoundScoreEngine &GetScoreEngine() { return m_ScoreEngine; }
    const SoundScoreEngine &GetScoreEngine() const { return m_ScoreEngine; }

    TEString m_Name = "NewSoundScore";

private:
    AssetHandle m_Handle = 0;
    SoundScoreEngine m_ScoreEngine;
};
