#pragma once

#include "DualViewAssetEditor.hpp"

class TE_API TScriptAssetEditor : public DualViewAssetEditor
{
public:
    TScriptAssetEditor();
    virtual ~TScriptAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "TScript"; }
    virtual TEString GetAssetExtension() const override { return ".tscript"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tscript"}; }
    virtual TEString GetAssetCategory() const override { return "Scripting"; }
    virtual TEString GetAssetDescription() const override { return "TimeEngine script component with live validation"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "---BeginTScript---\n"
               "class " + name + " : TComponent\n\n"
               "    on_ready() {\n"
               "        TE_CORE_INFO(\"" + name + " initialized.\")\n"
               "    }\n\n"
               "    on_update(float dt) {\n"
               "    }\n"
               "---EndTScript---\n\n"
               "---BeginMetadata---\n"
               "AssetType: TScript\n"
               "Node: 1|EventNode|OnReady|Scripting|80.0 120.0|180.0 100.0|0.2 0.8 0.4 1.0\n"
               "OutPin: 101|Exec\n"
               "Node: 2|CallFunctionNode|LogMessage|Scripting|340.0 120.0|200.0 100.0|0.3 0.6 0.9 1.0\n"
               "InPin: 201|Exec\n"
               "Conn: 1|1|101|2|201\n"
               "---EndMetadata---\n";
    }

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics) override;

private:
    TEString m_FilterBuffer;
    bool m_ShowAPIBrowser = true;
    TEString m_LastValidatedScript;
    TEArray<CodeDiagnostic> m_LastCachedDiagnostics;
};
