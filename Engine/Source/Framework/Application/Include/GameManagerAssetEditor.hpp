#pragma once

#include "GameManagerAsset.hpp"
#include "DualViewAssetEditor.hpp"

class TE_API GameManagerAssetEditor : public DualViewAssetEditor
{
public:
    GameManagerAssetEditor();
    virtual ~GameManagerAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "GameManager"; }
    virtual TEString GetAssetExtension() const override { return ".tegamemanager"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tegamemanager"}; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Game Manager Asset: Defines gameplay rules, player spawning, and game flow graph.";
    }

    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual bool OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph) override;
    virtual bool OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph) override;
    virtual void OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
};
