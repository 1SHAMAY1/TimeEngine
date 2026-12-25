#pragma once

#include "Core/DialogueAsset.hpp"
#include "Core/DialogueFSMRunner.hpp"
#include "DualViewAssetEditor.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"

// Reflection-driven AssetEditor for Dialogue (.teasset, Type: Dialogue).
// Matches PlayerAssetEditor: inherits DualViewAssetEditor so TE_PROPERTY fields
// are drawn automatically by the engine reflection inspector (no hardcoded UI).
class TE_API DialogueAssetEditor : public DualViewAssetEditor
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

protected:
    TEString GetReflectedClassName() const override { return "DialogueAsset"; }
    TEString GetDefaultParentClassName() const override { return "DialogueAsset"; }
    Asset *GetClassDefaultsAsset(EditorTab &tab) override;
    bool UsesMultiPaneLayout() const override { return true; }
    bool UsesECSTree() const override { return false; }
    bool HasPreview() const override { return true; }
    bool AllowClassDeclInCode() const override { return false; }
    bool AllowTopLevelVarInCode() const override { return false; }

    bool LoadSource(EditorTab &tab, TEString &outSource) override;
    bool SaveSource(EditorTab &tab, const TEString &source) override;
    void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;

private:
    TERef<DialogueAsset> GetOrCreateAsset(EditorTab &tab);

    TEMap<TEString, TERef<DialogueAsset>> m_Assets;

    // Isolated editor-only preview runner (decoupled from gameplay).
    DialogueFSMRunner m_PreviewRunner;
    TEArray<TEString> m_PreviewLog;
};
