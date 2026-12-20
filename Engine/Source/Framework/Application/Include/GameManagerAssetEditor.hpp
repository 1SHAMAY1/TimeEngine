#pragma once

#include "GameManagerAsset.hpp"
#include "DualViewAssetEditor.hpp"
#include "Editor/Panels/AssetComponentHierarchyPanel.hpp"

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
    virtual bool HasHierarchyPanel() const override { return true; }
    virtual void OnDrawHierarchyPanel(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;

private:
    struct GameManagerVar
    {
        TEString Name;
        TEString Type = "Float"; // Float, Int, Bool, String
        float FloatVal = 0.0f;
        int IntVal = 0;
        bool BoolVal = false;
        TEString StrVal;
    };

    void ParseVarsFromScript(const TEString &script);
    void SyncVarsToScript(EditorTab &tab);

    TEArray<GameManagerVar> m_Vars;
    TEString m_NewVarName = "NewVar";
    int m_NewVarTypeIdx = 0;
    TEString m_LastParsedScript;
    AssetComponentHierarchyPanel m_ECSHierarchyPanel;
};
