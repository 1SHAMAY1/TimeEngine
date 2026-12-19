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
    virtual void OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics) override;
    virtual void OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    struct ParsedChoice
    {
        TEString Text;
        TEString TargetNode;
    };

    struct ParsedDialogueNode
    {
        TEString ID;
        TEString Speaker;
        TEString Text;
        TEArray<ParsedChoice> Choices;
    };

    void ParseDialogueFromScript(const TEString &script);
    void SyncNodesToScript(EditorTab &tab);
    ParsedDialogueNode *FindNode(const TEString &id);

    DialogueLiveSimulator m_Simulator;
    TEArray<ParsedDialogueNode> m_Nodes;
    TEString m_ActiveNodeID = "Start";
    TEArray<TEString> m_History;
    TEString m_LastParsedScript;
};
