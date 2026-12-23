#include "PreRequisites.h"
#include "Editor/Settings/ProjectNetworkSettings.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "Layers/EditorLayer.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_PROJECT_SETTINGS(ProjectNetworkSettings);

void ProjectNetworkSettings::OnDrawSettingsUI(TERef<EditorLayer> editor)
{
    auto &launcher = MultiplayerPIELauncher::Get();
    auto &settings = launcher.GetSettings();
    bool changed = false;

    TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Server & Connection Defaults");
    TimeGUI::Separator();

    int serverPort = (int)settings.ServerPort;
    if (TimeGUI::InputInt("Default Server Port", &serverPort))
    {
        if (serverPort > 1024 && serverPort < 65535)
        {
            settings.ServerPort = (uint16_t)serverPort;
            changed = true;
        }
    }

    int maxPlayers = (int)settings.PlayerCount;
    if (TimeGUI::SliderInt("Max Local Simulation Players", &maxPlayers, 1, 8))
    {
        settings.PlayerCount = (uint32_t)maxPlayers;
        changed = true;
    }

    TimeGUI::Spacing();
    TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Visual Simulation & Window Dimensions");
    TimeGUI::Separator();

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
    TimeGUI::TextColored(TEColor(0.2f, 0.7f, 1.0f, 1.0f), "Network Simulation & Bad Connection Emulation");
    TimeGUI::Separator();

    if (TimeGUI::SliderFloat("Simulated Ping (Latency)", &settings.NetworkConditions.SimulatedLatencyMs, 0.0f, 500.0f,
                             "%.0f ms"))
        changed = true;
    if (TimeGUI::SliderFloat("Simulated Jitter", &settings.NetworkConditions.SimulatedJitterMs, 0.0f, 100.0f,
                             "%.0f ms"))
        changed = true;
    if (TimeGUI::SliderFloat("Packet Loss Rate", &settings.NetworkConditions.PacketLossPercentage, 0.0f, 50.0f,
                             "%.1f %%"))
        changed = true;

    TimeGUI::Spacing();
    TimeGUI::Separator();

    if (TimeGUI::Button("Reset Network Defaults", 180.0f, 28.0f))
    {
        settings.ServerPort = 7777;
        settings.PlayerCount = 2;
        settings.WindowWidth = 960;
        settings.WindowHeight = 540;
        settings.NetworkConditions.SimulatedLatencyMs = 0.0f;
        settings.NetworkConditions.SimulatedJitterMs = 0.0f;
        settings.NetworkConditions.PacketLossPercentage = 0.0f;
        changed = true;
    }

    if (changed)
    {
        launcher.SaveSettings();
    }
}
