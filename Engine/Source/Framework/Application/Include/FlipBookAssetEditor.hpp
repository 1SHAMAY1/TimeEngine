#pragma once
#include "DataAssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"
#include "FlipBookAnimation.hpp"
#include "SpriteSheet.hpp"

class TE_API FlipBookAssetEditor : public DataAssetEditor
{
public:
    FlipBookAssetEditor() = default;
    virtual ~FlipBookAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "FlipBookAnimation"; }
    virtual TEString GetAssetCategory() const override { return "2D Animation"; }
    virtual TEString GetAssetDescription() const override { return "Single-animation 2D FlipBook & Event Sequencer"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "FlipBook: " + name + "\nLoopMode: 0\nFPS: 12.0\nFrameCount: 0\n";
    }

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
    virtual bool DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const override;

private:
    struct FlipBookTabState
    {
        float PlaybackTime = 0.0f;
        bool IsPlaying = true;
        int32 SelectedFrameIndex = 0;
        bool AutoResolved = false;
        TEString AssetPath;
        TEString SelectedSheetPath;
        TERef<SpriteSheet> LoadedSheet;
        TERef<Texture> CachedPreviewTex;
        TEString CachedPreviewTexPath;
    };

    void LoadSpriteSheet(FlipBookTabState &state, const TEString &sheetPath);
    void AutoResolvePreview(FlipBookTabState &state, const FlipBookAnimation &flipbook);
    void DrawPlaybackViewport(FlipBookTabState &state, FlipBookAnimation &flipbook);
    void DrawEventSequencer(FlipBookTabState &state, FlipBookAnimation &flipbook, const TEString &assetPath);
    void DrawSpriteSheetPickerAndInspector(FlipBookTabState &state, FlipBookAnimation &flipbook,
                                           const TEString &assetPath);

    TEMap<TEString, FlipBookTabState> m_TabStates;
    struct FlipBookThumb
    {
        TERef<Texture> Tex;
        TEVector4 UV = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
    };
    mutable TEMap<TEString, FlipBookThumb> m_ThumbnailCache;
};
