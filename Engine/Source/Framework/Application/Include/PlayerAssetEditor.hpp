#pragma once

#include "PlayerAsset.hpp"
#include "DualViewAssetEditor.hpp"
#include "Editor/Panels/AssetComponentHierarchyPanel.hpp"
#include "Texture.hpp"

class TE_API PlayerAssetEditor : public DualViewAssetEditor
{
public:
    PlayerAssetEditor();
    virtual ~PlayerAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "Player"; }
    virtual TEString GetAssetExtension() const override { return ".teplayer"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teplayer"}; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Player Asset: Defines player appearance, physics attributes, and movement characteristics.";
    }

    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual bool OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph) override;
    virtual bool OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph) override;
    virtual void OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript) override;
    virtual void OnDrawViewport(EditorTab &tab, const TEVector2 &size) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual bool HasHierarchyPanel() const override { return true; }
    virtual void OnDrawHierarchyPanel(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;

private:
    TEString m_CachedSpritePath;
    TERef<Texture2D> m_CachedSpriteTex;
    TEVector2 m_CachedUVMin = TEVector2(0.0f, 0.0f);
    TEVector2 m_CachedUVMax = TEVector2(1.0f, 1.0f);
    TERef<class FlipBookAnimation> m_CachedFlipBook;
    TEString m_CachedFlipBookTexPath;
    float m_PreviewAnimTime = 0.0f;
    int m_AppearanceKindIdx = 0; // 0=Sprite, 1=Texture, 2=FlipBook, 3=SpriteSheet
    TEString m_LastAppearanceSyncPath;
    AssetComponentHierarchyPanel m_ECSHierarchyPanel;
};
