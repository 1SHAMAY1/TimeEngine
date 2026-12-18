#pragma once

#include "StateTreeAsset.hpp"
#include "DualViewAssetEditor.hpp"

class TE_API StateTreeAssetEditor : public DualViewAssetEditor
{
public:
    StateTreeAssetEditor();
    virtual ~StateTreeAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "StateTreeAsset"; }
    virtual TEString GetAssetExtension() const override { return ".testatetree"; }
    virtual TEString GetAssetCategory() const override { return "AI"; }
    virtual TEString GetAssetDescription() const override { return "Hierarchical state machine decision tree"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "---BeginTScript---\n"
               "state_tree \"" + name + "\" {\n"
               "    state \"Idle\" {\n"
               "        on_enter() { Log(\"Entered Idle\"); }\n"
               "    }\n"
               "}\n"
               "---EndTScript---\n\n"
               "---BeginMetadata---\n"
               "Graph: " + name + "\n"
               "Node: 1|StateRootNode|Root|AI|60.0 120.0|180.0 100.0|0.2 0.8 0.4 1.0\n"
               "Node: 2|StateNode|Idle|AI|320.0 120.0|180.0 100.0|0.3 0.6 0.9 1.0\n"
               "Conn: 1|1|101|2|201\n"
               "---EndMetadata---\n";
    }

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;

private:
    TEString m_TreeName = "StateTree";
    TEArray<TEString> m_ParsedStates;
    int m_SelectedStateIndex = 0;
    TEString m_NewStateName;
};
