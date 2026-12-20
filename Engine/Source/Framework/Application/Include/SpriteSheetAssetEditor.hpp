#pragma once
#include "AssetEditor.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API SpriteSheetAssetEditor : public AssetEditor
{
public:
    virtual ~SpriteSheetAssetEditor() override = default;
    virtual TEString GetAssetType() const override { return "SpriteSheet"; }
    virtual TEString GetAssetExtension() const override { return ".tesheet"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tesheet", ".tespritesheet"}; }
    virtual TEString GetAssetCategory() const override { return "2D Art"; }
    virtual TEString GetAssetDescription() const override { return "SpriteSheet texture slicer and subframe grid tool"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "{\n  \"SpriteSheet\": {\n    \"Name\": \"" + name +
               "\",\n    \"Texture\": \"\",\n    \"Frames\": []\n  }\n}";
    }
    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    TEMap<TEString, float> m_TabZoom;
};
