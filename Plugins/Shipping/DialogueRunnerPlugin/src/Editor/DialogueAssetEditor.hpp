#pragma once

#include "Core/DialogueAsset.hpp"
#include "Core/DialogueFSMRunner.hpp"
#include "DataAssetEditor.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"

// DataAssetEditor subclass for Dialogue (.teasset, Type: Dialogue).
// Renders a 3x2 multi-pane layout using TimeGUI:
//   Left:   Variables Container
//   Middle: State Manager (Up) / Output Log (Down)
//   Right:  Preview Simulator (Up) / Dialogue Inspector (Down)
class DialogueAssetEditor : public DataAssetEditor
{
public:
    DialogueAssetEditor() = default;
    ~DialogueAssetEditor() override = default;

    TEString GetAssetType() const override { return "Dialogue"; }
    TEString GetAssetCategory() const override { return "Narrative"; }
    TEString GetAssetDescription() const override
    {
        return "Lightweight multi-author FSM dialogue asset with branching, input mapping, and TScript hooks.";
    }

    TEString CreateDefaultTemplate(const TEString &name) const override
    {
        return "Dialogue: " + name + "\nType: Dialogue\nEntryStateID: 1\nAuthorCount: 1\n"
               "Author: 1|Speaker|NPC|4283736319\nStateCount: 1\n"
               "State: 1|1|Hello!||\n";
    }

    void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
    bool SaveTab(EditorTab &tab) override;

protected:
    bool HasCustomPanel() const override { return true; }
    void OnDrawCustomPanel(EditorTab &tab) override;
    bool HasPreview() const override { return false; }

private:
    struct DialogueVariableEntry
    {
        TEString Name;
        TEString TypeName = "float";
    };

    TERef<DialogueAsset> GetOrCreateAsset(EditorTab &tab);
    void DrawVariablesPanel(EditorTab &tab, DialogueAsset &asset);
    void DrawStateManagerPanel(EditorTab &tab, DialogueAsset &asset);
    void DrawOutputLogPanel();
    void DrawPreviewPanel(TERef<DialogueAsset> asset);
    void DrawInspectorPanel(EditorTab &tab, DialogueAsset &asset);
    void AppendLog(const TEString &message);

    TEMap<TEString, TERef<DialogueAsset>> m_Assets;

    // Editor state
    uint64_t m_SelectedAuthorID = 0;
    uint64_t m_SelectedStateID = 0;
    TEString m_NewVarName = "NewParam";
    int32_t m_NewVarTypeIdx = 0;
    TEArray<DialogueVariableEntry> m_Variables;

    // Isolated editor-only preview runner (decoupled from gameplay).
    DialogueFSMRunner m_PreviewRunner;
    TEArray<TEString> m_OutputLog;
};
