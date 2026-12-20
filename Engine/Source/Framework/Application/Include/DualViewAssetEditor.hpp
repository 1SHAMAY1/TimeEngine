#pragma once

#include "AssetEditor.hpp"
#include "Editor/Graph/NodeCanvas.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "TimeGUI.hpp"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Utils/TEFileSystem.hpp"

enum class DualEditorViewMode
{
    Split = 0,   // Side-by-Side: Code on Left, Graph on Center/Right, VarEdit on Right
    CodeOnly,    // Fullscreen TScript Editor
    GraphOnly,   // Fullscreen Visual Node Graph Canvas
    ViewportOnly // Fullscreen Live Preview Viewport
};

class TE_API DualViewAssetEditor : public AssetEditor
{
public:
    DualViewAssetEditor(bool hasViewport = false);
    virtual ~DualViewAssetEditor() override = default;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;

protected:
    virtual void OnDrawToolbar(EditorTab &tab);
    virtual void OnDrawViewport(const TEVector2 &size) {}
    virtual void OnDrawViewport(EditorTab &tab, const TEVector2 &size) { OnDrawViewport(size); }
    virtual void OnDrawVarEdit(EditorTab &tab) {}
    virtual bool HasHierarchyPanel() const { return false; }
    virtual void OnDrawHierarchyPanel(EditorTab &tab) {}
    virtual void OnDrawCustomNodeBody(const TERef<GraphNode> &node) {}

    virtual void OnGraphToScript(Graph &graph, TEString &outScript) {}
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) { return true; }
    virtual void OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics);
    virtual bool OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph);
    virtual bool OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph);
    virtual void OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript) {}

    virtual bool LoadTwoSectionAsset(const TEString &filepath, TEString &outScript, Graph &outGraph);
    virtual bool SaveTwoSectionAsset(const TEString &filepath, const TEString &inScript, const Graph &inGraph);

    UICodeEdit m_CodeEditor;
    NodeCanvas m_Canvas;
    Graph m_WorkingGraph;

    bool m_HasViewport = false;
    bool m_AllowGraphView = false;
    DualEditorViewMode m_ViewMode = DualEditorViewMode::CodeOnly;
    float m_CodeSplitRatio = 0.38f;
    float m_ViewportSplitRatio = 0.30f;

    void ValidateAndSyncScript(const TEString &assetPath, const TEString &script, EditorTab *tab);

    bool m_ScriptIsDirty = false;
    bool m_GraphIsDirty = false;
    bool m_IsRecovering = false;
    bool m_IsSyncing = false;
    TEString m_CompileError;
    TEString m_LastLoadedPath;
    TEMap<TEString, TEString> m_TabScripts;
};
