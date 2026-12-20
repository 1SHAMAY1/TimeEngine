#pragma once

#include "UIAsset.hpp"
#include "DualViewAssetEditor.hpp"
#include "Editor/Panels/AssetComponentHierarchyPanel.hpp"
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
    virtual TEString GetAssetDescription() const override { return "Visual UI Layout & MVVM Canvas Designer"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawViewport(EditorTab &tab, const TEVector2 &size) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;

private:
    void CollectPreviewNodes(const struct DSLBlock &block, int parentIndex);
    void RebuildPreviewTree();
    void DrawHierarchyNodeRecursive(int index, EditorTab &tab);
    void DrawSelectedWidgetDetails(EditorTab &tab);
    void DrawVariablesContainer(EditorTab &tab);
    void SyncNodesToScript(EditorTab &tab);
    void DrawWidgetDebugRecursive(TimeGUI::TimeGUIDrawList &dl, const TERef<UIWidget> &widget, const TEVector2 &origin);

    int m_SelectedNodeIndex = -1;
    bool m_FullViewPreview = false;
    bool m_DebugOverlay = false;
    bool m_IsDraggingPreviewNode = false;
    TEVector2 m_DragStartMouse = {0.0f, 0.0f};
    TEVector2 m_DragStartPos = {0.0f, 0.0f};
    TEVector2 m_LastPreviewOrigin = {0.0f, 0.0f};
    int m_LeftTab = 0; // 0 = Widget Details, 1 = ECS Components
    TEString m_PaletteFilter;
    TEString m_NewVarName = "NewVar";
    TEString m_NewVarType = "Float";
    TEString m_NewBindProp = "Text";
    TEString m_NewBindSource = "";
    TERef<UIAsset> m_WorkingAsset;
    TERef<UIWidget> m_PreviewRoot = nullptr;
    TEArray<UIWidgetNodeDef> m_PreviewNodes;
    TEMap<TEString, TERef<Texture>> m_TextureCache;
    AssetComponentHierarchyPanel m_ECSHierarchyPanel;
    TEString m_PreviewError;
};
