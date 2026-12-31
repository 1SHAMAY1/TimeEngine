#pragma once

#include "SoundSequencer.hpp"

// ============================================================================
// SoundScoreAsset — First-Class Asset Type for Multi-Track Scores
// ============================================================================

TE_CLASS()
class SoundScoreAsset
{
public:
    GENERATED_BODY(SoundScoreAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "SoundScore";
        return s_Type;
    }
    const TEString &GetName() const { return m_Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Multi-Track Musical Score Asset (.teasset)";
        return s_Desc;
    }

    SoundScoreEngine &GetScoreEngine() { return m_ScoreEngine; }
    const SoundScoreEngine &GetScoreEngine() const { return m_ScoreEngine; }

    bool LoadFromFile(const TEString &path)
    {
        if (!m_ScoreEngine.LoadFromFile(path))
            return false;
        if (!m_ScoreEngine.Config.Name.IsEmpty())
            m_Name = m_ScoreEngine.Config.Name;
        return true;
    }

    bool SaveToFile(const TEString &path) const
    {
        return m_ScoreEngine.SaveToFile(path);
    }

    TEString m_Name = "NewSoundScore";

private:
    SoundScoreEngine m_ScoreEngine;
};
