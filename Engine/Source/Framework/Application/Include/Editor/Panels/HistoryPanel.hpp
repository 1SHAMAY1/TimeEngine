#pragma once
#include "Editor/ECS/EditorWorld.hpp"

class TE_API HistoryPanel
{
public:
    HistoryPanel();
    ~HistoryPanel() = default;

    TEString GetID() const { return "ActionHistory"; }
    TEString GetTitle() const { return "Action History"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsDefaultOpen() const { return true; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::Bottom; }
    int GetDefaultDockPriority() const { return 30; }

    void OnTimeGUIRender(TERef<EditorLayer> editor);
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor);
    static float ComputeNextAutoScrollY(float currentScrollY, bool autoScroll, bool stateChanged);

private:
    bool m_Visible = true;
    bool m_AutoScroll = true;
    float m_ScrollY = 0.0f;
    size_t m_LastSeenCount = 0;
    size_t m_LastSeenCursor = 0;
};
