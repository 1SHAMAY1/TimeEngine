#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/SimulationToolbarOverlay.hpp"
#include "EditorMode.hpp"
#include "Log.h"
#include "EditorToolbarRegistry.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "Project/Project.hpp"
#include "ProjectSettingsRegistry.hpp"
#include "SceneSerializer.hpp"
#include "ShortcutManager.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/Panels/ViewportPanel.hpp"

TE_REGISTER_TOOLBAR_OVERLAY(PlayToolbarOverlay);
TE_REGISTER_TOOLBAR_OVERLAY(PauseToolbarOverlay);
TE_REGISTER_TOOLBAR_OVERLAY(StopToolbarOverlay);
TE_REGISTER_TOOLBAR_OVERLAY(RewindToolbarOverlay);
TE_REGISTER_TOOLBAR_OVERLAY(PlaySettingsToolbarOverlay);
TE_REGISTER_TOOLBAR_OVERLAY(SceneScriptToolbarOverlay);

// ── Play ─────────────────────────────────────────────────────────────────────

void PlayToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "PlayButton";
    item.label = "Play";
    item.tooltip = "Start Simulation / PIE Mode (Ctrl+B)";
    item.alignment = EditorToolbarAlignment::Center;
    item.priority = 0;
    item.width = 32.0f;
    item.isEnabled = [editor]() { return editor != nullptr; };
    item.getLabel = [editor]() -> TEString
    {
        bool isPlaying = (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit) ||
                         MultiplayerPIELauncher::Get().IsSessionActive();
        return isPlaying ? "Restart" : "Play";
    };
    item.getTooltip = [editor]() -> TEString
    {
        bool isPlaying = (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit) ||
                         MultiplayerPIELauncher::Get().IsSessionActive();
        return isPlaying ? "Restart Simulation (Ctrl+B)" : "Start Simulation / PIE Mode (Ctrl+B)";
    };
    item.onClick = [this, editor]() { OnButtonClicked("PlayButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);

    // Register shortcut listener for Play, Pause, and Stop actions
    ShortcutManager::AddListener("SimulationToolbarOverlay",
                                 [this, editor](const TEString &shortcutId) -> bool
                                 {
                                     if (!editor)
                                         return false;

                                     if (shortcutId == "Editor_Play")
                                     {
                                         OnButtonClicked("PlayButton", editor);
                                         return true;
                                     }
                                     else if (shortcutId == "Editor_Pause")
                                     {
                                         if (editor->GetSceneState() != EditorLayer::SceneState::Edit)
                                         {
                                             if (editor->GetSceneState() == EditorLayer::SceneState::Play)
                                                 editor->OnScenePause();
                                             else if (editor->GetSceneState() == EditorLayer::SceneState::Pause)
                                                 editor->OnScenePlay();
                                             return true;
                                         }
                                     }
                                     else if (shortcutId == "Editor_Stop")
                                     {
                                         bool pieActive = MultiplayerPIELauncher::Get().IsSessionActive();
                                         if (pieActive || editor->GetSceneState() != EditorLayer::SceneState::Edit)
                                         {
                                             MultiplayerPIELauncher::Get().StopSession();
                                             if (editor->GetSceneState() != EditorLayer::SceneState::Edit)
                                                 editor->OnSceneStop();
                                             return true;
                                         }
                                     }
                                     return false;
                                 });
}

void PlayToolbarOverlay::OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor)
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
        {
            TEFileSystem::CreateDirectories(tempDir);
        }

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

// ── Pause ─────────────────────────────────────────────────────────────────────

void PauseToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "PauseButton";
    item.label = "Pause";
    item.tooltip = "Pause / Resume Runtime Simulation (Ctrl+P)";
    item.alignment = EditorToolbarAlignment::Center;
    item.priority = 1;
    item.width = 32.0f;
    item.isEnabled = [editor]() { return editor && editor->GetSceneState() != EditorLayer::SceneState::Edit; };
    item.onClick = [this, editor]() { OnButtonClicked("PauseButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);
}

void PauseToolbarOverlay::OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor)
{
    TE_CORE_INFO("[Toolbar] Pause button clicked!");
    if (editor)
    {
        if (editor->GetSceneState() == EditorLayer::SceneState::Play)
            editor->OnScenePause();
        else if (editor->GetSceneState() == EditorLayer::SceneState::Pause)
            editor->OnScenePlay();
    }
}

// ── Stop ──────────────────────────────────────────────────────────────────────

void StopToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "StopButton";
    item.label = "Stop";
    item.tooltip = "Stop Simulation / Exit Mode (Esc)";
    item.alignment = EditorToolbarAlignment::Center;
    item.priority = 2;
    item.width = 32.0f;
    item.isEnabled = [editor]()
    {
        bool pieActive = MultiplayerPIELauncher::Get().IsSessionActive();
        return pieActive || (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit);
    };
    item.onClick = [this, editor]() { OnButtonClicked("StopButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);
}

void StopToolbarOverlay::OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor)
{
    TE_CORE_INFO("[Toolbar] Stop button clicked!");
    MultiplayerPIELauncher::Get().StopSession();

    if (editor && editor->GetSceneState() != EditorLayer::SceneState::Edit)
        editor->OnSceneStop();
}

// ── Rewind (Stub) ─────────────────────────────────────────────────────────────

void RewindToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "RewindButton";
    item.label = "Rewind";
    item.tooltip = "Deterministic Tick Rewind / Replay (Future Extension)";
    item.alignment = EditorToolbarAlignment::Center;
    item.priority = 3;
    item.width = 32.0f;
    item.isEnabled = [editor]() { return false; }; // Inactive stub
    item.onClick = [this, editor]() { OnButtonClicked("RewindButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);
}

void RewindToolbarOverlay::OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor)
{
    TE_CORE_INFO("[Toolbar] Rewind button clicked (stub).");
}

// ── Play & Multiplayer Settings (Vertical 3-Dot ⋮) ────────────────────────────

void PlaySettingsToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "PlaySettingsButton";
    item.label = "##PlaySettingsButton";
    item.tooltip = "Play & Multiplayer Settings";
    item.alignment = EditorToolbarAlignment::Center;
    item.priority = 4;
    item.width = 24.0f;
    item.onCustomRender = [this, editor]() { OnCustomRender("PlaySettingsButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);
}

void PlaySettingsToolbarOverlay::OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor) {}

void PlaySettingsToolbarOverlay::OnCustomRender(const TEString &itemId, TERef<EditorLayer> editor)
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

    float btnWidth = 24.0f;
    float btnHeight = 26.0f;

    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.14f, 0.17f, 0.22f, 0.90f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.24f, 0.30f, 0.40f, 1.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonActive, TEVector4(0.18f, 0.22f, 0.30f, 1.0f));

    TEVector2 btnPos = TimeGUI::GetCursorScreenPos();
    if (TimeGUI::Button("##PlaySettingsBtn", TEVector2(btnWidth, btnHeight)))
    {
        TimeGUI::OpenPopup("PlaySettingsOverlayPopup");
    }
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::SetTooltip("Play & Multiplayer Settings");
    }

    TimeGUI::PopStyleColor(3);

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 center = TEVector2(btnPos.x + btnWidth * 0.5f, btnPos.y + btnHeight * 0.5f);
    EditorUtils::DrawVerticalEllipsisIcon(dl, center, 14.0f, 0xFFFFFFFF);

    if (TimeGUI::BeginPopup("PlaySettingsOverlayPopup"))
    {
        auto &launcher = MultiplayerPIELauncher::Get();
        auto &settings = launcher.GetSettings();
        bool changed = false;

        TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Execution Mode");
        TimeGUI::Separator();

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

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Multiplayer Net Mode");
        TimeGUI::Separator();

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

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Instances & Dimensions");
        TimeGUI::Separator();

        if (settings.NetMode != EPIENetMode::Standalone)
        {
            int playerCount = (int)settings.PlayerCount;
            if (TimeGUI::SliderInt("Player Count", &playerCount, 1, 8))
            {
                settings.PlayerCount = (uint32_t)playerCount;
                changed = true;
            }
        }

        int serverPort = (int)settings.ServerPort;
        if (TimeGUI::InputInt("Server Port", &serverPort))
        {
            if (serverPort > 1024 && serverPort < 65535)
            {
                settings.ServerPort = (uint16_t)serverPort;
                changed = true;
            }
        }

        int winW = (int)settings.WindowWidth;
        int winH = (int)settings.WindowHeight;
        if (TimeGUI::DragInt("Window Width", &winW, 10.0f, 320, 3840))
        {
            settings.WindowWidth = (uint32_t)winW;
            changed = true;
        }
        if (TimeGUI::DragInt("Window Height", &winH, 10.0f, 240, 2160))
        {
            settings.WindowHeight = (uint32_t)winH;
            changed = true;
        }

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Network Emulation");
        TimeGUI::Separator();

        if (TimeGUI::SliderFloat("Simulated Latency", &settings.NetworkConditions.SimulatedLatencyMs, 0.0f, 500.0f,
                                 "%.0f ms"))
            changed = true;
        if (TimeGUI::SliderFloat("Simulated Jitter", &settings.NetworkConditions.SimulatedJitterMs, 0.0f, 100.0f,
                                 "%.0f ms"))
            changed = true;
        if (TimeGUI::SliderFloat("Packet Loss", &settings.NetworkConditions.PacketLossPercentage, 0.0f, 50.0f,
                                 "%.1f %%"))
            changed = true;

        if (changed)
        {
            launcher.SaveSettings();
        }

        TimeGUI::EndPopup();
    }
}

// ── Scene Script ({ } Script) ────────────────────────────────────────────────

void SceneScriptToolbarOverlay::RegisterToolbarItems(TERef<EditorLayer> editor)
{
    EditorToolbarItem item;
    item.id = "SceneScriptButton";
    item.label = "{ } Script";
    item.tooltip = "Open / Create Scene Script (.teasset)";
    item.alignment = EditorToolbarAlignment::Center;
    item.priority = 5;
    item.width = 64.0f;
    item.isEnabled = [editor]() { return editor != nullptr && editor->GetActiveScene() != nullptr; };
    item.onClick = [this, editor]() { OnButtonClicked("SceneScriptButton", editor); };
    EditorToolbarRegistry::RegisterItem(item);
}

void SceneScriptToolbarOverlay::OnButtonClicked(const TEString &itemId, TERef<EditorLayer> editor)
{
    if (!editor)
        return;

    auto vpPanel = editor->GetPanel<ViewportPanel>();
    if (vpPanel)
    {
        vpPanel->ToggleScriptSplitView();
        if (vpPanel->IsScriptSplitViewOpen())
        {
            if (EditorMode *activeMode = EditorModeRegistry::GetActiveMode())
            {
                if (activeMode->WantsViewportSplitView())
                {
                    EditorModeRegistry::SetActiveMode("Selection Mode");
                }
            }
        }
        TE_CORE_INFO("[SceneScript] Toggled Scene Script split view in Viewport: {0}",
                     vpPanel->IsScriptSplitViewOpen() ? "Open" : "Closed");
    }
}
