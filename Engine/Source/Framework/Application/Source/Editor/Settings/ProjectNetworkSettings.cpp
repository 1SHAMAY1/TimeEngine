#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"

static void DrawProjectNetworkSettings()
{
    auto &launcher = MultiplayerPIELauncher::Get();
    auto &settings = launcher.GetSettings();
    bool changed = false;

    TimeGUIToolkit::SectionHeader("Server & Connection Defaults");

    int serverPort = static_cast<int>(settings.ServerPort);
    if (TimeGUI::InputInt("Default Server Port", &serverPort))
    {
        if (serverPort > 1024 && serverPort < 65535)
        {
            settings.ServerPort = static_cast<uint16_t>(serverPort);
            changed = true;
        }
    }

    int maxPlayers = static_cast<int>(settings.PlayerCount);
    if (TimeGUI::SliderInt("Max Local Simulation Players", &maxPlayers, 1, 8))
    {
        settings.PlayerCount = static_cast<uint32_t>(maxPlayers);
        changed = true;
    }

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Visual Simulation & Window Dimensions");

    int winW = static_cast<int>(settings.WindowWidth);
    int winH = static_cast<int>(settings.WindowHeight);
    if (TimeGUI::DragInt("Window Width", &winW, 10.0f, 320, 3840))
    {
        settings.WindowWidth = static_cast<uint32_t>(winW);
        changed = true;
    }
    if (TimeGUI::DragInt("Window Height", &winH, 10.0f, 240, 2160))
    {
        settings.WindowHeight = static_cast<uint32_t>(winH);
        changed = true;
    }

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Network Simulation & Bad Connection Emulation");

    if (TimeGUI::SliderFloat("Simulated Ping (Latency)", &settings.NetworkConditions.SimulatedLatencyMs, 0.0f, 500.0f,
                             "%.0f ms"))
        changed = true;
    if (TimeGUI::SliderFloat("Simulated Jitter", &settings.NetworkConditions.SimulatedJitterMs, 0.0f, 100.0f,
                             "%.0f ms"))
        changed = true;
    if (TimeGUI::SliderFloat("Packet Loss Rate", &settings.NetworkConditions.PacketLossPercentage, 0.0f, 50.0f,
                             "%.1f %%"))
        changed = true;

    if (changed)
        launcher.SaveSettings();
}

static SettingsPageComponent BuildProjectNetworkSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Network.Multiplayer";
    page.Category = "Project";
    page.DisplayName = "Networking & Multiplayer";
    page.Tooltip = "PIE multiplayer server port, player count, window dimensions, and latency emulation";
    page.Order = 20;
    page.CustomDrawFn = DrawProjectNetworkSettings;
    page.ResetToDefaultsFn = []()
    {
        auto &launcher = MultiplayerPIELauncher::Get();
        auto &settings = launcher.GetSettings();
        settings.ServerPort = 7777;
        settings.PlayerCount = 2;
        settings.WindowWidth = 960;
        settings.WindowHeight = 540;
        settings.NetworkConditions.SimulatedLatencyMs = 0.0f;
        settings.NetworkConditions.SimulatedJitterMs = 0.0f;
        settings.NetworkConditions.PacketLossPercentage = 0.0f;
        launcher.SaveSettings();
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectNetworkSettings, BuildProjectNetworkSettingsPage);
