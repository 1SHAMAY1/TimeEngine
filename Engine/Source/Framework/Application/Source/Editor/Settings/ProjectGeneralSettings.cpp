#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "Project/ProjectSerializer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"

static void DrawProjectGeneralSettings()
{
    auto activeProject = Project::GetActive();
    if (!activeProject)
    {
        TimeGUI::TextMuted("No active project loaded.");
        return;
    }

    auto &config = activeProject->GetConfig();

    TimeGUIToolkit::SectionHeader("Project Information");
    TimeGUI::InputText("Project Name", config.Name);

    TimeGUI::Spacing(4.0f);
    TimeGUIToolkit::SectionHeader("Startup & Paths");

    const float pathFieldW = Max(140.0f, TimeGUI::GetAvailableRegion().x - 86.0f);

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Start Scene", config.StartScene, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##StartScene", TEVector2(76.0f, 28.0f)))
        {
            TEString file =
                PlatformUtils::OpenFile("TimeEngine Scene Asset (*.teasset)\0*.teasset\0All Files (*.*)\0*.*\0");
            if (!file.IsEmpty())
                config.StartScene = file;
        }
    }

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Asset Directory", config.AssetDirectory, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##AssetDir", TEVector2(76.0f, 28.0f)))
        {
            TEString folder = PlatformUtils::OpenFolder(Project::GetProjectDirectory());
            if (!folder.IsEmpty())
                config.AssetDirectory = folder;
        }
    }

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Script Module", config.ScriptModulePath, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##ScriptModule", TEVector2(76.0f, 28.0f)))
        {
            TEString file = PlatformUtils::OpenFile("Dynamic Library (*.dll)\0*.dll\0All Files (*.*)\0*.*\0");
            if (!file.IsEmpty())
                config.ScriptModulePath = file;
        }
    }

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Thumbnail Path", config.ThumbnailPath, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##Thumbnail", TEVector2(76.0f, 28.0f)))
        {
            TEString file = PlatformUtils::OpenFile("Image Files (*.png;*.jpg)\0*.png;*.jpg\0All Files (*.*)\0*.*\0");
            if (!file.IsEmpty())
                config.ThumbnailPath = file;
        }
    }

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Icon Path", config.IconPath, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##AppIcon", TEVector2(76.0f, 28.0f)))
        {
            TEString file = PlatformUtils::OpenFile(
                "Icon / Image Files (*.png;*.ico;*.jpg)\0*.png;*.ico;*.jpg\0All Files (*.*)\0*.*\0");
            if (!file.IsEmpty())
                config.IconPath = file;
        }
    }

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Splash Image", config.SplashImagePath, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##SplashImage", TEVector2(76.0f, 28.0f)))
        {
            TEString file = PlatformUtils::OpenFile("Image Files (*.png;*.jpg)\0*.png;*.jpg\0All Files (*.*)\0*.*\0");
            if (!file.IsEmpty())
                config.SplashImagePath = file;
        }
    }

    if (ScopedRow row{6.0f, 28.0f, UIAlign::Center})
    {
        TimeGUI::InputText("Splash Video", config.SplashVideoPath, UIDimension::Px(pathFieldW));
        if (TimeGUI::Button("Browse##SplashVideo", TEVector2(76.0f, 28.0f)))
        {
            TEString file =
                PlatformUtils::OpenFile("Video Files (*.mp4;*.webm;*.mov)\0*.mp4;*.webm;*.mov\0All Files (*.*)\0*.*\0");
            if (!file.IsEmpty())
                config.SplashVideoPath = file;
        }
    }

    TimeGUI::Spacing(6.0f);
    TimeGUI::Separator();
    TimeGUI::Spacing(4.0f);

    if (EditorUtils::SuccessIconButton("Save Project Settings", "UI/SaveIcon", TEVector2(190.0f, 28.0f)))
    {
        TEString projPath = Project::GetProjectFilePath();
        if (projPath.IsEmpty())
            projPath = Project::GetProjectDirectory() / (config.Name + ".teproj");
        Project::SaveActive(projPath);
    }
}

static SettingsPageComponent BuildProjectGeneralSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.General";
    page.Category = "Project";
    page.DisplayName = "General";
    page.Tooltip = "Active project name, startup scene, asset root, script module, and thumbnail";
    page.Order = 10;
    page.CustomDrawFn = DrawProjectGeneralSettings;
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectGeneralSettings, BuildProjectGeneralSettingsPage);
