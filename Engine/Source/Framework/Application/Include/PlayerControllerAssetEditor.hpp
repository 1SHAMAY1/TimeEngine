#pragma once

#include "PlayerControllerAsset.hpp"
#include "DualViewAssetEditor.hpp"
#include "Editor/Panels/AssetComponentHierarchyPanel.hpp"
#include "InputMappingContext.hpp"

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
        return "Player Controller Asset: Defines input routing, ControllableGameObject possession, and TScript action handling.";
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
    struct ControllerVar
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
    void RefreshCachedMappingContext(const TEString &path);

    TEArray<ControllerVar> m_Vars;
    TEString m_NewVarName = "NewVar";
    int m_NewVarTypeIdx = 0;
    TEString m_LastParsedScript;

    TEString m_CachedImcPath;
    TERef<InputMappingContext> m_CachedImc;
    AssetComponentHierarchyPanel m_ECSHierarchyPanel;
};
