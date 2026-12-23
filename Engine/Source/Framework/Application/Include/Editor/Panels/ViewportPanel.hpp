#pragma once
#include "Editor/Panels/IEditorPanel.hpp"
#include "Widgets/UICodeEdit.hpp"

class Scene;

class TE_API ViewportPanel : public IEditorPanel
{
public:
    ViewportPanel() : IEditorPanel("Viewport") { m_SceneScriptEditor.SetLanguage(ECodeLanguage::TScript); }
    TEString GetID() const override { return "Viewport"; }
    TEString GetTitle() const override { return "Viewport"; }
    bool IsWindowMenuExposed() const override { return false; }
    bool IsDefaultOpen() const override { return true; }
    EDockLocation GetDefaultDockLocation() const override { return EDockLocation::Center; }
    int GetDefaultDockPriority() const override { return 0; }
    void OnTimeGUIRender(TERef<EditorLayer> editor) override;
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor) override;

    bool IsScriptSplitViewOpen() const { return m_ScriptSplitViewOpen; }
    void SetScriptSplitViewOpen(bool open) { m_ScriptSplitViewOpen = open; }
    void ToggleScriptSplitView() { m_ScriptSplitViewOpen = !m_ScriptSplitViewOpen; }

    bool CaptureViewportToPNG(TERef<EditorLayer> editor, const TEString &outputPath) const;

private:
    bool m_ScriptSplitViewOpen = false;
    bool m_ScriptSourceInitialized = false;
    bool m_ScriptDirty = false;
    TEWeakRef<Scene> m_LastScriptScene;
    UICodeEdit m_SceneScriptEditor;
    TEString m_ScriptStatusMessage;
    TEVector4 m_ScriptStatusColor = TEVector4(0.6f, 0.7f, 0.8f, 1.0f);
};
