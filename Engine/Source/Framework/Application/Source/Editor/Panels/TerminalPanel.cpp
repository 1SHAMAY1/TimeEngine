#include "PreRequisites.h"
#include "Editor/Panels/TerminalPanel.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "CLI/CLIRegistry.hpp"
#include "TimeGUIScopes.hpp"
#include "Plugin/PluginManager.hpp"
#include "Scene.hpp"
#include "Layers/EditorLayer.hpp"
#include "KeyCodes.hpp"
#include "TimeGUI.hpp"
#include "Utils/PlatformUtils.hpp"
#include <cstdio>

#ifdef TE_PLATFORM_WINDOWS
#define TE_POPEN _popen
#define TE_PCLOSE _pclose
#else
#define TE_POPEN popen
#define TE_PCLOSE pclose
#endif

TerminalPanel::TerminalPanel()
{
    m_Visible = true;
    m_InputBuffer.Reserve(512);

    // Initial greeting in Terminal Shell (loaded from Engine/EngineInfo.teinfo)
    TEString engineName = "TimeEngine";
    TEString verMajor;
    TEString verMinor;
    TEString verPatch;
    TEString verStage;
    const TEString engineInfoPath = PlatformUtils::GetEngineRootDirectory() / "Engine/EngineInfo.teinfo";
    if (TEFileSystem::Exists(engineInfoPath))
    {
        TEFileSystem::ForEachLine(engineInfoPath,
                                  [&](const TEString &line) -> bool
                                  {
                                      const TEString t = line.Trim();
                                      if (t.StartsWith("Name:"))
                                          engineName = t.Mid(5).Trim();
                                      else if (t.StartsWith("VersionMajor:"))
                                          verMajor = t.Mid(13).Trim();
                                      else if (t.StartsWith("VersionMinor:"))
                                          verMinor = t.Mid(13).Trim();
                                      else if (t.StartsWith("VersionPatch:"))
                                          verPatch = t.Mid(13).Trim();
                                      else if (t.StartsWith("Stage:"))
                                          verStage = t.Mid(6).Trim();
                                      return true;
                                  });
    }
    TEString engineVersion = "unknown";
    if (!verMajor.IsEmpty() && !verMinor.IsEmpty() && !verPatch.IsEmpty())
    {
        engineVersion = verMajor + "." + verMinor + "." + verPatch;
        if (!verStage.IsEmpty() && !verStage.Equals("release", ESearchCase::IgnoreCase))
            engineVersion += "-" + verStage;
    }
    m_History.Add(engineName + " Developer Terminal [Version " + engineVersion + "]");
    m_History.Add(
        "Type 'help' for engine commands or run any system CLI / shell command (e.g. dir, git status, cmake).");
    m_History.Add("");
}

void TerminalPanel::OnAttach() {}

float TerminalPanel::ComputeNextAutoScrollY(float currentScrollY, bool autoScroll, bool shouldPin)
{
    return (autoScroll && shouldPin) ? 1000000.0f : currentScrollY;
}

void TerminalPanel::ExecuteSystemCLI(const TEString &cmd)
{
    TEString fullCmd = cmd + " 2>&1";
    FILE *pipe = TE_POPEN(fullCmd.c_str(), "r");
    if (!pipe)
    {
        m_History.Add("[Shell Error] Failed to execute process: " + cmd);
        return;
    }

    TEArray<uint8_t> lineBuffer;
    lineBuffer.Resize(512);
    bool hasOutput = false;

    while (fgets(reinterpret_cast<char *>(lineBuffer.Data()), static_cast<int>(lineBuffer.Num()), pipe) != nullptr)
    {
        TEString line = reinterpret_cast<const char *>(lineBuffer.Data());
        while (!line.IsEmpty() && (line.EndsWith("\n") || line.EndsWith("\r")))
        {
            line = line.Left(line.Length() - 1);
        }
        m_History.Add(line);
        hasOutput = true;
    }
    TE_PCLOSE(pipe);

    if (!hasOutput)
    {
        m_History.Add("[Process finished with code 0]");
    }
}

void TerminalPanel::ExecuteTerminalCommand(const TEString &commandLine, TERef<EditorLayer> editor)
{
    TEString trimmed = commandLine.Trim();
    if (trimmed.IsEmpty())
        return;

    // Record in terminal history
    m_History.Add(TEString("> ") + trimmed);
    m_CommandHistory.Add(trimmed);
    m_HistoryIndex = -1;
    m_ScrollShellToBottom = true;

    TEString lowerCmd = trimmed.ToLower();

    // ── Built-in Engine Commands ──────────────────────────────────────────────
    if (lowerCmd == "help")
    {
        m_History.Add("------------------------------------------------------------------");
        m_History.Add("TimeEngine Interactive Command Center:");
        m_History.Add("  help              - Display this list of engine commands");
        m_History.Add("  clear / cls       - Clear terminal shell output buffer");
        m_History.Add("  stats / fps       - Display realtime FPS, delta time, and performance");
        m_History.Add("  scene             - Display active scene name and entity count");
        m_History.Add("  plugins           - List all discovered and active engine plugins");
        m_History.Add("  reload            - Reload current active scene from disk");

        const uint32 editorMask = TECast<uint32>(ECLITargetApp::Editor) | TECast<uint32>(ECLITargetApp::Runtime);
        TEArray<const CLICommandDescriptor *> registeredCmds = CLIRegistry::Get().GetCommands(editorMask);
        if (!registeredCmds.IsEmpty())
        {
            m_History.Add("Modular Registered Engine Commands (CLIRegistry):");
            for (size_t i = 0; i < registeredCmds.Num(); ++i)
            {
                const CLICommandDescriptor *cmd = registeredCmds[i];
                m_History.Add("  " + cmd->Name + " [" + cmd->Category + "] - " + cmd->Summary);
            }
        }

        m_History.Add("  [CLI Commands]    - Execute any OS shell command (e.g. dir, git status, python)");
        m_History.Add("------------------------------------------------------------------");
    }
    else if (lowerCmd == "clear" || lowerCmd == "cls")
    {
        m_History.Clear();
    }
    else if (lowerCmd == "stats" || lowerCmd == "fps")
    {
        float dt = TimeGUI::GetDeltaTime();
        float fps = dt > 0.0f ? (1.0f / dt) : 60.0f;
        float ms = dt * 1000.0f;
        m_History.Add(TEString("Performance: ") + TEString::FromFloat(fps, 1) + " FPS (" + TEString::FromFloat(ms, 2) +
                      " ms/frame)");
        if (editor && editor->GetActiveScene())
        {
            m_History.Add(TEString("Active Entities: ") +
                          TEString::FromInt((int)editor->GetActiveScene()->GetEntityManager().GetAliveCount()));
        }
    }
    else if (lowerCmd == "scene")
    {
        if (editor && editor->GetActiveScene())
        {
            m_History.Add("Active Scene: " + editor->GetActiveScene()->GetName());
            m_History.Add("Total Entities: " +
                          TEString::FromInt((int)editor->GetActiveScene()->GetEntityManager().GetAliveCount()));
        }
        else
        {
            m_History.Add("No active scene loaded.");
        }
    }
    else if (lowerCmd == "plugins")
    {
        const auto &plugins = PluginManager::GetDiscoveredPlugins();
        m_History.Add("Discovered Engine Plugins (" + TEString::FromInt((int)plugins.size()) + "):");
        for (const auto &p : plugins)
        {
            TEString status = p.Enabled ? "[ENABLED] " : "[DISABLED]";
            m_History.Add("  " + status + " " + p.Name + " (v" + p.Version + ") - " + p.Description);
        }
    }
    else if (lowerCmd == "reload")
    {
        m_History.Add("Reloading active scene...");
        if (editor && editor->GetActiveScene())
        {
            TE_CORE_INFO("Reloading active scene via Terminal command.");
        }
    }
    else
    {
        // Check modular CLIRegistry commands before falling back to OS shell
        TEArray<TEString> tokens = CLIRegistry::TokenizeCommandLine(trimmed);
        const uint32 editorMask = TECast<uint32>(ECLITargetApp::Editor) | TECast<uint32>(ECLITargetApp::Runtime);
        if (!tokens.IsEmpty())
        {
            const CLICommandDescriptor *registered = CLIRegistry::Get().FindCommand(tokens[0].ToLower());
            if (registered && (registered->TargetMask & editorMask) != 0)
            {
                TEArray<TEString> captured;
                CLIRegistry::Get().DispatchLine(trimmed, editorMask, &captured);
                for (size_t i = 0; i < captured.Num(); ++i)
                    m_History.Add(captured[i]);
                return;
            }
        }

        // Execute through native system CLI shell runner
        ExecuteSystemCLI(trimmed);
    }
}

void TerminalPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    WindowConfig wcfg;
    wcfg.Open = &m_Visible;
    wcfg.Pos = TEVector2(0.0f, 0.0f);
    wcfg.Size = TEVector2(700.0f, 320.0f);
    ScopedWindow win{GetTitle(), wcfg};
    if (!win)
        return;

    const UITheme theme = TimeGUI::GetTheme();

    // Top Submode View Switcher Bar
    if (ScopedRow switcher{6.0f})
    {
        ButtonConfig logsBtn;
        logsBtn.Width = UIDimension::Px(120.0f);
        logsBtn.Height = UIDimension::Px(26.0f);
        logsBtn.Primary = (m_ViewMode == ETerminalViewMode::ConsoleLogs);
        if (TimeGUI::Button("Console Logs", logsBtn))
            m_ViewMode = ETerminalViewMode::ConsoleLogs;

        ButtonConfig shellBtn;
        shellBtn.Width = UIDimension::Px(120.0f);
        shellBtn.Height = UIDimension::Px(26.0f);
        shellBtn.Primary = (m_ViewMode == ETerminalViewMode::TerminalShell);
        if (TimeGUI::Button("Terminal Shell", shellBtn))
        {
            m_ViewMode = ETerminalViewMode::TerminalShell;
            m_ReclaimFocus = true;
        }

        TimeGUI::Spacer(TEVector2(12.0f, 0.0f));

        if (m_ViewMode == ETerminalViewMode::ConsoleLogs)
        {
            TimeGUI::Checkbox("Auto-Scroll", &m_AutoScrollLogs);
            if (TimeGUI::Button("Clear Logs", TEVector2(85.0f, 24.0f)))
            {
                Log::ClearMessageBuffer();
                m_LogsScrollY = 0.0f;
                m_PreviousLogCount = 0;
            }
            TimeGUI::InputText("##LogFilter", m_LogFilter, "Filter logs...");
        }
        else
        {
            TimeGUI::Checkbox("Auto-Scroll", &m_AutoScrollShell);
            if (TimeGUI::Button("Clear Output", TEVector2(95.0f, 24.0f)))
            {
                m_History.Clear();
                m_ShellScrollY = 0.0f;
                m_PreviousHistoryCount = 0;
            }
        }
    }

    TimeGUI::Separator();

    // 1. FULL-PANEL VIEW: Console Logs
    if (m_ViewMode == ETerminalViewMode::ConsoleLogs)
    {
        auto messages = Log::GetMessageBuffer();
        const bool shouldPinLogs = m_FirstLogsFrame || (messages.Size() > m_PreviousLogCount);
        m_LogsScrollY = ComputeNextAutoScrollY(m_LogsScrollY, m_AutoScrollLogs, shouldPinLogs);
        m_FirstLogsFrame = false;
        m_PreviousLogCount = messages.Size();

        if (TimeGUI::BeginScrollView("##ConsoleLogsScrollArea", UIDimension::Grow(), UIDimension::Grow(),
                                     &m_LogsScrollY))
        {
            for (const auto &msg : messages)
            {
                if (!m_LogFilter.IsEmpty())
                {
                    if (!msg.Message.Contains(m_LogFilter, ESearchCase::IgnoreCase) &&
                        !msg.Category.Contains(m_LogFilter, ESearchCase::IgnoreCase) &&
                        !msg.Level.Contains(m_LogFilter, ESearchCase::IgnoreCase))
                    {
                        continue;
                    }
                }

                const TEVector4 logCol = Log::GetLogColor(msg.Category, msg.Level);
                TimeGUI::TextColored(TEColor(logCol.x, logCol.y, logCol.z, logCol.w),
                                     "[" + msg.Timestamp + "] [" + msg.Category + "] [" + msg.Level + "] " +
                                         msg.Message);
            }
            TimeGUI::EndScrollView();
        }
    }
    // 2. FULL-PANEL VIEW: Interactive Terminal Shell
    else
    {
        const float footerHeight = 46.0f;
        const TEVector2 avail = TimeGUI::GetAvailableRegion();
        const bool shellGrew = (m_History.Num() > m_PreviousHistoryCount);
        if (m_ScrollShellToBottom)
            m_ShellScrollY = 1000000.0f;
        else
            m_ShellScrollY = ComputeNextAutoScrollY(m_ShellScrollY, m_AutoScrollShell, shellGrew);
        m_ScrollShellToBottom = false;
        m_PreviousHistoryCount = m_History.Num();

        if (TimeGUI::BeginScrollView("##TerminalShellScrollArea", UIDimension::Grow(),
                                     UIDimension::Px(Max(80.0f, avail.y - footerHeight)), &m_ShellScrollY))
        {
            for (const auto &line : m_History)
            {
                if (line.StartsWith("> "))
                {
                    if (ScopedRow cmdRow{4.0f, 16.0f, UIAlign::Center})
                    {
                        TimeGUI::Spacer(TEVector2(12.0f, 12.0f));
                        const TEVector4 r = TimeGUI::GetItemRect();
                        if (r.z > 0.0f && r.w > 0.0f)
                        {
                            const TEColor c = theme.Accent;
                            const uint32_t col = (TECast<uint32_t>(Clamp(c.r, 0.0f, 1.0f) * 255.0f) << 0) |
                                                 (TECast<uint32_t>(Clamp(c.g, 0.0f, 1.0f) * 255.0f) << 8) |
                                                 (TECast<uint32_t>(Clamp(c.b, 0.0f, 1.0f) * 255.0f) << 16) |
                                                 (255u << 24);
                            UIIconAtlas::Get().DrawIcon(TimeGUI::GetDrawList(), "UI/RightArrowIcon",
                                                        TEVector2(r.x, r.y), TEVector2(r.x + 12.0f, r.y + 12.0f), col);
                        }
                        TimeGUI::TextColored(theme.Accent, line.Mid(2));
                    }
                }
                else if (line.StartsWith("[Error") || line.StartsWith("[Shell Error") || line.StartsWith("Error"))
                    TimeGUI::TextColored(theme.Error, line);
                else if (line.StartsWith("---") || line.StartsWith("==="))
                    TimeGUI::TextColored(theme.TextMuted, line);
                else
                    TimeGUI::Text(line);
            }
            TimeGUI::EndScrollView();
        }

        TimeGUI::Separator();

        bool executeSubmitted = false;
        const float rowGap = 6.0f;
        const float execBtnW = 84.0f;
        const float promptW = 14.0f;
        const float inputW = Max(80.0f, TimeGUI::GetAvailableRegion().x - promptW - execBtnW - rowGap * 2.0f - 4.0f);
        if (ScopedRow promptRow{rowGap})
        {
            TimeGUI::Spacer(TEVector2(promptW, 20.0f));
            const TEVector4 pRect = TimeGUI::GetItemRect();
            if (pRect.z > 0.0f && pRect.w > 0.0f)
            {
                const TEColor c = theme.Accent;
                const uint32_t col = (TECast<uint32_t>(Clamp(c.r, 0.0f, 1.0f) * 255.0f) << 0) |
                                     (TECast<uint32_t>(Clamp(c.g, 0.0f, 1.0f) * 255.0f) << 8) |
                                     (TECast<uint32_t>(Clamp(c.b, 0.0f, 1.0f) * 255.0f) << 16) | (255u << 24);
                const float cy = pRect.y + pRect.w * 0.5f;
                UIIconAtlas::Get().DrawIcon(TimeGUI::GetDrawList(), "UI/RightArrowIcon",
                                            TEVector2(pRect.x + 1.0f, cy - 6.0f), TEVector2(pRect.x + 13.0f, cy + 6.0f),
                                            col);
            }
            if (m_ReclaimFocus)
            {
                TimeGUI::SetKeyboardFocusHere(0);
                m_ReclaimFocus = false;
            }
            TimeGUI::InputTextWithHint("##TerminalInputLine", "Enter engine or system CLI command...", m_InputBuffer,
                                       UIDimension::Px(inputW));
            const bool enterPressed =
                TimeGUI::WasKeyPressedThisFrame(Key::Enter) || TimeGUI::WasKeyPressedThisFrame(Key::KPEnter);
            if (!TimeGUI::IsAnyModalOrPopupOpen() && m_InputWasFocused && enterPressed)
                executeSubmitted = true;
            m_InputWasFocused = TimeGUI::IsItemFocused();
            if (TimeGUI::Button("Execute", TEVector2(execBtnW, 26.0f)))
                executeSubmitted = true;
        }

        if (executeSubmitted && !m_InputBuffer.IsEmpty())
        {
            ExecuteTerminalCommand(m_InputBuffer, editor);
            m_InputBuffer.Clear();
            m_ReclaimFocus = true;
        }
    }
}

static EditorPanelComponent BuildTerminalPanelDesc()
{
    auto panel = CreateRef<TerminalPanel>();
    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = true;
    desc.ManagesOwnWindow = true;
    desc.OnAttachFn = [panel]() { panel->OnAttach(); };
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.EnumerateSubStatesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> states;
        states.Add("ConsoleLogs");
        states.Add("TerminalShell");
        return states;
    };
    desc.SetSubStateFn = [panel](const TEString &subState) -> bool
    {
        if (subState.Equals("ConsoleLogs", ESearchCase::IgnoreCase) || subState.Equals("Logs", ESearchCase::IgnoreCase))
        {
            panel->SetViewMode(ETerminalViewMode::ConsoleLogs);
            return true;
        }
        if (subState.Equals("TerminalShell", ESearchCase::IgnoreCase) ||
            subState.Equals("Shell", ESearchCase::IgnoreCase))
        {
            panel->SetViewMode(ETerminalViewMode::TerminalShell);
            return true;
        }
        return false;
    };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(TerminalPanel, BuildTerminalPanelDesc);
