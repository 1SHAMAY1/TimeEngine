#pragma once
#include "Editor/ECS/EditorWorld.hpp"

class TE_API EditorSettingsPanel
{
public:
    EditorSettingsPanel() = default;
    TEString GetID() const { return "EditorSettings"; }
    TEString GetTitle() const { return "Editor Settings"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsWindowMenuExposed() const { return true; }
    bool IsDefaultOpen() const { return false; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::RightBottom; }
    int GetDefaultDockPriority() const { return 20; }
    bool SelectPage(const TEString &pageIdOrName);
    void OnTimeGUIRender(TERef<EditorLayer> editor);

private:
    bool m_Visible = false;
    int32_t m_SelectedIdx = 0;
    TEString m_SearchQuery;
};

class TE_API ProjectSettingsPanel
{
public:
    ProjectSettingsPanel() = default;
    TEString GetID() const { return "ProjectSettings"; }
    TEString GetTitle() const { return "Project Settings"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsWindowMenuExposed() const { return true; }
    bool IsDefaultOpen() const { return false; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::RightBottom; }
    int GetDefaultDockPriority() const { return 30; }
    bool SelectPage(const TEString &pageIdOrName);
    void OnTimeGUIRender(TERef<EditorLayer> editor);

private:
    bool m_Visible = false;
    int32_t m_SelectedIdx = 0;
    TEString m_SearchQuery;
};
