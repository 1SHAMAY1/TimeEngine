#pragma once

#include "PlayerControllerAsset.hpp"
#include "DualViewAssetEditor.hpp"

class TE_API PlayerControllerAssetEditor : public DualViewAssetEditor
{
public:
    PlayerControllerAssetEditor();
    virtual ~PlayerControllerAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "PlayerController"; }
    virtual TEString GetAssetExtension() const override { return ".tecontroller"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tecontroller"}; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Player Controller Asset: Defines input routing, action evaluation, and event binding graph.";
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
