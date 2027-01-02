#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEArray.hpp"
#include "Utils/PlatformUtils.hpp"

#include "Utils/TEFileSystem.hpp"
#include "EngineTypes/TEFunction.hpp"

enum class EPlayExecutionMode : uint8_t
{
    PlayInViewport = 0,
    StandaloneGame = 1,
    Simulate = 2
};

enum class EPIENetMode : uint8_t
{
    Standalone = 0,
    PlayAsListenServer = 1,
    PlayAsClient = 2
};

enum class EPIEInstanceType : uint8_t
{
    GridPIEEmbedded,
    StandaloneWindows
};

enum class EPIEWindowLayout : uint8_t
{
    SideBySide,
    Grid2x2,
    Custom
};

struct SimulatedNetworkConditions
{
    float SimulatedLatencyMs = 0.0f;
    float SimulatedJitterMs = 0.0f;
    float PacketLossPercentage = 0.0f;
};

struct MultiplayerPIESettings
{
    EPlayExecutionMode ExecutionMode = EPlayExecutionMode::PlayInViewport;
    EPIENetMode NetMode = EPIENetMode::Standalone;
    EPIEInstanceType InstanceType = EPIEInstanceType::StandaloneWindows;
    uint32_t PlayerCount = 2;
    uint16_t ServerPort = 7777;
    EPIEWindowLayout Layout = EPIEWindowLayout::SideBySide;
    uint32_t WindowWidth = 960;
    uint32_t WindowHeight = 540;
    SimulatedNetworkConditions NetworkConditions;
};

struct PIEProcessInstance
{
    uint32_t ProcessId = 0;
    uint32_t PlayerIndex = 0;
    bool IsServer = false;
    bool IsHeadless = false;
    TEString WindowTitle;
};

class TE_API MultiplayerPIELauncher
{
public:
    static MultiplayerPIELauncher &Get();
    static void SetActiveInstance(MultiplayerPIELauncher *instance);

    MultiplayerPIELauncher() { LoadSettings(); }
    ~MultiplayerPIELauncher() = default;

    const MultiplayerPIESettings &GetSettings() const { return m_Settings; }
    MultiplayerPIESettings &GetSettings() { return m_Settings; }
    void SetSettings(const MultiplayerPIESettings &settings)
    {
        m_Settings = settings;
        SaveSettings();
    }

    void ApplyProjectDefaults(bool isMultiplayer, bool isDedicatedServer, uint16_t serverPort, uint32_t maxPlayers)
    {
        const MultiplayerPIESettings defaults;
        m_Settings.ExecutionMode = defaults.ExecutionMode;
        m_Settings.ServerPort = (serverPort > 0) ? serverPort : defaults.ServerPort;
        m_Settings.PlayerCount = (maxPlayers > 0) ? maxPlayers : defaults.PlayerCount;
        m_Settings.NetMode = !isMultiplayer
                                 ? EPIENetMode::Standalone
                                 : (isDedicatedServer ? EPIENetMode::PlayAsClient : EPIENetMode::PlayAsListenServer);
    }

    void SaveSettings()
    {
        TEString configDir = TEFileSystem::GetCurrentWorkingDirectory() / "Config";
        if (!TEFileSystem::Exists(configDir))
            TEFileSystem::CreateDirectories(configDir);

        TEString configPath = configDir / "NetworkSettings.ini";
        TEString content = "[MultiplayerPIE]\n";
        content += "ExecutionMode=" + TEString::FromInt((int)m_Settings.ExecutionMode) + "\n";
        content += "NetMode=" + TEString::FromInt((int)m_Settings.NetMode) + "\n";
        content += "PlayerCount=" + TEString::FromInt((int)m_Settings.PlayerCount) + "\n";
        content += "ServerPort=" + TEString::FromInt((int)m_Settings.ServerPort) + "\n";
        content += "WindowWidth=" + TEString::FromInt((int)m_Settings.WindowWidth) + "\n";
        content += "WindowHeight=" + TEString::FromInt((int)m_Settings.WindowHeight) + "\n";
        content +=
            "SimulatedLatencyMs=" + TEString::FromFloat(m_Settings.NetworkConditions.SimulatedLatencyMs, 1) + "\n";
        content += "SimulatedJitterMs=" + TEString::FromFloat(m_Settings.NetworkConditions.SimulatedJitterMs, 1) + "\n";
        content +=
            "PacketLossPercentage=" + TEString::FromFloat(m_Settings.NetworkConditions.PacketLossPercentage, 1) + "\n";

        TEFileSystem::WriteAllText(configPath, content);
    }

    void LoadSettings()
    {
        TEString configPath = TEFileSystem::GetCurrentWorkingDirectory() / "Config" / "NetworkSettings.ini";
        if (!TEFileSystem::Exists(configPath))
            return;

        TEFileSystem::ForEachLine(configPath,
                                  [this](const TEString &line) -> bool
                                  {
                                      if (line.StartsWith("ExecutionMode="))
                                          m_Settings.ExecutionMode = (EPlayExecutionMode)line.Substr(14).ToInt();
                                      else if (line.StartsWith("NetMode="))
                                          m_Settings.NetMode = (EPIENetMode)line.Substr(8).ToInt();
                                      else if (line.StartsWith("PlayerCount="))
                                          m_Settings.PlayerCount = (uint32_t)line.Substr(12).ToInt();
                                      else if (line.StartsWith("ServerPort="))
                                          m_Settings.ServerPort = (uint16_t)line.Substr(11).ToInt();
                                      else if (line.StartsWith("WindowWidth="))
                                          m_Settings.WindowWidth = (uint32_t)line.Substr(12).ToInt();
                                      else if (line.StartsWith("WindowHeight="))
                                          m_Settings.WindowHeight = (uint32_t)line.Substr(13).ToInt();
                                      else if (line.StartsWith("SimulatedLatencyMs="))
                                          m_Settings.NetworkConditions.SimulatedLatencyMs = line.Substr(19).ToFloat();
                                      else if (line.StartsWith("SimulatedJitterMs="))
                                          m_Settings.NetworkConditions.SimulatedJitterMs = line.Substr(18).ToFloat();
                                      else if (line.StartsWith("PacketLossPercentage="))
                                          m_Settings.NetworkConditions.PacketLossPercentage = line.Substr(21).ToFloat();
                                      return true;
                                  });
    }

    void CalculateAutoGridPosition(uint32_t index, uint32_t totalPlayers, uint32_t screenW, uint32_t screenH,
                                   uint32_t &outX, uint32_t &outY, uint32_t &outW, uint32_t &outH)
    {
        if (totalPlayers <= 1)
        {
            outW = m_Settings.WindowWidth;
            outH = m_Settings.WindowHeight;
            outX = (screenW > outW) ? (screenW - outW) / 2 : 50;
            outY = (screenH > outH) ? (screenH - outH) / 2 : 50;
        }
        else
        {
            uint32_t cols = (totalPlayers <= 2) ? 2 : ((totalPlayers <= 4) ? 2 : 3);
            uint32_t rows = (totalPlayers <= 2) ? 1 : 2;
            uint32_t maxCellW = screenW / cols;
            uint32_t maxCellH = (screenH > 100) ? ((screenH - 100) / rows) : (screenH / rows);
            outW =
                (m_Settings.WindowWidth > 0 && m_Settings.WindowWidth < maxCellW) ? m_Settings.WindowWidth : maxCellW;
            outH = (m_Settings.WindowHeight > 0 && m_Settings.WindowHeight < maxCellH) ? m_Settings.WindowHeight
                                                                                       : maxCellH;
            outX = (index % cols) * maxCellW;
            outY = (index / cols) * maxCellH + 50;
        }
    }

    bool LaunchMultiplayerSession(const MultiplayerPIESettings &settings, const TEString &projectPath,
                                  const TEString &scenePath)
    {
        StopSession();
        m_Settings = settings;
        SaveSettings();
        m_TempScenePath = scenePath;

        TEString exePath = PlatformUtils::GetExecutablePath();
        if (exePath.IsEmpty())
        {
            exePath = "TimeEditor.exe";
        }

        uint32_t screenW = 1920;
        uint32_t screenH = 1080;
        uint32_t count = (settings.NetMode == EPIENetMode::Standalone) ? 1 : settings.PlayerCount;

        if (settings.NetMode == EPIENetMode::PlayAsClient)
        {
            TEString serverArgs = "--server --project \"" + projectPath + "\" --scene \"" + scenePath + "\" --port " +
                                  TEString::FromInt(settings.ServerPort);

            uint32_t serverPID = 0;
            if (PlatformUtils::LaunchProcess(exePath, serverArgs, &serverPID) && serverPID != 0)
            {
                m_SpawnedProcesses.Add({serverPID, 0, true, true, "TimeEngine Dedicated Server"});
            }
        }

        for (uint32_t i = 0; i < count; ++i)
        {
            uint32_t winX = 0, winY = 0, winW = 0, winH = 0;
            CalculateAutoGridPosition(i, count, screenW, screenH, winX, winY, winW, winH);

            bool isHost = (settings.NetMode == EPIENetMode::PlayAsListenServer && i == 0);
            TEString title = (settings.NetMode == EPIENetMode::Standalone)
                                 ? "TimeEngine [Standalone Game]"
                                 : (isHost ? "TimeEngine [Host - Server]"
                                           : ("TimeEngine [Client " + TEString::FromInt((int)i) + "]"));

            TEString clientArgs;
            if (settings.NetMode == EPIENetMode::Standalone)
            {
                clientArgs = "--game --project \"" + projectPath + "\" --scene \"" + scenePath + "\" --winx " +
                             TEString::FromInt((int)winX) + " --winy " + TEString::FromInt((int)winY) + " --winw " +
                             TEString::FromInt((int)winW) + " --winh " + TEString::FromInt((int)winH) + " --title \"" +
                             title + "\"";
            }
            else if (isHost)
            {
                clientArgs = "--game --project \"" + projectPath + "\" --scene \"" + scenePath + "\" --listen --port " +
                             TEString::FromInt(settings.ServerPort) + " --winx " + TEString::FromInt((int)winX) +
                             " --winy " + TEString::FromInt((int)winY) + " --winw " + TEString::FromInt((int)winW) +
                             " --winh " + TEString::FromInt((int)winH) + " --title \"" + title + "\"";
            }
            else
            {
                clientArgs = "--game --project \"" + projectPath + "\" --scene \"" + scenePath +
                             "\" --connect 127.0.0.1:" + TEString::FromInt(settings.ServerPort) + " --winx " +
                             TEString::FromInt((int)winX) + " --winy " + TEString::FromInt((int)winY) + " --winw " +
                             TEString::FromInt((int)winW) + " --winh " + TEString::FromInt((int)winH) + " --title \"" +
                             title + "\"";
            }

            if (settings.NetworkConditions.SimulatedLatencyMs > 0.0f)
            {
                clientArgs += " --simping " + TEString::FromFloat(settings.NetworkConditions.SimulatedLatencyMs, 1);
            }
            if (settings.NetworkConditions.SimulatedJitterMs > 0.0f)
            {
                clientArgs += " --simjitter " + TEString::FromFloat(settings.NetworkConditions.SimulatedJitterMs, 1);
            }
            if (settings.NetworkConditions.PacketLossPercentage > 0.0f)
            {
                clientArgs += " --simloss " + TEString::FromFloat(settings.NetworkConditions.PacketLossPercentage, 1);
            }

            uint32_t pid = 0;
            if (PlatformUtils::LaunchProcess(exePath, clientArgs, &pid) && pid != 0)
            {
                m_SpawnedProcesses.Add({pid, i, isHost, false, title});
            }
        }

        return !m_SpawnedProcesses.IsEmpty();
    }

    void OnUpdate(TEFunction<void()> onAllProcessesTerminated = nullptr)
    {
        if (m_SpawnedProcesses.IsEmpty())
            return;

        size_t aliveVisualCount = 0;
        for (size_t i = 0; i < m_SpawnedProcesses.Num(); ++i)
        {
            if (PlatformUtils::IsProcessRunning(m_SpawnedProcesses[i].ProcessId))
            {
                if (!m_SpawnedProcesses[i].IsHeadless)
                    aliveVisualCount++;
            }
        }

        if (aliveVisualCount == 0)
        {
            StopSession();
            if (onAllProcessesTerminated)
                onAllProcessesTerminated();
        }
    }

    void StopSession()
    {
        for (size_t i = 0; i < m_SpawnedProcesses.Num(); ++i)
        {
            PlatformUtils::KillProcess(m_SpawnedProcesses[i].ProcessId);
        }
        m_SpawnedProcesses.Clear();

        if (!m_TempScenePath.IsEmpty())
        {
            if (TEFileSystem::Exists(m_TempScenePath))
            {
                TEFileSystem::Remove(m_TempScenePath);
            }
            m_TempScenePath = "";
        }
    }

    bool IsSessionActive() const { return !m_SpawnedProcesses.IsEmpty(); }
    const TEArray<PIEProcessInstance> &GetSpawnedProcesses() const { return m_SpawnedProcesses; }

private:
    MultiplayerPIESettings m_Settings;
    TEArray<PIEProcessInstance> m_SpawnedProcesses;
    TEString m_TempScenePath;
};
