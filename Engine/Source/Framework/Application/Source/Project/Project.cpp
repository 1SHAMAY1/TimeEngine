#include "PreRequisites.h"
#include "Project/Project.hpp"
#include "Application.hpp"
#include "Log.h"
#include "Project/ProjectSerializer.hpp"

#include "RendererContext.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "Audio/AudioBusAsset.hpp"
#include "Audio/AudioEngine.hpp"
#include "Audio/AudioSettings.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Plugin/PluginManager.hpp"

TERef<Project> Project::New()
{
    s_ActiveProject = CreateRef<Project>();
    MultiplayerPIELauncher::Get().ApplyProjectDefaults(false, false, 0, 0);
    AudioSettingsConfig::ResetToDefaults();
    AudioEngine::SetProjectDirectories("", "");
    AudioEngine::ClearCustomBuses();
    AudioEngine::ApplySettings(AudioSettingsConfig::Get());
    PluginManager::SyncWithProject(s_ActiveProject);
    return s_ActiveProject;
}

TERef<Project> Project::Load(const TEString &path)
{
    TERef<Project> project = CreateRef<Project>();

    ProjectSerializer serializer(project);
    if (serializer.Deserialize(path))
    {
        project->m_ProjectFilePath = path;
        project->m_ProjectDirectory = path.GetParentPath();
        s_ActiveProject = project;
        Log::SetProjectLogDirectory(project->m_ProjectDirectory / "Logs");
        if (!LoadProjectSettings())
        {
            TE_CORE_ERROR("Failed to initialize project rendering settings for '{0}'. Aborting project load.",
                          path.c_str());
            s_ActiveProject.Reset();
            return nullptr;
        }
        PluginManager::SyncWithProject(s_ActiveProject);
        return s_ActiveProject;
    }

    return nullptr;
}

bool Project::SaveActive(const TEString &path)
{
    ProjectSerializer serializer(s_ActiveProject);
    if (serializer.Serialize(path))
    {
        s_ActiveProject->m_ProjectFilePath = path;
        s_ActiveProject->m_ProjectDirectory = path.GetParentPath();
        SaveProjectSettings();
        return true;
    }
    return false;
}

bool Project::LoadProjectSettings()
{
    if (!s_ActiveProject)
        return false;

    const TEString settingsPath = GetProjectDirectory() / "Config/ProjectSettings.ini";

    GraphicsAPI configuredAPI = GraphicsAPI::None;
    bool hasNetworkSection = false;
    bool isDedicatedServer = false;
    uint16_t defaultServerPort = 0;
    uint32_t maxPlayers = 0;
    AudioSettingsConfig audioCfg;

    if (TEFileSystem::Exists(settingsPath))
    {
        TEString currentSection;
        TEFileSystem::ForEachLine(settingsPath,
                                  [&](const TEString &line)
                                  {
                                      const TEString trimmed = line.Trim();
                                      if (trimmed.IsEmpty() || trimmed.StartsWith(";"))
                                          return true;
                                      if (trimmed.StartsWith("[") && trimmed.EndsWith("]"))
                                      {
                                          currentSection = trimmed;
                                          if (trimmed.Equals("[Network]", ESearchCase::IgnoreCase))
                                              hasNetworkSection = true;
                                          return true;
                                      }
                                      if (currentSection.Equals("[Network]", ESearchCase::IgnoreCase))
                                      {
                                          if (trimmed.StartsWith("DefaultAuthority="))
                                              isDedicatedServer = trimmed.Mid(17).Trim().Equals(
                                                  "DedicatedServer", ESearchCase::IgnoreCase);
                                          else if (trimmed.StartsWith("DefaultServerPort="))
                                          {
                                              const int port = trimmed.Mid(18).Trim().ToInt();
                                              if (port > 0 && port <= 65535)
                                                  defaultServerPort = static_cast<uint16_t>(port);
                                          }
                                          else if (trimmed.StartsWith("MaxPlayers="))
                                          {
                                              const int players = trimmed.Mid(11).Trim().ToInt();
                                              if (players > 0)
                                                  maxPlayers = static_cast<uint32_t>(players);
                                          }
                                          return true;
                                      }
                                      if (currentSection.Equals("[Audio]", ESearchCase::IgnoreCase))
                                      {
                                          if (trimmed.StartsWith("Enabled="))
                                          {
                                              const TEString val = trimmed.Mid(8).Trim();
                                              audioCfg.bEnabled =
                                                  val.Equals("true", ESearchCase::IgnoreCase) || val == "1";
                                          }
                                          else if (trimmed.StartsWith("MasterVolume="))
                                              audioCfg.MasterVolume = Clamp(trimmed.Mid(13).Trim().ToFloat(), 0.0f, 2.0f);
                                          else if (trimmed.StartsWith("SampleRate="))
                                          {
                                              const int sr = trimmed.Mid(11).Trim().ToInt();
                                              if (sr >= 8000 && sr <= 96000)
                                                  audioCfg.SampleRate = static_cast<uint32>(sr);
                                          }
                                          else if (trimmed.StartsWith("Channels="))
                                          {
                                              const int ch = trimmed.Mid(9).Trim().ToInt();
                                              if (ch >= 1 && ch <= 8)
                                                  audioCfg.Channels = static_cast<uint32>(ch);
                                          }
                                          else if (trimmed.StartsWith("GlobalMaxVoices="))
                                              audioCfg.GlobalMaxVoices = Max(0, trimmed.Mid(16).Trim().ToInt());
                                          else if (trimmed.StartsWith("VoiceStealingPolicy="))
                                              audioCfg.VoiceStealingPolicy =
                                                  StringToAudioVoiceStealingPolicy(trimmed.Mid(20).Trim());
                                          else if (trimmed.StartsWith("DefaultBus="))
                                          {
                                              const TEString bus = trimmed.Mid(11).Trim();
                                              if (!bus.IsEmpty())
                                                  audioCfg.DefaultBus = bus;
                                          }
                                          else if (trimmed.StartsWith("DuckingAttackSec="))
                                              audioCfg.DuckingAttackSec =
                                                  Max(0.001f, trimmed.Mid(17).Trim().ToFloat());
                                          else if (trimmed.StartsWith("DuckingReleaseSec="))
                                              audioCfg.DuckingReleaseSec =
                                                  Max(0.001f, trimmed.Mid(18).Trim().ToFloat());
                                          else if (trimmed.StartsWith("StartupBusAssets="))
                                          {
                                              audioCfg.StartupBusAssets.Clear();
                                              const TEString list = trimmed.Mid(17).Trim();
                                              if (!list.IsEmpty())
                                              {
                                                  auto entries = list.Split(";");
                                                  for (size_t i = 0; i < entries.Num(); ++i)
                                                  {
                                                      const TEString entry = entries[i].Trim();
                                                      if (!entry.IsEmpty())
                                                          audioCfg.StartupBusAssets.Add(entry.Replace("\\", "/"));
                                                  }
                                              }
                                          }
                                          return true;
                                      }
                                      if (trimmed.StartsWith("GraphicsAPI="))
                                      {
                                          configuredAPI = RendererContext::StringToAPI(trimmed.Mid(12).Trim());
                                      }
                                      else if (trimmed.StartsWith("TargetAPI: "))
                                      {
                                          configuredAPI =
                                              static_cast<GraphicsAPI>(trimmed.Substr(11).Trim().ToInt());
                                      }
                                      return true;
                                  });
    }

    MultiplayerPIELauncher::Get().ApplyProjectDefaults(hasNetworkSection, isDedicatedServer, defaultServerPort,
                                                       maxPlayers);
    AudioEngine::SetProjectDirectories(GetProjectDirectory(), GetAssetDirectory());
    AudioEngine::ClearCustomBuses();
    AudioEngine::ApplySettings(audioCfg);
    RegisterStartupAudioBuses();

    const bool hasWindow = Application::HasInstance() && Application::Get().HasWindow();

    // 1. If the project already configures a supported API, use it directly.
    if (configuredAPI != GraphicsAPI::None && RendererContext::IsAPISupported(configuredAPI))
    {
        if (hasWindow && configuredAPI != RendererContext::GetAPI())
        {
            TE_CORE_WARN("Project '{0}' configures GraphicsAPI '{1}', but active renderer is already initialized as "
                         "'{2}'. Keeping active renderer for this session.",
                         GetProjectDirectory().c_str(), RendererContext::APIToString(configuredAPI).c_str(),
                         RendererContext::APIToString(RendererContext::GetAPI()).c_str());
        }
        else if (!hasWindow)
        {
            RendererContext::SetAPI(configuredAPI);
            TE_CORE_INFO("Project renderer initialized: {0}", RendererContext::APIToString(configuredAPI));
        }
        return true;
    }

    // 2. Otherwise select the best supported API for this platform, update ProjectSettings.ini, and use it.
    GraphicsAPI bestAPI = RendererContext::GetDefaultSupportedAPI();
    if (bestAPI != GraphicsAPI::None)
    {
        if (configuredAPI != GraphicsAPI::None)
        {
            TE_CORE_WARN("Project configured renderer '{0}' is not supported in this build. Updating project "
                         "configuration to supported renderer '{1}'.",
                         RendererContext::APIToString(configuredAPI), RendererContext::APIToString(bestAPI));
        }
        else
        {
            TE_CORE_INFO("No renderer configured. Setting platform default renderer: {0}",
                         RendererContext::APIToString(bestAPI));
        }

        if (!hasWindow)
            RendererContext::SetAPI(bestAPI);
        SaveProjectSettings();
        return true;
    }

    TE_CORE_CRITICAL("FATAL ERROR: Configured renderer '{0}' is not supported and no supported renderer is available "
                     "for this platform build!",
                     RendererContext::APIToString(configuredAPI));
    return false;
}

void Project::SaveProjectSettings()
{
    if (!s_ActiveProject)
        return;

    const TEString configDir = GetProjectDirectory() / "Config";
    if (!TEFileSystem::Exists(configDir))
        TEFileSystem::CreateDirectories(configDir);

    const TEString settingsPath = configDir / "ProjectSettings.ini";

    // Preserve any existing non-[Rendering] sections (e.g. [Network]) in Config/ProjectSettings.ini.
    TEString preservedSections;
    if (TEFileSystem::Exists(settingsPath))
    {
        bool inExtraSection = false;
        TEFileSystem::ForEachLine(settingsPath,
                                  [&](const TEString &line)
                                  {
                                      const TEString trimmed = line.Trim();
                                      if (trimmed.StartsWith("[") && trimmed.EndsWith("]"))
                                      {
                                          inExtraSection = !trimmed.Equals("[Rendering]", ESearchCase::IgnoreCase) &&
                                                           !trimmed.Equals("[Audio]", ESearchCase::IgnoreCase);
                                          if (inExtraSection)
                                          {
                                              if (!preservedSections.IsEmpty() && !preservedSections.EndsWith("\n\n"))
                                                  preservedSections += "\n";
                                              preservedSections += trimmed + "\n";
                                          }
                                          return true;
                                      }
                                      if (inExtraSection && !trimmed.IsEmpty())
                                          preservedSections += line + "\n";
                                      return true;
                                  });
    }

    GraphicsAPI currentAPI = RendererContext::GetAPI();
    if (currentAPI == GraphicsAPI::None || !RendererContext::IsAPISupported(currentAPI))
        currentAPI = RendererContext::GetDefaultSupportedAPI();

    const AudioSettingsConfig &audioCfg = AudioSettingsConfig::Get();
    TEString busList;
    for (size_t i = 0; i < audioCfg.StartupBusAssets.Num(); ++i)
    {
        if (i > 0)
            busList += ";";
        busList += audioCfg.StartupBusAssets[i].Replace("\\", "/");
    }

    TEString content = "; =========================================\n"
                       "; TimeEngine Project Configuration File (.ini)\n"
                       "; =========================================\n\n"
                       "[Rendering]\n"
                       "GraphicsAPI=" +
                       RendererContext::APIToString(currentAPI) +
                       "\n"
                       "TargetAPI: " +
                       TEString::FromInt(static_cast<int>(currentAPI)) +
                       "\n\n"
                       "[Audio]\n"
                       "Enabled=" +
                       TEString(audioCfg.bEnabled ? "true" : "false") +
                       "\n"
                       "MasterVolume=" +
                       TEString::FromFloat(audioCfg.MasterVolume, 2) +
                       "\n"
                       "SampleRate=" +
                       TEString::FromUInt64(audioCfg.SampleRate) +
                       "\n"
                       "Channels=" +
                       TEString::FromUInt64(audioCfg.Channels) +
                       "\n"
                       "GlobalMaxVoices=" +
                       TEString::FromInt(audioCfg.GlobalMaxVoices) +
                       "\n"
                       "VoiceStealingPolicy=" +
                       TEString(AudioVoiceStealingPolicyToString(audioCfg.VoiceStealingPolicy)) +
                       "\n"
                       "DefaultBus=" +
                       audioCfg.DefaultBus +
                       "\n"
                       "DuckingAttackSec=" +
                       TEString::FromFloat(audioCfg.DuckingAttackSec, 3) +
                       "\n"
                       "DuckingReleaseSec=" +
                       TEString::FromFloat(audioCfg.DuckingReleaseSec, 3) +
                       "\n"
                       "StartupBusAssets=" +
                       busList + "\n";

    if (!preservedSections.IsEmpty())
        content += "\n" + preservedSections;

    TEFileSystem::WriteAllText(settingsPath, content);
}

void Project::RegisterStartupAudioBuses()
{
    if (!s_ActiveProject)
        return;

    const AudioSettingsConfig &audioCfg = AudioSettingsConfig::Get();
    TEArray<AudioBusAsset> loadedBuses;

    for (size_t i = 0; i < audioCfg.StartupBusAssets.Num(); ++i)
    {
        const TEString &relOrAbs = audioCfg.StartupBusAssets[i];
        if (relOrAbs.IsEmpty())
            continue;

        TEString resolvedPath = relOrAbs;
        if (!TEFileSystem::Exists(resolvedPath))
        {
            const TEString projCandidate = GetProjectDirectory() / relOrAbs;
            const TEString assetCandidate = GetAssetDirectory() / relOrAbs;
            if (TEFileSystem::Exists(projCandidate))
                resolvedPath = projCandidate;
            else if (TEFileSystem::Exists(assetCandidate))
                resolvedPath = assetCandidate;
        }

        if (!TEFileSystem::Exists(resolvedPath))
        {
            TE_CORE_WARN("[Project] Startup AudioBusAsset not found: '{0}'", relOrAbs.c_str());
            continue;
        }

        AudioBusAsset bus;
        if (AudioBusAsset::LoadFromFile(bus, resolvedPath))
            loadedBuses.Add(bus);
    }

    // Two-pass registration: register top-level Master children first, then nested buses
    for (int32 pass = 0; pass < 2; ++pass)
    {
        for (size_t i = 0; i < loadedBuses.Num(); ++i)
        {
            const AudioBusAsset &bus = loadedBuses[i];
            const bool isTopLevel = bus.ParentBusName.IsEmpty() || bus.ParentBusName == "Master";
            if ((pass == 0 && !isTopLevel) || (pass == 1 && isTopLevel))
                continue;

            AudioEngine::RegisterBus(bus.BusName, bus.ParentBusName, bus.Volume, bus.Pitch, bus.bMuted, bus.bSolo,
                                     bus.MaxConcurrentVoices, bus.DuckingTargetBus, bus.DuckingAmount);
        }
    }
}
