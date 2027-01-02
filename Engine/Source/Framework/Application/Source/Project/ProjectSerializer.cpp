#include "PreRequisites.h"
#include "Project/ProjectSerializer.hpp"
#include "Utils/TEFileSystem.hpp"

// =============================================================================
// Project Configuration Serialization (.teproj)
// Plaintext Key-Value Descriptor Format:
//   Project: <ProjectName>
//   StartScene: <RelativePathToScene>
//   AssetDirectory: <RelativePathToAssets>
//   ScriptModulePath: <RelativePathToScriptDll>
//   ThumbnailPath: <RelativePathToThumbnailImage>
//   IconPath: <RelativePathToAppIconImage>
//   SplashImagePath: <RelativePathToSplashImage>
//   SplashVideoPath: <RelativePathToSplashVideo>
// =============================================================================

ProjectSerializer::ProjectSerializer(TERef<Project> project) : m_Project(project) {}

bool ProjectSerializer::Serialize(const TEString &filepath)
{
    auto &config = m_Project->GetConfig();

    TEString content;
    content += "Project: " + config.Name + "\n";
    content += "StartScene: " + config.StartScene + "\n";
    content += "AssetDirectory: " + config.AssetDirectory + "\n";
    content += "ScriptModulePath: " + config.ScriptModulePath + "\n";
    content += "ThumbnailPath: " + config.ThumbnailPath + "\n";
    content += "IconPath: " + config.IconPath + "\n";
    content += "SplashImagePath: " + config.SplashImagePath + "\n";
    content += "SplashVideoPath: " + config.SplashVideoPath + "\n";

    if (config.SourceModule)
        content += "SourceModule: true\n";

    if (!config.EnabledPlugins.empty())
    {
        content += "Plugins: ";
        for (size_t i = 0; i < config.EnabledPlugins.size(); ++i)
        {
            content += config.EnabledPlugins[i];
            if (i + 1 < config.EnabledPlugins.size())
                content += ", ";
        }
        content += "\n";
    }

    return TEFileSystem::WriteAllText(filepath, content);
}

bool ProjectSerializer::Deserialize(const TEString &filepath)
{
    auto &config = m_Project->GetConfig();
    config.EnabledPlugins.Clear();
    config.SourceModule = false;

    return TEFileSystem::ForEachLine(filepath,
                                     [&config](const TEString &line)
                                     {
                                         if (line.StartsWith("Project: "))
                                             config.Name = line.Mid(9).Trim();
                                         else if (line.StartsWith("StartScene: "))
                                             config.StartScene = line.Mid(12).Trim();
                                         else if (line.StartsWith("AssetDirectory: "))
                                             config.AssetDirectory = line.Mid(16).Trim();
                                         else if (line.StartsWith("ScriptModulePath: "))
                                             config.ScriptModulePath = line.Mid(18).Trim();
                                         else if (line.StartsWith("ThumbnailPath: "))
                                             config.ThumbnailPath = line.Mid(15).Trim();
                                         else if (line.StartsWith("IconPath: "))
                                             config.IconPath = line.Mid(10).Trim();
                                         else if (line.StartsWith("SplashImagePath: "))
                                             config.SplashImagePath = line.Mid(17).Trim();
                                         else if (line.StartsWith("SplashVideoPath: "))
                                             config.SplashVideoPath = line.Mid(17).Trim();
                                         else if (line.StartsWith("SourceModule:"))
                                         {
                                             const TEString val = line.Mid(13).Trim();
                                             config.SourceModule =
                                                 val.Equals("true", ESearchCase::IgnoreCase) || val == "1";
                                         }
                                         else if (line.StartsWith("Plugins: "))
                                         {
                                             TEString pluginsList = line.Mid(9).Trim();
                                             auto tokens = pluginsList.Split(',');
                                             for (auto &tok : tokens)
                                             {
                                                 TEString trimmed = tok.Trim();
                                                 if (!trimmed.empty() && !config.EnabledPlugins.Contains(trimmed))
                                                 {
                                                     config.EnabledPlugins.Add(trimmed);
                                                 }
                                             }
                                         }
                                         return true;
                                     });
}
