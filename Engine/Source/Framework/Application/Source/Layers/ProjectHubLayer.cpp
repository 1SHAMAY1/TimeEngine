#include "PreRequisites.h"
#include "Layers/ProjectHubLayer.hpp"
#include "Application.h"
#include "Project/Project.hpp"
#include "Project/ProjectSerializer.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "Layers/EditorLayer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Texture.hpp"

// Note: Ensure PlatformUtils.hpp is implemented for Windows/Project Folder picking

static void DrawUI_Title(const TEString &text, const TEVector4 &color = TEVector4(1, 1, 1, 1))
{
    TimeGUI::PushFont(TimeGUI::GetDefaultFont()); // Assuming default font for now, ideally use a Large Font
    TimeGUI::TextColored(color, text);
    TimeGUI::PopFont();
}

ProjectHubLayer::ProjectHubLayer() : Layer("ProjectHubLayer")
{
    // Default path to where new projects will be created
    m_NewProjectPath = PlatformUtils::GetEngineRootDirectory() / "Projects";
}

ProjectHubLayer::~ProjectHubLayer() {}

// Helper to find projects in a directory
static TEArray<TEString> ScanForProjects(const TEString &directory)
{
    if (!TEFileSystem::Exists(directory))
        return {};

    return TEFileSystem::GetFiles(directory, ".teproj", true);
}

void ProjectHubLayer::OnAttach()
{
    SetDarkThemeColors();
    UIIconAtlas::Get().Initialize();
    LoadRecentProjects();
    ScanTemplates();

    // Load Branding
    if (TEFileSystem::Exists("Resources/Branding/TimeEngineIcon.png"))
        m_LogoIcon = CreateRef<Texture>("Resources/Branding/TimeEngineIcon.png");
    else if (TEFileSystem::Exists("e:/TimeEngine/Resources/Branding/TimeEngineIcon.png"))
        m_LogoIcon = CreateRef<Texture>("e:/TimeEngine/Resources/Branding/TimeEngineIcon.png");

    // Use custom project thumbnail if available, or fallback to SceneIcon
    if (TEFileSystem::Exists("Resources/Editor/Icons/Assets/Core/SceneIcon.png"))
        m_ProjectIcon = CreateRef<Texture>("Resources/Editor/Icons/Assets/Core/SceneIcon.png");
    else if (TEFileSystem::Exists("e:/TimeEngine/Resources/Editor/Icons/Assets/Core/SceneIcon.png"))
        m_ProjectIcon = CreateRef<Texture>("e:/TimeEngine/Resources/Editor/Icons/Assets/Core/SceneIcon.png");
}

void ProjectHubLayer::OnDetach() {}

void ProjectHubLayer::OnUpdate(Timestep ts) { (void)ts; }

void ProjectHubLayer::OnEvent(Event &event) {}

void ProjectHubLayer::OnTimeGUIRender()
{
    // Fullscreen dockspace-like window for the Hub
    TimeGUIViewport viewport = TimeGUI::GetMainViewport();
    TimeGUI::SetNextWindowPos(viewport.Pos);
    TimeGUI::SetNextWindowSize(viewport.Size);
    TimeGUI::SetNextWindowViewport(viewport.ID);

    TimeGUIWindowFlags window_flags = TimeGUIWindowFlags_NoDocking | TimeGUIWindowFlags_NoTitleBar |
                                      TimeGUIWindowFlags_NoCollapse | TimeGUIWindowFlags_NoResize |
                                      TimeGUIWindowFlags_NoMove;

    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowRounding, 0.0f);
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowBorderSize, 0.0f);
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(0.0f, 0.0f));

    TimeGUI::Begin("ProjectHubDockSpace", nullptr, window_flags);

    TimeGUI::PopStyleVar(3);

    // --- Layout Splitting ---
    // Left Sidebar (240px) | Main Content (Rest)
    const float sidebarWidth = 240.0f;

    // --- Left Sidebar ---
    TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.10f, 0.105f, 0.12f, 1.0f));
    TimeGUI::BeginChild("Sidebar", TEVector2(sidebarWidth, 0), false);

    TimeGUI::Spacing();
    TimeGUI::Spacing();
    TimeGUI::Indent(18.0f);

    if (m_LogoIcon && m_LogoIcon->GetRendererID() != 0)
    {
        TimeGUI::Image((TimeGUITextureID)(uint64_t)m_LogoIcon->GetRendererID(), TEVector2(48, 48));
        TimeGUI::SameLine(0, 12.0f);
    }

    TimeGUI::TextColored(TEVector4(0.95f, 0.96f, 0.98f, 1.0f), "TIME ENGINE");

    TimeGUI::Unindent(18.0f);
    TimeGUI::Spacing();
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Spacing();
    TimeGUI::Spacing();

    float btnHeight = 42.0f;

    // Navigation Buttons
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FramePadding, TEVector2(16, 12));
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 6.0f);

    auto drawNavButton = [&](const TEString &label, HubView view)
    {
        bool active = m_CurrentView == view;
        float availW = TimeGUI::GetContentRegionAvail().x;
        float btnW = Max(120.0f, availW - 20.0f);
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + 10.0f);
        TEVector2 btnPos = TimeGUI::GetCursorScreenPos();

        if (active)
        {
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.18f, 0.20f, 0.26f, 0.95f));
            TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.22f, 0.26f, 0.34f, 1.0f));
            TimeGUI::PushStyleColor(TimeGUICol_ButtonActive, TEVector4(0.16f, 0.18f, 0.24f, 1.0f));
            TimeGUI::PushStyleColor(TimeGUICol_Text, TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
            TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameBorderSize, 1.0f);

            if (TimeGUI::Button(label, TEVector2(btnW, btnHeight)))
                m_CurrentView = view;

            // Draw left Chrono Cyan accent bar for active navigation item
            auto dl = TimeGUI::GetWindowDrawList();
            dl.AddRectFilled(TEVector2(btnPos.x, btnPos.y + 4.0f),
                             TEVector2(btnPos.x + 3.0f, btnPos.y + btnHeight - 4.0f),
                             0xFFFEBE38, 2.0f);

            TimeGUI::PopStyleVar();
            TimeGUI::PopStyleColor(4);
        }
        else
        {
            TEString invisId = "##Nav_" + label;
            if (TimeGUI::InvisibleButton(invisId, TEVector2(btnW, btnHeight)))
                m_CurrentView = view;

            bool hovered = TimeGUI::IsItemHovered();
            auto dl = TimeGUI::GetWindowDrawList();
            if (hovered)
            {
                dl.AddRectFilled(btnPos, TEVector2(btnPos.x + btnW, btnPos.y + btnHeight),
                                 TIMEGUI_COL32(36, 40, 52, 160), 6.0f);
            }
            TEVector2 textSz = TimeGUI::CalcTextSize(label);
            TEVector2 textPos(btnPos.x + 14.0f, btnPos.y + (btnHeight - textSz.y) * 0.5f);
            dl.AddText(textPos, hovered ? TIMEGUI_COL32(235, 240, 248, 255) : TIMEGUI_COL32(175, 182, 196, 255),
                       label);
        }
    };

    drawNavButton("Recent Projects", HubView::RecentProjects);
    TimeGUI::Spacing();
    drawNavButton("Create New Project", HubView::CreateNew);

    TimeGUI::PopStyleVar(2);

    TimeGUI::EndChild();
    TimeGUI::PopStyleColor();

    TimeGUI::SameLine(0.0f, 0.0f);

    // --- Main Content Area ---
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(24.0f, 24.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.12f, 0.125f, 0.14f, 1.0f));
    TimeGUI::BeginChild("MainContent", TEVector2(0, 0), false);
    TimeGUI::Dummy(TEVector2(0.0f, 14.0f));
    TimeGUI::Indent(24.0f);

    TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(12, 16));

    if (m_CurrentView == HubView::RecentProjects)
    {
        UI_DrawProjectsList();
    }
    else if (m_CurrentView == HubView::CreateNew)
    {
        UI_DrawCreateProjectView();
    }

    TimeGUI::PopStyleVar();
    TimeGUI::EndChild();
    TimeGUI::PopStyleColor();
    TimeGUI::PopStyleVar();

    TimeGUI::End(); // Root

    if (!m_ProjectToOpen.empty())
    {
        OpenProject(m_ProjectToOpen);
        m_ProjectToOpen = "";
    }
}

void ProjectHubLayer::UI_DrawProjectsList()
{
    static TEString s_SearchFilter = "";

    // Header Title and Action Bar
    TimeGUI::TextColored(TEVector4(0.96f, 0.97f, 1.0f, 1.0f), "Recent Projects");
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%zu)", m_RecentProjects.Size());

    TimeGUI::SameLine(0, 24.0f);
    TimeGUI::SetNextItemWidth(220.0f);
    TimeGUI::InputTextWithHint("##HubSearch", "Filter projects...", s_SearchFilter);

    TimeGUI::SameLine(0, 16.0f);
    bool browseClicked = EditorUtils::PrimaryButton("    Browse Directory...", TEVector2(170.0f, 26.0f));
    {
        TEVector2 bMin = TimeGUI::GetItemRectMin();
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/FolderIcon", TEVector2(bMin.x + 8.0f, bMin.y + 5.0f),
                                    TEVector2(bMin.x + 24.0f, bMin.y + 21.0f));
    }
    if (browseClicked)
    {
        TEString folder = PlatformUtils::OpenFolder("");
        if (!folder.empty())
        {
            auto projects = ScanForProjects(folder);
            for (const auto &p : projects)
            {
                if (!m_RecentProjects.Contains(p))
                {
                    m_RecentProjects.Add(p);
                }
            }
            SaveRecentProjects();
        }
    }

    TimeGUI::SameLine(0, 10.0f);
    if (EditorUtils::SuccessButton("+ New Project", TEVector2(130.0f, 26.0f)))
    {
        m_CurrentView = HubView::CreateNew;
    }

    TimeGUI::Separator();
    TimeGUI::Spacing();

    if (m_RecentProjects.empty())
    {
        TimeGUI::TextDisabled(
            "No recent projects found. Click '+ New Project' or 'Browse Directory...' to get started.");
    }
    else
    {
        float cardWidth = 320.0f;
        float cardHeight = 96.0f;
        float padding = 16.0f;

        float panelWidth = TimeGUI::GetContentRegionAvail().x;
        float currentX = 0.0f;

        TEString filterLower = s_SearchFilter.ToLower();

        for (const auto &path : m_RecentProjects)
        {
            TEString filename = path.GetStem();
            if (!filterLower.empty() && !filename.ToLower().Contains(filterLower) &&
                !path.ToLower().Contains(filterLower))
                continue;

            if (currentX + cardWidth > panelWidth && currentX > 0.0f)
            {
                currentX = 0.0f;
            }
            else if (currentX > 0.0f)
            {
                TimeGUI::SameLine(0, padding);
            }

            bool hovered = false;
            TEVector2 pos = TimeGUI::GetCursorScreenPos();
            TEVector2 size(cardWidth, cardHeight);

            if (TimeGUI::BeginProjectCard(path, size, hovered))
            {
                m_ProjectToOpen = path;
            }

            // Clip all drawings strictly to the card's rounded boundary
            auto drawList = TimeGUI::GetWindowDrawList();
            drawList.PushClipRect(pos, TEVector2(pos.x + size.x - 4.0f, pos.y + size.y - 2.0f), true);

            // Icon background backing
            TEVector2 iconSize(44, 44);
            TEVector2 iconPos(pos.x + 12.0f, pos.y + 12.0f);

            drawList.AddRectFilled(iconPos, TEVector2(iconPos.x + iconSize.x, iconPos.y + iconSize.y),
                                   TimeGUI::GetColorU32(TEColor(0.09f, 0.11f, 0.14f, 1.0f)), 6.0f);
            drawList.AddRect(iconPos, TEVector2(iconPos.x + iconSize.x, iconPos.y + iconSize.y),
                             TimeGUI::GetColorU32(TEColor(0.19f, 0.21f, 0.27f, 0.78f)), 6.0f);

            if (m_ProjectIcon && m_ProjectIcon->GetRendererID() != 0)
            {
                drawList.AddImage((TimeGUITextureID)(uint64_t)m_ProjectIcon->GetRendererID(),
                                  TEVector2(iconPos.x + 2, iconPos.y + 2),
                                  TEVector2(iconPos.x + iconSize.x - 2, iconPos.y + iconSize.y - 2));
            }
            else
            {
                UIIconAtlas::Get().DrawIcon(drawList, "Assets/Core/SceneIcon",
                                            TEVector2(iconPos.x + 6, iconPos.y + 6),
                                            TEVector2(iconPos.x + iconSize.x - 6, iconPos.y + iconSize.y - 6));
            }

            // Text inside card with clean ellipsis formatting
            TEString dirPath = path.GetParentPath();
            if (dirPath.Length() > 24)
                dirPath = "..." + dirPath.Substr(dirPath.Length() - 21);

            float textX = pos.x + 66.0f;
            drawList.AddText(TEVector2(textX, pos.y + 12.0f),
                             TimeGUI::GetColorU32(TEVector4(0.95f, 0.96f, 0.98f, 1.0f)), filename.c_str());

            drawList.AddText(TEVector2(textX, pos.y + 34.0f),
                             TimeGUI::GetColorU32(TEVector4(0.55f, 0.58f, 0.65f, 1.0f)), dirPath.c_str());

            // Badge at bottom of card
            TEVector2 badgePos(textX, pos.y + 58.0f);
            TEVector2 badgeSize(96.0f, 20.0f);
            drawList.AddRectFilled(badgePos, TEVector2(badgePos.x + badgeSize.x, badgePos.y + badgeSize.y),
                                   TimeGUI::GetColorU32(TEColor(0.12f, 0.16f, 0.20f, 0.86f)), 4.0f);
            drawList.AddText(TEVector2(badgePos.x + 8.0f, badgePos.y + 3.0f),
                             TimeGUI::GetColorU32(TEColor(0.47f, 0.63f, 0.82f, 1.0f)), "TimeEngine 2D");

            drawList.PopClipRect();

            TimeGUI::EndProjectCard();

            currentX += cardWidth + padding;
        }
    }
}

static bool CopyDirectoryRecursive(const TEString &source, const TEString &destination)
{
    if (!TEFileSystem::Exists(source))
        return false;

    if (!TEFileSystem::Exists(destination))
        TEFileSystem::CreateDirectories(destination);

    auto dirs = TEFileSystem::GetDirectories(source, true);
    for (const auto &d : dirs)
    {
        TEString rel = d;
        if (rel.StartsWith(source))
        {
            rel = rel.Mid(source.Length());
            if (rel.StartsWith("/") || rel.StartsWith("\\"))
                rel = rel.Mid(1);
        }
        TEFileSystem::CreateDirectories(destination / rel);
    }

    auto files = TEFileSystem::GetFiles(source, "", true);
    for (const auto &f : files)
    {
        TEString rel = f;
        if (rel.StartsWith(source))
        {
            rel = rel.Mid(source.Length());
            if (rel.StartsWith("/") || rel.StartsWith("\\"))
                rel = rel.Mid(1);
        }
        TEFileSystem::CreateDirectories((destination / rel).GetParentPath());
        TEFileSystem::CopyFile(f, destination / rel, true);
    }

    return true;
}

void ProjectHubLayer::ScanTemplates()
{
    m_DiscoveredTemplates.Clear();

    TEArray<TEString> searchPaths = {"Resources/Templates", "e:/TimeEngine/Resources/Templates",
                                     TEFileSystem::GetCurrentWorkingDirectory() / "Resources" / "Templates"};

    TEString validTemplateRoot = "";
    for (const auto &root : searchPaths)
    {
        if (TEFileSystem::Exists(root) && TEFileSystem::IsDirectory(root))
        {
            validTemplateRoot = root;
            break;
        }
    }

    if (validTemplateRoot.IsEmpty())
        return;

    auto subDirs = TEFileSystem::GetDirectories(validTemplateRoot, false);
    for (const auto &dir : subDirs)
    {
        auto projFiles = TEFileSystem::GetFiles(dir, ".teproj", false);
        if (!projFiles.IsEmpty())
        {
            ProjectTemplateInfo info;
            info.Path = dir;
            info.FolderName = dir.GetFilename();
            info.Name = info.FolderName;

            // Load template metadata to extract friendly name and start scene without activating it
            TERef<Project> tempProj = CreateRef<Project>();
            ProjectSerializer serializer(tempProj);
            if (serializer.Deserialize(projFiles[0]))
            {
                if (!tempProj->GetConfig().Name.IsEmpty())
                    info.Name = tempProj->GetConfig().Name;
                info.StartScene = tempProj->GetConfig().StartScene;
            }

            m_DiscoveredTemplates.Add(info);
        }
    }
}

void ProjectHubLayer::UI_DrawCreateProjectView()
{
    TimeGUI::Text("Create New Project");
    TimeGUI::Separator();
    TimeGUI::Spacing();

    // -- Template Selection --
    TimeGUI::Text("Choose Template");
    TimeGUI::Spacing();

    // 0 = Empty Project
    bool isEmpty = (m_SelectedTemplateIndex == 0);
    if (TimeGUI::RadioButton("Empty Project (Blank Canvas)", isEmpty))
    {
        m_SelectedTemplateIndex = 0;
        if (m_NewProjectName.StartsWith("2D_") || m_NewProjectName.EndsWith("_Game"))
            m_NewProjectName = "NewProject";
    }

    // Dynamic discovered templates parsed directly from Resources/Templates/
    for (size_t i = 0; i < m_DiscoveredTemplates.Num(); ++i)
    {
        const auto &tpl = m_DiscoveredTemplates[i];
        bool isSelected = (m_SelectedTemplateIndex == (int)(i + 1));

        TEString radioLabel = tpl.Name + " Template (" + tpl.FolderName + ")";
        if (TimeGUI::RadioButton(radioLabel.c_str(), isSelected))
        {
            m_SelectedTemplateIndex = (int)(i + 1);
            m_NewProjectName = tpl.FolderName + "_Game";
        }
    }

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Spacing();

    // -- Project Details Form --

    // Name
    TimeGUI::Text("Project Name");
    TimeGUI::SetNextItemWidth(400.0f);
    TimeGUI::InputText("##project_name", m_NewProjectName);

    TimeGUI::Spacing();

    // Location
    TimeGUI::Text("Location");
    TimeGUI::SetNextItemWidth(400.0f);
    TimeGUI::InputText("##project_path", m_NewProjectPath);
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("...", TEVector2(34.0f, 26.0f)))
    {
        // Use Platform Utils to pick folder
        TEString folder = PlatformUtils::OpenFolder(m_NewProjectPath);
        if (!folder.empty())
        {
            m_NewProjectPath = folder;
        }
    }

    TimeGUI::Spacing();
    TimeGUI::Spacing();

    // Thumbnail
    TimeGUI::Text("Thumbnail (Optional)");
    TimeGUI::SetNextItemWidth(400.0f);
    static TEString thumbnailPath;
    TimeGUI::InputText("##thumbnail_path", thumbnailPath);
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("...##thumb", TEVector2(34.0f, 26.0f)))
    {
        TEString file = PlatformUtils::OpenFile("Image Files\0*.png;*.jpg;*.jpeg\0");
        if (!file.empty())
        {
            thumbnailPath = file;
        }
    }

    TimeGUI::Spacing();
    TimeGUI::Spacing();

    // Preview Result
    TimeGUI::TextDisabled("Project will be created at: %s\\%s", m_NewProjectPath.c_str(), m_NewProjectName.c_str());

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Spacing();

    if (EditorUtils::SuccessButton("Create Project", TEVector2(150, 40)))
    {
        CreateProject(m_NewProjectName, m_NewProjectPath, thumbnailPath);
    }
}

void ProjectHubLayer::CreateProject(const TEString &name, const TEString &path, const TEString &thumbnailPath)
{
    TEString projectPath = path / name;
    if (TEFileSystem::Exists(projectPath))
    {
        TE_CORE_WARN("Project directory already exists: {0}", projectPath.c_str());
        return;
    }

    if (m_SelectedTemplateIndex > 0 && (size_t)(m_SelectedTemplateIndex - 1) < m_DiscoveredTemplates.Num())
    {
        const auto &selectedTpl = m_DiscoveredTemplates[m_SelectedTemplateIndex - 1];
        TEString templateDir = selectedTpl.Path;

        if (TEFileSystem::Exists(templateDir))
        {
            TE_CORE_INFO("Creating project from parsed template: {0} -> {1}", templateDir.c_str(), projectPath.c_str());
            CopyDirectoryRecursive(templateDir, projectPath);

            // Find copied .teproj file and rename to <name>.teproj
            auto teprojFiles = TEFileSystem::GetFiles(projectPath, ".teproj", false);
            TEString finalProjFile = projectPath / (name + ".teproj");
            if (!teprojFiles.IsEmpty())
            {
                if (teprojFiles[0] != finalProjFile)
                {
                    TEFileSystem::CopyFile(teprojFiles[0], finalProjFile, true);
                    TEFileSystem::Remove(teprojFiles[0]);
                }
            }

            // Load project and update name & thumbnail
            TERef<Project> loadedProj = Project::Load(finalProjFile);
            if (loadedProj)
            {
                loadedProj->GetConfig().Name = name;
                if (!thumbnailPath.empty())
                    loadedProj->GetConfig().ThumbnailPath = thumbnailPath;
                Project::SaveActive(finalProjFile);
            }

            m_ProjectToOpen = finalProjFile;
            return;
        }
    }

    // Default Blank Project fallback
    TEFileSystem::CreateDirectories(projectPath);
    TEFileSystem::CreateDirectories(projectPath / "Assets");
    TEFileSystem::CreateDirectories(projectPath / "Assets" / "Scenes");
    TEFileSystem::CreateDirectories(projectPath / "Scripts");

    // Create default MainScene.tescene
    TEString mainScenePath = projectPath / "Assets" / "Scenes" / "MainScene.tescene";
    auto mainScene = CreateRef<Scene>();
    mainScene->SetName("MainScene");
    mainScene->SetAssetPath(mainScenePath);
    mainScene->CreateEntity("Main Camera");
    SceneSerializer serializer(mainScene);
    serializer.Serialize(mainScenePath);

    // Create Project Object
    TERef<Project> newProject = Project::New();
    ProjectConfig &config = newProject->GetConfig();
    config.Name = name;
    config.AssetDirectory = "Assets";
    config.StartScene = "Assets/Scenes/MainScene.tescene";
    if (!thumbnailPath.IsEmpty())
        config.ThumbnailPath = thumbnailPath;

    // Save .teproj
    TEString projFile = projectPath / (name + ".teproj");
    Project::SaveActive(projFile);

    // Open It
    OpenProject(projFile);
}

void ProjectHubLayer::OpenProject(const TEString &path)
{
    if (TEFileSystem::Exists(path))
    {
        // Update Recent
        // Add to Recent Projects
        m_RecentProjects.Remove(path);
        m_RecentProjects.Insert(0, path);
        SaveRecentProjects();

        // Spawn new process with project argument
        // Use Windows specific ShellExecute or CreateProcess?
        // std::system works but it blocks unless we use 'start' or OS specific calls.
        // Using shell command:

        // Get current executable path (argv[0] logic usually, or platform specific)
        // Assuming we are in Bin directory relative.
        // Actually, we can just call the executable name if it's in path, but safer to get our own module name.

        TEString exePath = PlatformUtils::GetExecutablePath();
        TEString args = "--new-instance --project \"" + path + "\"";
        TE_CORE_INFO("[ProjectHub] Spawning independent Editor process: {0} {1}", exePath.c_str(), args.c_str());

        uint32_t pid = 0;
        if (PlatformUtils::LaunchProcess(exePath, args, &pid))
        {
            TE_CORE_INFO("[ProjectHub] Editor process spawned successfully (PID: {0}). Closing Hub.", pid);
            Application::Get().Close();
        }
        else
        {
            TE_CORE_ERROR("[ProjectHub] Failed to launch editor process for project: {0}. Falling back to in-process load.", path.c_str());
            if (Project::Load(path))
            {
                Application::Get().MarkLayerForAddition(CreateRef<EditorLayer>());
                Application::Get().MarkLayerForRemoval(shared_from_this());
            }
        }
    }
    else
    {
        TE_CORE_ERROR("Project file not found: {0}", path.c_str());
    }
}

void ProjectHubLayer::LoadRecentProjects()
{
    TEString recentFile = PlatformUtils::GetEngineRootDirectory() / "Config/recent_projects.txt";
    if (!TEFileSystem::Exists(recentFile))
        return;

    TEFileSystem::ForEachLine(recentFile,
                              [this](const TEString &line)
                              {
                                  if (!line.IsEmpty() && TEFileSystem::Exists(line))
                                  {
                                      m_RecentProjects.Add(line);
                                  }
                                  return true;
                              });
}

void ProjectHubLayer::SaveRecentProjects()
{
    TEString configDir = PlatformUtils::GetEngineRootDirectory() / "Config";
    TEFileSystem::CreateDirectories(configDir);
    TEString content = "";
    for (const auto &path : m_RecentProjects)
    {
        content += path + "\n";
    }
    TEFileSystem::WriteAllText(configDir / "recent_projects.txt", content);
}

void ProjectHubLayer::SetDarkThemeColors()
{
    auto &colors = TimeGUI::GetStyle().Colors;
    auto &style = TimeGUI::GetStyle();

    // --- Style Tweaks ---
    style.WindowRounding = 4.0f; // Sharper corners for pro look
    style.FrameRounding = 3.0f;
    style.PopupRounding = 3.0f;
    style.ScrollbarRounding = 2.0f;
    style.GrabRounding = 2.0f;
    style.TabRounding = 4.0f;
    style.FramePadding = TEVector2(10, 8);
    style.ItemSpacing = TEVector2(10, 10);
    style.WindowPadding = TEVector2(0, 0);

    // --- Colors (AAA Glass Theme) ---
    style.AntiAliasedLines = true;
    style.AntiAliasedFill = true;

    // Backgrounds
    colors[TimeGUICol_WindowBg] = TEVector4{0.1f, 0.105f, 0.11f, 0.95f};
    colors[TimeGUICol_ChildBg] = TEVector4{0.12f, 0.12f, 0.14f, 0.4f};
    colors[TimeGUICol_PopupBg] = TEVector4{0.1f, 0.105f, 0.11f, 0.98f};

    // Text
    colors[TimeGUICol_Text] = TEVector4{0.95f, 0.95f, 1.0f, 1.0f};
    colors[TimeGUICol_TextDisabled] = TEVector4{0.55f, 0.58f, 0.62f, 1.0f};

    // Interactive
    colors[TimeGUICol_Header] = TEVector4{0.20f, 0.22f, 0.28f, 0.50f};
    colors[TimeGUICol_HeaderHovered] = TEVector4{0.26f, 0.30f, 0.38f, 0.75f};
    colors[TimeGUICol_HeaderActive] = TEVector4{0.20f, 0.24f, 0.30f, 0.90f};

    colors[TimeGUICol_Button] = TEVector4{0.18f, 0.20f, 0.25f, 0.90f};            // Chrono Slate idle button
    colors[TimeGUICol_ButtonHovered] = TEVector4{0.24f, 0.28f, 0.35f, 0.65f}; // Slate highlight on hover
    colors[TimeGUICol_ButtonActive] = TEVector4{0.18f, 0.22f, 0.28f, 0.90f};

    colors[TimeGUICol_FrameBg] = TEVector4{0.14f, 0.15f, 0.18f, 0.60f};
    colors[TimeGUICol_FrameBgHovered] = TEVector4{0.20f, 0.22f, 0.26f, 0.85f};
    colors[TimeGUICol_FrameBgActive] = TEVector4{0.16f, 0.18f, 0.22f, 0.95f};

    // Border
    colors[TimeGUICol_Border] = TEVector4{0.32f, 0.35f, 0.40f, 0.45f};
    style.WindowBorderSize = 0.0f;
    style.FrameBorderSize = 1.0f;

    // Accents (Neutral Slate & Bright White Caret)
    colors[TimeGUICol_InputTextCursor] = TEVector4{1.0f, 1.0f, 1.0f, 1.0f};
    colors[TimeGUICol_CheckMark] = TEVector4{1.0f, 1.0f, 1.0f, 1.0f};
    colors[TimeGUICol_SliderGrab] = TEVector4{0.48f, 0.52f, 0.60f, 1.0f};
    colors[TimeGUICol_SliderGrabActive] = TEVector4{0.92f, 0.95f, 1.00f, 1.0f};
}