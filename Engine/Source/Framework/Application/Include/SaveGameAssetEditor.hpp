#pragma once

#include "SaveGame.hpp"
#include "DualViewAssetEditor.hpp"

class TE_API SaveGameAssetEditor : public DualViewAssetEditor
{
public:
    SaveGameAssetEditor();
    virtual ~SaveGameAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SaveGame"; }
    virtual TEString GetAssetExtension() const override { return ".tesave"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tesave"}; }
    virtual TEString GetAssetCategory() const override { return "Gameplay"; }
    virtual TEString GetAssetDescription() const override
    {
        return "SaveGame Asset: Configures persistent slot metadata, variables, and TScript save/load hooks.";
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

private:
    TEString m_NewVarKey = "NewKey";
    int m_SelectedTypeIdx = 0;
    TEString m_StatusMsg;
};
