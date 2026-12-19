#pragma once

#include "UIAsset.hpp"
#include "DualViewAssetEditor.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"

class TE_API UIAssetEditor : public DualViewAssetEditor
{
public:
    UIAssetEditor();
    virtual ~UIAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "UIAsset"; }
    virtual TEString GetAssetExtension() const override { return ".teui"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".teui", ".tecanvas"}; }
    virtual TEString GetAssetCategory() const override { return "UI"; }
    virtual TEString GetAssetDescription() const override { return "Visual UI Layout & Canvas Designer"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawViewport(EditorTab &tab, const TEVector2 &size) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;

private:
    void CollectPreviewNodes(const struct DSLBlock &block, int parentIndex);

    int m_SelectedNodeIndex = -1;
    TERef<UIWidget> m_PreviewRoot = nullptr;
    TEArray<UIWidgetNodeDef> m_PreviewNodes;
    TEMap<TEString, TERef<Texture>> m_TextureCache;
    TEString m_PreviewError;
};
