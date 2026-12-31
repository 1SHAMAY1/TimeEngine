#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Log.h"
#include "Layers/EditorLayer.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "Project/Project.hpp"
#include "SceneSerializer.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"
#include "Utils/TEFileSystem.hpp"
#include "AssetEditorRegistry.hpp"

// =============================================================================
// Decentralized Simulation, PlaySettings & SceneScript Toolbar Commands
// =============================================================================

static void TriggerPlayOrRestart(TERef<EditorLayer> editor)
{
    TE_CORE_INFO("[Toolbar] Play/Restart button clicked!");
    if (!editor)
        return;

    if (editor->GetSceneState() != EditorLayer::SceneState::Edit || MultiplayerPIELauncher::Get().IsSessionActive())
    {
        TE_CORE_INFO("[Toolbar] Restarting simulation...");
        MultiplayerPIELauncher::Get().StopSession();
        editor->OnSceneStop();
    }

    auto &launcher = MultiplayerPIELauncher::Get();
    auto &settings = launcher.GetSettings();

    if (settings.ExecutionMode == EPlayExecutionMode::StandaloneGame || settings.NetMode != EPIENetMode::Standalone)
    {
        TEString projPath = "";
        if (Project::GetActive())
        {
            TEString projDir = Project::GetProjectDirectory();
            TEString projName = Project::GetActiveConfig().Name;
            projPath = projDir / (projName + ".teproj");
        }

        TEString tempDir = TEFileSystem::GetTempDirectory() / "TimeEngine";
        if (!TEFileSystem::Exists(tempDir))
            TEFileSystem::CreateDirectories(tempDir);

        TEString scenePath = tempDir / "PIE_TempScene.teasset";
        if (editor->GetActiveScene())
        {
            SceneSerializer serializer(editor->GetActiveScene());
            serializer.Serialize(scenePath);
        }

        launcher.LaunchMultiplayerSession(settings, projPath, scenePath);
    }
    else if (settings.ExecutionMode == EPlayExecutionMode::Simulate)
    {
        editor->OnSceneSimulate();
    }
    else
    {
        editor->OnScenePlay();
    }
}

static void TriggerPauseToggle(TERef<EditorLayer> editor)
{
    TE_CORE_INFO("[Toolbar] Pause button clicked!");
    if (!editor)
        return;
    if (editor->GetSceneState() == EditorLayer::SceneState::Play)
        editor->OnScenePause();
    else if (editor->GetSceneState() == EditorLayer::SceneState::Pause)
        editor->OnScenePlay();
}

static void TriggerStop(TERef<EditorLayer> editor)
{
    TE_CORE_INFO("[Toolbar] Stop button clicked!");
    MultiplayerPIELauncher::Get().StopSession();
    if (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit)
        editor->OnSceneStop();
}

static void RenderPlaySettingsWidget(TERef<EditorLayer> editor);

static void TriggerSceneScript(TERef<EditorLayer> /*editor*/)
{
    if (EditorCommandComponent *cmd = EditorWorld::FindCommand("Viewport.ToggleScriptSplitView"))
    {
        if (cmd->ExecuteFn)
            cmd->ExecuteFn();
    }
}

static void DrawVectorTransportButton(const TEString &btnId, bool enabled, const TEString &tooltip,
                                      TEFunction<void(const TimeGUIDrawList &, const TEVector2 &, uint32_t)> drawIcon,
                                      TEFunction<void()> onClick)
{
    const float btnW = 32.0f;
    const float btnH = 26.0f;
    if (!enabled)
        TimeGUI::BeginDisabled(true);
    const bool clicked = TimeGUI::Button(btnId, TEVector2(btnW, btnH));
    const TEVector4 bRect = TimeGUI::GetItemRect();
    const TEVector2 bCenter(bRect.x + btnW * 0.5f, bRect.y + btnH * 0.5f);
    drawIcon(TimeGUI::GetDrawList(), bCenter, enabled ? 0xFFFFFFFFu : 0x44FFFFFFu);
    if (!enabled)
        TimeGUI::EndDisabled();
    if (clicked && enabled && onClick)
        onClick();
    if (!tooltip.IsEmpty() && TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip(tooltip);
}

static void RegisterSimulationToolbarCommands(TERef<EditorLayer> editor)
{
    // Play / Restart
    {
        EditorCommandComponent cmd;
        cmd.ID = "PlayButton";
        cmd.Label = "Play";
        cmd.HasShortcut = true;
        cmd.Shortcut = {Key::B, KeyModifier::Ctrl, "Global", true};
        cmd.ShortcutDisplay = "Ctrl+B";
        cmd.IsEnabledFn = [editor]() { return editor != nullptr; };
        cmd.ExecuteFn = [editor]() { TriggerPlayOrRestart(editor); };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarCenter;
        place.Priority = 0;
        place.Width = 32.0f;
        place.CustomDrawFn = [editor]()
        {
            const bool enabled = (editor != nullptr);
            const bool isPlaying = (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit) ||
                                   MultiplayerPIELauncher::Get().IsSessionActive();
            const TEString tip =
                isPlaying ? "Restart Simulation (Ctrl+B)" : "Start Simulation / PIE Mode (Ctrl+B)";
            DrawVectorTransportButton(
                "##PlayButton", enabled, tip,
                [isPlaying](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
                {
                    if (isPlaying)
                        EditorUtils::DrawRestartIcon(dl, c, 16.0f, col);
                    else
                        EditorUtils::DrawPlayIcon(dl, c, 16.0f, col);
                },
                [editor]() { TriggerPlayOrRestart(editor); });
        };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }

    // Pause / Resume
    {
        EditorCommandComponent cmd;
        cmd.ID = "PauseButton";
        cmd.Label = "Pause";
        cmd.HasShortcut = true;
        cmd.Shortcut = {Key::P, KeyModifier::Ctrl, "Global", true};
        cmd.ShortcutDisplay = "Ctrl+P";
        cmd.IsEnabledFn = [editor]() { return editor && editor->GetSceneState() != EditorLayer::SceneState::Edit; };
        cmd.ExecuteFn = [editor]() { TriggerPauseToggle(editor); };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarCenter;
        place.Priority = 1;
        place.Width = 32.0f;
        place.CustomDrawFn = [editor]()
        {
            const bool enabled = editor && editor->GetSceneState() != EditorLayer::SceneState::Edit;
            DrawVectorTransportButton(
                "##PauseButton", enabled, "Pause / Resume Runtime Simulation (Ctrl+P)",
                [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
                { EditorUtils::DrawPauseIcon(dl, c, 16.0f, col); },
                [editor]() { TriggerPauseToggle(editor); });
        };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }

    // Stop
    {
        EditorCommandComponent cmd;
        cmd.ID = "StopButton";
        cmd.Label = "Stop";
        cmd.HasShortcut = true;
        cmd.Shortcut = {Key::Escape, KeyModifier::None, "Global", true};
        cmd.ShortcutDisplay = "Esc";
        cmd.IsEnabledFn = [editor]()
        {
            return MultiplayerPIELauncher::Get().IsSessionActive() ||
                   (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit);
        };
        cmd.ExecuteFn = [editor]() { TriggerStop(editor); };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarCenter;
        place.Priority = 2;
        place.Width = 32.0f;
        place.CustomDrawFn = [editor]()
        {
            const bool enabled = MultiplayerPIELauncher::Get().IsSessionActive() ||
                                 (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit);
            DrawVectorTransportButton(
                "##StopButton", enabled, "Stop Simulation / Exit Mode (Esc)",
                [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
                { EditorUtils::DrawStopIcon(dl, c, 16.0f, col); },
                [editor]() { TriggerStop(editor); });
        };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }

    // Rewind
    {
        EditorCommandComponent cmd;
        cmd.ID = "RewindButton";
        cmd.Label = "Rewind";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarCenter;
        place.Priority = 3;
        place.Width = 32.0f;
        place.CustomDrawFn = []()
        {
            DrawVectorTransportButton(
                "##RewindButton", false, "Deterministic Tick Rewind / Replay (Future Extension)",
                [](const TimeGUIDrawList &dl, const TEVector2 &c, uint32_t col)
                { EditorUtils::DrawRewindIcon(dl, c, 16.0f, col); },
                []() { TE_CORE_INFO("[Toolbar] Rewind button clicked (stub)."); });
        };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }

    // Play & Multiplayer Settings (3-dot popup)
    {
        EditorCommandComponent cmd;
        cmd.ID = "PlaySettingsButton";
        cmd.Label = "##PlaySettingsButton";
        cmd.Tooltip = "Play & Multiplayer Settings";
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarCenter;
        place.Priority = 4;
        place.Width = 24.0f;
        place.CustomDrawFn = [editor]() { RenderPlaySettingsWidget(editor); };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }

    // Scene Script (TScript asset icon)
    {
        EditorCommandComponent cmd;
        cmd.ID = "SceneScriptButton";
        cmd.Label = "Script";
        cmd.Tooltip = "Open / Create Scene Script (.teasset)";
        cmd.IsEnabledFn = [editor]() { return editor != nullptr && editor->GetActiveScene() != nullptr; };
        cmd.ExecuteFn = [editor]() { TriggerSceneScript(editor); };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::ToolbarCenter;
        place.Priority = 5;
        place.Width = 86.0f;
        place.CustomDrawFn = [editor]()
        {
            const bool enabled = (editor != nullptr && editor->GetActiveScene() != nullptr);
            if (!enabled)
                TimeGUI::BeginDisabled(true);
            if (EditorUtils::ButtonWithIcon("Script##SceneScriptBtn", "Assets/Data/TScriptIcon", TEVector4(),
                                            TEVector2(82.0f, 26.0f)) &&
                enabled)
            {
                TriggerSceneScript(editor);
            }
            if (!enabled)
                TimeGUI::EndDisabled();
            if (TimeGUI::IsItemHovered())
                TimeGUI::SetTooltip("Open / Create Scene Script (.teasset)");
        };
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }
}

static EditorSessionContributorDesc BuildSimulationContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Toolbar.Simulation";
    desc.OnAttachFn = RegisterSimulationToolbarCommands;
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(SimulationToolbar, BuildSimulationContributor);

static int32_t s_PlaySettingsCaptureStage = 0;
static TEVector2 s_LastPlaySettingsAnchor = TEVector2(640.0f, 68.0f);

static void RenderPlaySettingsWidget(TERef<EditorLayer> editor)
{
    // Auto-poll process status to stop simulation if all standalone windows terminate
    MultiplayerPIELauncher::Get().OnUpdate(
        [editor]()
        {
            if (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit)
            {
                editor->OnSceneStop();
            }
        });

    const float btnWidth = 24.0f;
    const float btnHeight = 26.0f;

    const bool clicked = TimeGUI::Button("##PlaySettingsBtn", TEVector2(btnWidth, btnHeight));
    const TEVector4 btnRect = TimeGUI::GetItemRect();
    if (btnRect.z > 0.0f && btnRect.w > 0.0f)
        s_LastPlaySettingsAnchor = TEVector2(btnRect.x, btnRect.y + btnRect.w + 4.0f);

    if (s_PlaySettingsCaptureStage == 2)
    {
        TimeGUI::SetAuditPointer(s_LastPlaySettingsAnchor, false, false, false);
        s_PlaySettingsCaptureStage = 1;
    }
    else if (clicked || s_PlaySettingsCaptureStage == 1)
    {
        TimeGUI::OpenPopup("PlaySettingsOverlayPopup");
        s_PlaySettingsCaptureStage = 0;
    }
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::BeginTooltip();
        TimeGUI::Text("Play & Multiplayer Settings");
        TimeGUI::EndTooltip();
    }

    const TimeGUIDrawList dl = TimeGUI::GetDrawList();
    const TEVector2 center(btnRect.x + btnWidth * 0.5f, btnRect.y + btnHeight * 0.5f);
    EditorUtils::DrawVerticalEllipsisIcon(dl, center, 14.0f, 0xFFFFFFFF);

    if (ScopedPopup popup{"PlaySettingsOverlayPopup"})
    {
        auto &launcher = MultiplayerPIELauncher::Get();
        auto &settings = launcher.GetSettings();
        bool changed = false;

        TimeGUIToolkit::SectionHeader("Execution Mode");

        int execMode = (int)settings.ExecutionMode;
        if (TimeGUI::RadioButton("Play In Viewport (PIE)", execMode == 0))
        {
            settings.ExecutionMode = EPlayExecutionMode::PlayInViewport;
            changed = true;
        }
        if (TimeGUI::RadioButton("Standalone Game", execMode == 1))
        {
            settings.ExecutionMode = EPlayExecutionMode::StandaloneGame;
            changed = true;
        }
        if (TimeGUI::RadioButton("Simulate (In-Editor)", execMode == 2))
        {
            settings.ExecutionMode = EPlayExecutionMode::Simulate;
            changed = true;
        }

        TimeGUI::Spacing(4.0f);
        TimeGUIToolkit::SectionHeader("Multiplayer Net Mode");

        int netMode = (int)settings.NetMode;
        if (TimeGUI::RadioButton("Offline", netMode == 0))
        {
            settings.NetMode = EPIENetMode::Standalone;
            changed = true;
        }
        if (TimeGUI::RadioButton("Play As Listen Server", netMode == 1))
        {
            settings.NetMode = EPIENetMode::PlayAsListenServer;
            changed = true;
        }
        if (TimeGUI::RadioButton("Play As Client", netMode == 2))
        {
            settings.NetMode = EPIENetMode::PlayAsClient;
            changed = true;
        }

        TimeGUI::Spacing(4.0f);
        TimeGUIToolkit::SectionHeader("Instances & Dimensions");

        if (TimeGUI::BeginTable("##PIEProps", 2, 272.0f))
        {
            TimeGUI::TableSetupColumn("Label", 118.0f);
            TimeGUI::TableSetupColumn("Value", 148.0f);

            if (settings.NetMode != EPIENetMode::Standalone)
            {
                int playerCount = (int)settings.PlayerCount;
                TimeGUI::TableNextRow(26.0f);
                TimeGUI::TableNextColumn();
                TimeGUI::TextMuted("Player Count");
                TimeGUI::TableNextColumn();
                if (TimeGUI::SliderInt("##PIEPlayerCount", &playerCount, 1, 8))
                {
                    settings.PlayerCount = (uint32_t)playerCount;
                    changed = true;
                }
            }

            int serverPort = (int)settings.ServerPort;
            TimeGUI::TableNextRow(26.0f);
            TimeGUI::TableNextColumn();
            TimeGUI::TextMuted("Server Port");
            TimeGUI::TableNextColumn();
            if (TimeGUI::InputInt("##PIEServerPort", &serverPort))
            {
                if (serverPort > 1024 && serverPort < 65535)
                {
                    settings.ServerPort = (uint16_t)serverPort;
                    changed = true;
                }
            }

            int winW = (int)settings.WindowWidth;
            TimeGUI::TableNextRow(26.0f);
            TimeGUI::TableNextColumn();
            TimeGUI::TextMuted("Window Width");
            TimeGUI::TableNextColumn();
            if (TimeGUI::DragInt("##PIEWinW", &winW, 10.0f, 320, 3840))
            {
                settings.WindowWidth = (uint32_t)winW;
                changed = true;
            }

            int winH = (int)settings.WindowHeight;
            TimeGUI::TableNextRow(26.0f);
            TimeGUI::TableNextColumn();
            TimeGUI::TextMuted("Window Height");
            TimeGUI::TableNextColumn();
            if (TimeGUI::DragInt("##PIEWinH", &winH, 10.0f, 240, 2160))
            {
                settings.WindowHeight = (uint32_t)winH;
                changed = true;
            }

            TimeGUI::EndTable();
        }

        TimeGUI::Spacing(4.0f);
        TimeGUIToolkit::SectionHeader("Network Emulation");

        if (TimeGUI::BeginTable("##PIENetEmul", 2, 272.0f))
        {
            TimeGUI::TableSetupColumn("Label", 118.0f);
            TimeGUI::TableSetupColumn("Value", 148.0f);

            TimeGUI::TableNextRow(26.0f);
            TimeGUI::TableNextColumn();
            TimeGUI::TextMuted("Latency");
            TimeGUI::TableNextColumn();
            if (TimeGUI::SliderFloat("##PIELatency", &settings.NetworkConditions.SimulatedLatencyMs, 0.0f, 500.0f,
                                     "%.0f ms"))
                changed = true;

            TimeGUI::TableNextRow(26.0f);
            TimeGUI::TableNextColumn();
            TimeGUI::TextMuted("Jitter");
            TimeGUI::TableNextColumn();
            if (TimeGUI::SliderFloat("##PIEJitter", &settings.NetworkConditions.SimulatedJitterMs, 0.0f, 100.0f,
                                     "%.0f ms"))
                changed = true;

            TimeGUI::TableNextRow(26.0f);
            TimeGUI::TableNextColumn();
            TimeGUI::TextMuted("Packet Loss");
            TimeGUI::TableNextColumn();
            if (TimeGUI::SliderFloat("##PIEPacketLoss", &settings.NetworkConditions.PacketLossPercentage, 0.0f, 50.0f,
                                     "%.1f %%"))
                changed = true;

            TimeGUI::EndTable();
        }

        if (changed)
            launcher.SaveSettings();
    }
}

static UICaptureTargetDesc BuildPlayConfigPopupCaptureTarget()
{
    UICaptureTargetDesc t;
    t.TargetId = "popup/play_config";
    t.Category = EUICaptureCategory::Popup;
    t.Description = "Play & Multiplayer Settings Popup";
    t.WarmupFrames = 7u;
    t.SupportsInputAudit = true;
    t.PrepareFn = [](const TEString &)
    {
        s_PlaySettingsCaptureStage = 2;
        return true;
    };
    t.RestoreFn = []()
    {
        s_PlaySettingsCaptureStage = 0;
        TimeGUI::ClearAuditPointer();
        TimeGUI::CloseCurrentPopup();
    };
    return t;
}

TE_REGISTER_UI_CAPTURE_TARGET(PlayConfigPopup, BuildPlayConfigPopupCaptureTarget);
