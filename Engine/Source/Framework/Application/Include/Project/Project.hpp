#pragma once
#include "Log.h"
#include "EngineTypes/TEString.hpp"

struct ProjectConfig
{
    TEString Name = "Untitled";
    TEString StartScene;
    TEString AssetDirectory;
    TEString ScriptModulePath;
    TEString ThumbnailPath;
    TEString IconPath;
    TEString SplashImagePath;
    TEString SplashVideoPath;
    TEArray<TEString> EnabledPlugins;
    bool SourceModule = false;
};

class TE_API Project
{
public:
    static const TEString &GetProjectDirectory()
    {
        static TEString s_Empty = "";
        if (!s_ActiveProject)
            return s_Empty;
        return s_ActiveProject->m_ProjectDirectory;
    }

    static const TEString &GetProjectFilePath()
    {
        static TEString s_Empty = "";
        if (!s_ActiveProject)
            return s_Empty;
        return s_ActiveProject->m_ProjectFilePath;
    }

    static TEString GetAssetDirectory()
    {
        if (!s_ActiveProject)
            return "Assets";
        if (s_ActiveProject->m_Config.AssetDirectory.IsAbsolute())
            return s_ActiveProject->m_Config.AssetDirectory;
        return s_ActiveProject->m_ProjectDirectory / s_ActiveProject->m_Config.AssetDirectory;
    }

    ProjectConfig &GetConfig() { return m_Config; }

    static ProjectConfig &GetActiveConfig()
    {
        TE_CORE_ASSERT(s_ActiveProject, "No active project!");
        return s_ActiveProject->m_Config;
    }

    static TERef<Project> GetActive() { return s_ActiveProject; }

    static TERef<Project> New();
    static TERef<Project> Load(const TEString &path);
    static bool SaveActive(const TEString &path);

    static bool LoadProjectSettings();
    static void SaveProjectSettings();
    static void RegisterStartupAudioBuses();

private:
    ProjectConfig m_Config;
    TEString m_ProjectDirectory;
    TEString m_ProjectFilePath;

    inline static TERef<Project> s_ActiveProject;
};
