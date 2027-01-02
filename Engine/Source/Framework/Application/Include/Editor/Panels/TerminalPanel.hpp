#pragma once
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"

enum class ETerminalViewMode
{
    ConsoleLogs = 0,
    TerminalShell = 1
};

class TE_API TerminalPanel
{
public:
    TerminalPanel();
    TEString GetID() const { return "Terminal"; }
    TEString GetTitle() const { return "Console & Terminal"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    void SetViewMode(ETerminalViewMode mode) { m_ViewMode = mode; }
    ETerminalViewMode GetViewMode() const { return m_ViewMode; }
    bool IsDefaultOpen() const { return true; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::Bottom; }
    int GetDefaultDockPriority() const { return 20; }
    void OnAttach();
    void OnTimeGUIRender(TERef<EditorLayer> editor);
    static float ComputeNextAutoScrollY(float currentScrollY, bool autoScroll, bool shouldPin);

private:
    void ExecuteTerminalCommand(const TEString &commandLine, TERef<EditorLayer> editor);
    void ExecuteSystemCLI(const TEString &cmd);

    bool m_Visible = true;
    ETerminalViewMode m_ViewMode = ETerminalViewMode::ConsoleLogs;

    // Console Logs View State
    TEString m_LogFilter;
    int m_SeverityFilter = 0; // 0=All, 1=Info, 2=Warn, 3=Error, 4=Debug
    bool m_AutoScrollLogs = true;
    float m_LogsScrollY = 0.0f;
    size_t m_PreviousLogCount = 0;
    bool m_FirstLogsFrame = true;

    // Terminal Shell View State
    TEString m_InputBuffer;
    TEArray<TEString> m_History;
    TEArray<TEString> m_CommandHistory;
    int m_HistoryIndex = -1;
    bool m_AutoScrollShell = true;
    float m_ShellScrollY = 0.0f;
    size_t m_PreviousHistoryCount = 0;
    bool m_ScrollShellToBottom = false;
    bool m_ReclaimFocus = false;
    bool m_InputWasFocused = false;
};
