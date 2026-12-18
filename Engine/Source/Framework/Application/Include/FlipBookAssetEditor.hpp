#pragma once
#include "AssetEditor.hpp"
#include "FlipBookAnimation.hpp"

class TE_API FlipBookAssetEditor : public AssetEditor
{
public:
    FlipBookAssetEditor() = default;
    virtual ~FlipBookAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "FlipBookAnimation"; }
    virtual TEString GetAssetExtension() const override { return ".teflipbook"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teflipbook"}; }
    virtual TEString GetAssetCategory() const override { return "2D Animation"; }
    virtual TEString GetAssetDescription() const override { return "2D FlipBook Animation & Frame Timeline Editor"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "{\n  \"FlipBookAnimation\": {\n    \"Name\": \"" + name + "\",\n    \"LoopMode\": 0,\n    \"FPS\": 12.0,\n    \"Frames\": []\n  }\n}";
    }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    void DrawPlaybackViewport(FlipBookAnimation &flipbook);
    void DrawFrameTimelineAndProperties(FlipBookAnimation &flipbook, const TEString &assetPath);

    float m_PlaybackTime = 0.0f;
    bool m_IsPlaying = true;
    int32 m_SelectedFrameIndex = 0;
    TEString m_SelectedTexturePath = "";
};
