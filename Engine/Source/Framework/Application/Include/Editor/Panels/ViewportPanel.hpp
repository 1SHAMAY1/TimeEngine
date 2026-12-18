#pragma once
#include "Editor/Panels/IEditorPanel.hpp"

class TE_API ViewportPanel : public IEditorPanel
{
public:
    ViewportPanel() : IEditorPanel("Viewport") {}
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

private:
    bool m_ScriptSplitViewOpen = false;
};
