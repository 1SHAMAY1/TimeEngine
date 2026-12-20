#pragma once

#include "AssetEditor.hpp"
#include "EngineTypes/TEString.hpp"

class TE_API AudioAssetEditor : public AssetEditor
{
public:
    AudioAssetEditor() = default;
    virtual ~AudioAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "Audio"; }
    virtual TEString GetAssetExtension() const override { return ".teaudio"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teaudio"}; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override { return "Audio Sound Cue & Clip Playback Asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual TEArray<TEString> GetSupportedImportExtensions() const override { return {".wav", ".mp3", ".ogg", ".flac"}; }
    virtual bool CanImportExtension(const TEString &sourceExt) const override
    {
        return sourceExt.Equals(".wav", ESearchCase::IgnoreCase) || sourceExt.Equals(".mp3", ESearchCase::IgnoreCase) ||
               sourceExt.Equals(".ogg", ESearchCase::IgnoreCase) || sourceExt.Equals(".flac", ESearchCase::IgnoreCase);
    }
    virtual TEString GetImportTargetExtension(const TEString &sourceExt) const override { return ".teaudio"; }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    void LoadFromFileIfNeeded(const TEString &assetPath);

    TEString m_LoadedPath;
    TEString m_ClipPath = "Resources/Audio/SampleTone.wav";
    TEString m_LastPlayError;
    uint64_t m_ActivePreviewClip = 0;
    float m_ClipVolume = 1.0f;
    float m_ClipPitch = 1.0f;
    bool m_ClipLoop = false;
    bool m_IsSpatial = false;
};
