#pragma once
#include "Editor/ECS/EditorWorld.hpp"
#include "Widgets/UICodeEdit.hpp"

class Scene;

class TE_API ViewportPanel
{
public:
    ViewportPanel() { m_SceneScriptEditor.SetLanguage(ECodeLanguage::TScript); }
    TEString GetID() const { return "Viewport"; }
    TEString GetTitle() const { return "Viewport"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsWindowMenuExposed() const { return false; }
    bool IsDefaultOpen() const { return true; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::Center; }
    int GetDefaultDockPriority() const { return 0; }
    void OnTimeGUIRender(TERef<EditorLayer> editor);
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor);

    bool IsScriptSplitViewOpen() const { return m_ScriptSplitViewOpen; }
    void SetScriptSplitViewOpen(bool open) { m_ScriptSplitViewOpen = open; }
    void ToggleScriptSplitView() { m_ScriptSplitViewOpen = !m_ScriptSplitViewOpen; }

    static bool ReadViewportPixels(TERef<EditorLayer> editor, TEArray<uint8> &outRGBA, uint32_t &outWidth,
                                   uint32_t &outHeight);
    bool CaptureViewportToPNG(TERef<EditorLayer> editor, const TEString &outputPath) const;

private:
    bool m_Visible = true;
    bool m_ScriptSplitViewOpen = false;
    bool m_ScriptSourceInitialized = false;
    bool m_ScriptDirty = false;
    TEWeakRef<Scene> m_LastScriptScene;
    UICodeEdit m_SceneScriptEditor;
    TEString m_ScriptStatusMessage;
    TEVector4 m_ScriptStatusColor = TEVector4(0.6f, 0.7f, 0.8f, 1.0f);
};
