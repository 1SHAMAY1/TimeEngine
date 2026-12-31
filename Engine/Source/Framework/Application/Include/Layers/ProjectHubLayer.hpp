#pragma once
#include "Events/Event.h"
#include "PreRequisites.h"
#include "AppWorld.hpp"
#include "GameplayUtils.hpp"

class TE_API ProjectHubLayer
{
public:
    struct TemplateVariant
    {
        TEString ScriptMode;   // TScript | Cpp | Hybrid
        bool IsMultiplayer = false;
        TEString RelativePath; // Nested subfolder relative to template root
        TEString ResolvedPath; // Full directory path on disk
        TEString TeprojPath;   // Full path to .teproj inside ResolvedPath
    };

    struct ProjectTemplateInfo
    {
        int32_t FormatVersion = 1;
        TEString Name;
        TEString FolderName;
        TEString Path;
        TEString BasePath;         // Optional shared base subfolder relative to template root
        TEString ResolvedBasePath; // Full directory path to shared base folder on disk
        TEString DefaultVariantPath;
        TEString StartScene;
        TEString Description;
        TEString Category = "Template";
        TEString DefaultScriptMode = "TScript";
        TEArray<TEString> SupportedScriptModes;
        bool IsMultiplayer = false;
        bool SupportsMultiplayer = false;
        TEString MultiplayerAuthority = "ListenServer"; // ListenServer | DedicatedServer
        TEString ThumbnailPath;
        TEString IconPath;
        TEArray<TemplateVariant> Variants;

        const TemplateVariant *FindVariant(const TEString &scriptMode, bool isMultiplayer) const
        {
            for (size_t i = 0; i < Variants.Num(); ++i)
            {
                if (Variants[i].ScriptMode.Equals(scriptMode, ESearchCase::IgnoreCase) &&
                    Variants[i].IsMultiplayer == isMultiplayer)
                {
                    return &Variants[i];
                }
            }
            return nullptr;
        }
    };

    ProjectHubLayer();
    ~ProjectHubLayer();

    static AppScreenComponent BuildScreen(TERef<ProjectHubLayer> self = nullptr);
    static bool ParseTemplateInfoFile(const TEString &teinfoPath, ProjectTemplateInfo &outInfo);
    static void ScanTemplateDirectory(const TEString &templateRoot, TEArray<ProjectTemplateInfo> &outTemplates);

    void OnAttach();
    void OnDetach();
    void OnUpdate(Timestep ts);
    void OnTimeGUIRender();
    void OnEvent(Event &event);

private:
    enum class HubView
    {
        RecentProjects,
        CreateNew
    };

    void UI_DrawProjectsList();
    void UI_DrawCreateProjectView();

    void CreateProject(const TEString &name, const TEString &path, const TEString &thumbnailPath = "");
    void OpenProject(const TEString &path);
    TERef<class Texture> GetOrLoadPreviewTexture(const TEString &teprojPath, const TEString &projectDir,
                                                 const TEString &preferredRelPath, const TEString &fallbackRelPath);

    // Styles
    void SetDarkThemeColors();

    // Persistence
    void LoadRecentProjects();
    void SaveRecentProjects();
    void ScanTemplates();
    void ApplySelectedTemplateDefaults();

private:
    TEArray<TEString> m_RecentProjects;
    TEArray<ProjectTemplateInfo> m_DiscoveredTemplates;
    TEMap<TEString, TERef<class Texture>> m_PreviewTextureCache;
    TESet<TEString> m_MissingPreviewPaths;
    HubView m_CurrentView = HubView::RecentProjects;
    int m_SelectedTemplateIndex = 1; // 0 = Empty, 1..N = Discovered templates

    TEString m_NewProjectName = "NewProject";
    TEString m_NewProjectPath;
    TEString m_NewProjectThumbnailPath;
    TEString m_SelectedScriptMode = "TScript"; // TScript | Cpp | Hybrid (wizard-only)
    bool m_NewProjectMultiplayer = false;      // wizard-only
    int32_t m_NewProjectAuthority = 0;         // 0 = ListenServer, 1 = DedicatedServer (wizard-only)

    // UI Resources
    TERef<class Texture> m_LogoIcon;
    TERef<class Texture> m_ProjectIcon;

    TEString m_ProjectToOpen;
};
