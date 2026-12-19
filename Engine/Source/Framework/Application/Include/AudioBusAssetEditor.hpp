#pragma once

#include "Audio/AudioBusAsset.hpp"
#include "AssetEditor.hpp"

class TE_API AudioBusAssetEditor : public AssetEditor
{
public:
    AudioBusAssetEditor() = default;
    virtual ~AudioBusAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "AudioBus"; }
    virtual TEString GetAssetExtension() const override { return ".teaudiobus"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teaudiobus"}; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override
    {
        return "AudioBus Asset: Data-driven audio submix bus with volume/pitch, mute/solo, and ducking.";
    }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};
