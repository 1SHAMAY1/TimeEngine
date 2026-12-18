#pragma once

#include "Asset/DialogueTreeAsset.hpp"
#include "DualViewAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/DialogueLiveSimulator.hpp"

class DialogueAssetEditor : public DualViewAssetEditor
{
public:
    DialogueAssetEditor();
    virtual ~DialogueAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "DialogueTree"; }
    virtual TEString GetAssetExtension() const override { return ".tedialogue"; }
    virtual TEString GetAssetCategory() const override { return "Narrative"; }
    virtual TEString GetAssetDescription() const override { return "Interactive narrative dialogue tree"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    DialogueLiveSimulator m_Simulator;
};
