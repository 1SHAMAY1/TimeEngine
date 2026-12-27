#pragma once
#include "DataAssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API SpriteSheetAssetEditor : public DataAssetEditor
{
public:
    virtual ~SpriteSheetAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "SpriteSheet"; }
    virtual TEString GetAssetCategory() const override { return "2D Art"; }
    virtual TEString GetAssetDescription() const override
    {
        return "SpriteSheet texture slicer and subframe grid tool";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "SpriteSheet: " + name + "\nTexture: \nFrameCount: 0\n";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
    virtual bool DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const override;
    virtual void OnContentBrowserContextMenu(const TEString &assetPath) override;

private:
    struct SheetThumb
    {
        TERef<class Texture> Tex;
        TEVector4 UV = TEVector4(0.0f, 0.0f, 1.0f, 1.0f);
    };
    TEMap<TEString, float> m_TabZoom;
    mutable TEMap<TEString, SheetThumb> m_ThumbnailCache;
};
