#include "PreRequisites.h"
#include "Project/Project.hpp"
#include "Application.hpp"
#include "Log.h"
#include "Project/ProjectSerializer.hpp"

#include "RendererContext.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Plugin/PluginManager.hpp"

TERef<Project> Project::New()
{
    s_ActiveProject = CreateRef<Project>();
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

    TEString settingsPath = GetProjectDirectory() / "Config/ProjectSettings.ini";
    if (!TEFileSystem::Exists(settingsPath))
        settingsPath = GetProjectDirectory() / "config/ProjectSettings.ini";

    GraphicsAPI configuredAPI = GraphicsAPI::None;

    if (TEFileSystem::Exists(settingsPath))
    {
        TEFileSystem::ForEachLine(settingsPath,
                                  [&configuredAPI](const TEString &line)
                                  {
                                      if (line.StartsWith("GraphicsAPI="))
                                      {
                                          TEString apiStr = line.Mid(12).Trim();
                                          configuredAPI = RendererContext::StringToAPI(apiStr);
                                      }
                                      else if (line.StartsWith("TargetAPI: "))
                                      {
                                          int apiVal = line.Substr(11).Trim().ToInt();
                                          configuredAPI = static_cast<GraphicsAPI>(apiVal);
                                      }
                                      return true;
                                  });
    }

    // If the window/graphics context is already initialized (e.g. --api CLI override or active session),
    // do not flip RendererContext::s_API mid-session as that mismatches the live swapchain/device.
    if (Application::HasInstance() && Application::Get().HasWindow())
    {
        if (configuredAPI != GraphicsAPI::None && configuredAPI != RendererContext::GetAPI())
        {
            TE_CORE_WARN("Project '{0}' configures GraphicsAPI '{1}', but active renderer is already initialized as "
                         "'{2}'. Keeping active renderer for this session.",
                         GetProjectDirectory().c_str(), RendererContext::APIToString(configuredAPI).c_str(),
                         RendererContext::APIToString(RendererContext::GetAPI()).c_str());
        }
        return true;
    }

    // 1. Check if configured API is valid and supported in this build
    if (configuredAPI != GraphicsAPI::None && RendererContext::IsAPISupported(configuredAPI))
    {
        RendererContext::SetAPI(configuredAPI);
        TE_CORE_INFO("Project renderer initialized: {0}", RendererContext::APIToString(configuredAPI));
        return true;
    }

    // 2. If not supported, query platform default supported renderer fallback
    GraphicsAPI fallbackAPI = RendererContext::GetDefaultSupportedAPI();
    if (fallbackAPI != GraphicsAPI::None)
    {
        if (configuredAPI != GraphicsAPI::None)
        {
            TE_CORE_WARN("Project configured renderer '{0}' is not supported in this build. Automatically falling back "
                         "to supported renderer '{1}'. Updating project configuration...",
                         RendererContext::APIToString(configuredAPI), RendererContext::APIToString(fallbackAPI));
        }
        else
        {
            TE_CORE_INFO("No renderer configured. Setting platform default renderer: {0}",
                         RendererContext::APIToString(fallbackAPI));
        }

        RendererContext::SetAPI(fallbackAPI);

        // 3. Automatically synchronize and save updated config
        SaveProjectSettings();
        return true;
    }

    TE_CORE_CRITICAL("FATAL ERROR: Configured renderer '{0}' is not supported and no fallback renderer is available "
                     "for this platform build!",
                     RendererContext::APIToString(configuredAPI));
    return false;
}

void Project::SaveProjectSettings()
{
    if (!s_ActiveProject)
        return;

    TEString configDir = GetProjectDirectory() / "Config";
    if (!TEFileSystem::Exists(configDir))
        TEFileSystem::CreateDirectories(configDir);

    TEString settingsPath = configDir / "ProjectSettings.ini";
    GraphicsAPI currentAPI = RendererContext::GetAPI();
    TEString apiStr = RendererContext::APIToString(currentAPI);

    TEString content = "; =========================================\n"
                       "; TimeEngine Project Configuration File (.ini)\n"
                       "; =========================================\n\n"
                       "[Rendering]\n"
                       "GraphicsAPI=" +
                       apiStr +
                       "\n"
                       "TargetAPI: " +
                       TEString::FromInt(static_cast<int>(currentAPI)) + "\n";

    TEFileSystem::WriteAllText(settingsPath, content);
}
