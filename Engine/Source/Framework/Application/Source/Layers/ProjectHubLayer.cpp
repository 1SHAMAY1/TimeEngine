#include "PreRequisites.h"
#include "Layers/ProjectHubLayer.hpp"
#include "Application.hpp"
#include "Project/Project.hpp"
#include "Project/ProjectSerializer.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "Layers/EditorLayer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"
#include "EditorUtils.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/ECS/UICaptureSystem.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Texture.hpp"

// Note: Ensure PlatformUtils.hpp is implemented for Windows/Project Folder picking

static void DrawUI_Title(const TEString &text, const TEVector4 &color = TEVector4(1, 1, 1, 1))
{
    TimeGUI::TextColored(TEColor(color.x, color.y, color.z, color.w), text);
}

ProjectHubLayer::ProjectHubLayer()
{
    // Default path to where new projects will be created
    m_NewProjectPath = PlatformUtils::GetEngineRootDirectory() / "Projects";
}

ProjectHubLayer::~ProjectHubLayer() {}

AppScreenComponent ProjectHubLayer::BuildScreen(TERef<ProjectHubLayer> self)
{
    if (!self)
        self = CreateRef<ProjectHubLayer>();

    AppScreenComponent screen;
    screen.Id = "ProjectHubLayer";
    screen.Priority = 10;
    screen.OnAttachFn = [self]() { self->OnAttach(); };
    screen.OnDetachFn = [self]() { self->OnDetach(); };
    screen.OnUpdateFn = [self](Timestep ts) { self->OnUpdate(ts); };
    screen.OnTimeGUIRenderFn = [self]() { self->OnTimeGUIRender(); };
    screen.OnEventFn = [self](Event &e) { self->OnEvent(e); };
    return screen;
}

TE_REGISTER_APP_SCREEN(ProjectHubLayer, "ProjectHubLayer", []() { return ProjectHubLayer::BuildScreen(); })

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

    // Load Branding from engine root (no hardcoded absolute drive paths)
    const TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    if (TEFileSystem::Exists("Resources/Branding/TimeEngineIcon.png"))
        m_LogoIcon = CreateRef<Texture>("Resources/Branding/TimeEngineIcon.png");
    else if (!engineRoot.IsEmpty() && TEFileSystem::Exists(engineRoot / "Resources/Branding/TimeEngineIcon.png"))
        m_LogoIcon = CreateRef<Texture>(engineRoot / "Resources/Branding/TimeEngineIcon.png");

    // Default project icon
    if (TEFileSystem::Exists("Resources/Editor/Icons/Assets/Core/SceneIcon.png"))
        m_ProjectIcon = CreateRef<Texture>("Resources/Editor/Icons/Assets/Core/SceneIcon.png");
    else if (!engineRoot.IsEmpty() &&
             TEFileSystem::Exists(engineRoot / "Resources/Editor/Icons/Assets/Core/SceneIcon.png"))
        m_ProjectIcon = CreateRef<Texture>(engineRoot / "Resources/Editor/Icons/Assets/Core/SceneIcon.png");

    UICaptureTargetDesc hubTarget;
    hubTarget.TargetId = "screen/ProjectHub";
    hubTarget.Category = EUICaptureCategory::Screen;
    hubTarget.Description = "Project Hub launcher screen";
    hubTarget.EnumerateSubStatesFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> views;
        views.Add("RecentProjects");
        views.Add("CreateNewProject");
        return views;
    };
    hubTarget.PrepareFn = [this](const TEString &subState) -> bool
    {
        if (subState.Equals("CreateNewProject", ESearchCase::IgnoreCase) ||
            subState.Equals("CreateNew", ESearchCase::IgnoreCase))
            m_CurrentView = HubView::CreateNew;
        else
            m_CurrentView = HubView::RecentProjects;
        return true;
    };
    hubTarget.RestoreFn = [this]() { m_CurrentView = HubView::RecentProjects; };
    EditorWorld::RegisterCaptureTarget(hubTarget);
}

void ProjectHubLayer::OnDetach()
{
    EditorWorld::UnregisterCaptureTarget("screen/ProjectHub");
    m_PreviewTextureCache.Clear();
    m_MissingPreviewPaths.Clear();
    m_LogoIcon.Reset();
    m_ProjectIcon.Reset();
}

TERef<Texture> ProjectHubLayer::GetOrLoadPreviewTexture(const TEString &teprojPath, const TEString &projectDir,
                                                        const TEString &preferredRelPath,
                                                        const TEString &fallbackRelPath)
{
    TEString cacheKey = teprojPath.IsEmpty() ? (projectDir + "|" + preferredRelPath) : teprojPath;
    if (auto *cached = m_PreviewTextureCache.Find(cacheKey))
        return *cached;
    if (m_MissingPreviewPaths.Contains(cacheKey))
        return nullptr;

    auto resolveCandidate = [&](const TEString &raw) -> TEString
    {
        if (raw.IsEmpty())
            return "";
        if (raw.IsAbsolute() && TEFileSystem::Exists(raw))
            return raw;
        if (!projectDir.IsEmpty())
        {
            const TEString joined = projectDir / raw;
            if (TEFileSystem::Exists(joined))
                return joined;
        }
        return "";
    };

    TEString resolved = resolveCandidate(preferredRelPath);
    if (resolved.IsEmpty())
        resolved = resolveCandidate(fallbackRelPath);

    if (resolved.IsEmpty())
    {
        m_MissingPreviewPaths.Add(cacheKey);
        return nullptr;
    }

    TERef<Texture> tex = CreateRef<Texture>(resolved);
    if (!tex || tex->GetRendererID() == 0)
    {
        m_MissingPreviewPaths.Add(cacheKey);
        return nullptr;
    }
    m_PreviewTextureCache[cacheKey] = tex;
    return tex;
}

void ProjectHubLayer::OnUpdate(Timestep ts) { (void)ts; }

void ProjectHubLayer::OnEvent(Event &event) {}

void ProjectHubLayer::OnTimeGUIRender()
{
    const TEVector2 displaySize = TimeGUI::GetDisplaySize();
    WindowConfig wcfg;
    wcfg.Pos = TEVector2(0.0f, 0.0f);
    wcfg.Size = displaySize;
    wcfg.NoTitleBar = true;
    wcfg.Collapsible = false;
    wcfg.Dockable = false;
    if (ScopedWindow win{"ProjectHubDockSpace", wcfg})
    {
        const UITheme theme = TimeGUI::GetTheme();
        const float sidebarWidth = 240.0f;

        if (ScopedRow rootRow{0.0f})
        {
            if (ScopedPanel sidebar{"Sidebar", TEVector2(sidebarWidth, displaySize.y), true})
            {
                TimeGUI::Spacing(12.0f);
                if (ScopedRow brandRow{12.0f})
                {
                    if (m_LogoIcon && m_LogoIcon->GetRendererID() != 0)
                        TimeGUI::Image(static_cast<TimeGUITextureID>(m_LogoIcon->GetRendererID()),
                                       TEVector2(48.0f, 48.0f));
                    TimeGUI::TextColored(theme.TextPrimary, "TIME ENGINE");
                }

                TimeGUI::Separator();
                TimeGUI::Spacing(16.0f);

                const float btnHeight = 42.0f;
                auto drawNavButton = [&](const TEString &label, HubView view)
                {
                    const bool active = (m_CurrentView == view);
                    ButtonConfig navCfg;
                    navCfg.Width = UIDimension::Px(sidebarWidth - 24.0f);
                    navCfg.Height = UIDimension::Px(btnHeight);
                    navCfg.Primary = active;
                    if (TimeGUI::Button(label, navCfg))
                        m_CurrentView = view;

                    if (active)
                    {
                        const TEVector4 r = TimeGUI::GetItemRect();
                        TimeGUI::GetDrawList().AddRectFilled(TEVector2(r.x, r.y + 4.0f),
                                                             TEVector2(r.x + 3.0f, r.y + btnHeight - 4.0f),
                                                             theme.Accent, 2.0f);
                    }
                };

                drawNavButton("Recent Projects", HubView::RecentProjects);
                TimeGUI::Spacing(4.0f);
                drawNavButton("Create New Project", HubView::CreateNew);
            }

            if (ScopedPanel mainContent{"MainContent", TEVector2(Max(200.0f, displaySize.x - sidebarWidth), displaySize.y),
                                        false})
            {
                if (m_CurrentView == HubView::RecentProjects)
                    UI_DrawProjectsList();
                else if (m_CurrentView == HubView::CreateNew)
                    UI_DrawCreateProjectView();
            }
        }
    }

    UICaptureSystem::TickDriver(false);

    if (!m_ProjectToOpen.IsEmpty())
    {
        OpenProject(m_ProjectToOpen);
        m_ProjectToOpen.Clear();
    }
}

void ProjectHubLayer::UI_DrawProjectsList()
{
    static TEString s_SearchFilter = "";
    const UITheme theme = TimeGUI::GetTheme();

    if (ScopedRow headerRow{12.0f, 30.0f, UIAlign::Center})
    {
        TimeGUI::TextColored(theme.TextPrimary, "Recent Projects");
        TimeGUI::TextMuted("(" + TEString::FromUInt64(m_RecentProjects.Size()) + ")");
        TimeGUIToolkit::SearchBox("HubSearch", s_SearchFilter, "Filter projects...", 280.0f);

        bool browseClicked = EditorUtils::PrimaryButton("    Browse Directory...", TEVector2(170.0f, 26.0f));
        {
            const TEVector4 bRect = TimeGUI::GetItemRect();
            const TimeGUIDrawList dl = TimeGUI::GetDrawList();
            UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/FolderIcon", TEVector2(bRect.x + 8.0f, bRect.y + 5.0f),
                                        TEVector2(bRect.x + 24.0f, bRect.y + 21.0f));
        }
        if (browseClicked)
        {
            TEString folder = PlatformUtils::OpenFolder("");
            if (!folder.IsEmpty())
            {
                auto projects = ScanForProjects(folder);
                for (const auto &p : projects)
                {
                    if (!m_RecentProjects.Contains(p))
                        m_RecentProjects.Add(p);
                }
                SaveRecentProjects();
            }
        }

        if (EditorUtils::SuccessIconButton("New Project", "UI/AddIcon", TEVector2(130.0f, 26.0f)))
            m_CurrentView = HubView::CreateNew;
    }

    TimeGUI::Separator();
    TimeGUI::Spacing(12.0f);

    if (m_RecentProjects.IsEmpty())
    {
        TimeGUI::TextMuted(
            "No recent projects found. Click 'New Project' or 'Browse Directory...' to get started.");
    }
    else
    {
        const float cardWidth = 248.0f;
        const float cardHeight = 166.0f;
        const float thumbH = 104.0f;
        const float padding = 14.0f;
        const float panelWidth = Max(cardWidth, TimeGUI::GetAvailableRegion().x);
        const int cols = Max(1, static_cast<int>((panelWidth + padding) / (cardWidth + padding)));

        TEString filterLower = s_SearchFilter.ToLower();
        int col = 0;

        for (const auto &path : m_RecentProjects)
        {
            TEString filename = path.GetStem();
            if (!filterLower.IsEmpty() && !filename.ToLower().Contains(filterLower) &&
                !path.ToLower().Contains(filterLower))
                continue;

            if (col == 0)
                TimeGUI::BeginRow(padding);

            // Read branding paths (ThumbnailPath / IconPath) without activating the project
            TERef<Project> tempProj = CreateRef<Project>();
            ProjectSerializer projSer(tempProj);
            projSer.Deserialize(path);
            const TEString projectDir = path.GetParentPath();
            TERef<Texture> previewTex = GetOrLoadPreviewTexture(
                path, projectDir, tempProj->GetConfig().ThumbnailPath, tempProj->GetConfig().IconPath);

            const bool cardClicked = TimeGUI::InvisibleButton("##ProjectCard_" + path, TEVector2(cardWidth, cardHeight));
            const bool hovered = TimeGUI::IsItemHovered();
            const TEVector4 cardRect = TimeGUI::GetItemRect();
            const TEVector2 pos(cardRect.x, cardRect.y);
            const TEVector2 size(cardWidth, cardHeight);
            const TimeGUIDrawList drawList = TimeGUI::GetDrawList();

            const float expSize = 24.0f;
            const UIRect expRect{pos.x + size.x - expSize - 8.0f, pos.y + size.y - expSize - 10.0f, expSize, expSize};
            const TEVector2 mp = TimeGUI::GetMousePos();
            const bool inputAllowed = TimeGUI::IsCurrentWindowInputAllowed();
            const bool expHovered = inputAllowed && expRect.Contains(mp);
            const bool expClicked = expHovered && TimeGUI::IsMouseClicked(0);

            if (expClicked)
                PlatformUtils::RevealInExplorer(path);
            else if (cardClicked && !expHovered)
                m_ProjectToOpen = path;

            if (expHovered)
                TimeGUI::SetTooltip("Show in Explorer\n" + path);
            else if (hovered)
                TimeGUI::SetTooltip(path);

            {
                ScopedClip clip(pos, TEVector2(pos.x + size.x - 2.0f, pos.y + size.y - 2.0f));
                drawList.AddRectFilled(pos, pos + size, hovered ? theme.WidgetHover : theme.WidgetBase, 8.0f);
                drawList.AddRect(pos, pos + size, hovered ? theme.Accent : theme.Border, 8.0f, 1.0f);

                // Thumbnail banner area
                const TEVector2 thumbMin(pos.x + 1.0f, pos.y + 1.0f);
                const TEVector2 thumbMax(pos.x + size.x - 1.0f, pos.y + thumbH);
                drawList.AddRectFilled(thumbMin, thumbMax, theme.PanelBg, 7.0f);
                if (previewTex && previewTex->GetRendererID() != 0)
                {
                    drawList.AddImage(static_cast<TimeGUITextureID>(previewTex->GetRendererID()),
                                      TEVector2(thumbMin.x + 2.0f, thumbMin.y + 2.0f),
                                      TEVector2(thumbMax.x - 2.0f, thumbMax.y - 2.0f));
                }
                else if (m_ProjectIcon && m_ProjectIcon->GetRendererID() != 0)
                {
                    const float iconSz = 46.0f;
                    const float ix = pos.x + (size.x - iconSz) * 0.5f;
                    const float iy = pos.y + (thumbH - iconSz) * 0.5f;
                    drawList.AddImage(static_cast<TimeGUITextureID>(m_ProjectIcon->GetRendererID()),
                                      TEVector2(ix, iy), TEVector2(ix + iconSz, iy + iconSz));
                }
                else
                {
                    const float iconSz = 40.0f;
                    const float ix = pos.x + (size.x - iconSz) * 0.5f;
                    const float iy = pos.y + (thumbH - iconSz) * 0.5f;
                    UIIconAtlas::Get().DrawIcon(drawList, "Assets/Core/SceneIcon", TEVector2(ix, iy),
                                                TEVector2(ix + iconSz, iy + iconSz));
                }

                TEString dirPath = projectDir;
                if (dirPath.Length() > 26)
                    dirPath = "..." + dirPath.Substr(dirPath.Length() - 23);

                const float textX = pos.x + 12.0f;
                {
                    ScopedClip textClip(TEVector2(textX, pos.y + thumbH), TEVector2(expRect.X - 6.0f, pos.y + size.y));
                    drawList.AddText(TEVector2(textX, pos.y + thumbH + 10.0f), filename, theme.TextPrimary);
                    drawList.AddText(TEVector2(textX, pos.y + thumbH + 30.0f), dirPath, theme.TextMuted, 12.0f);
                }

                const TEVector2 expMin(expRect.X, expRect.Y);
                const TEVector2 expMax(expRect.X + expRect.W, expRect.Y + expRect.H);
                drawList.AddRectFilled(expMin, expMax, expHovered ? theme.WidgetActive : theme.PanelBg, 6.0f);
                drawList.AddRect(expMin, expMax, expHovered ? theme.Accent : theme.Border, 6.0f, 1.0f);
                UIIconAtlas::Get().DrawIcon(drawList, "Assets/Core/FolderIcon",
                                            TEVector2(expMin.x + 4.0f, expMin.y + 4.0f),
                                            TEVector2(expMax.x - 4.0f, expMax.y - 4.0f));
            }

            col++;
            if (col >= cols)
            {
                TimeGUI::EndRow();
                col = 0;
            }
        }
        if (col > 0)
            TimeGUI::EndRow();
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

bool ProjectHubLayer::ParseTemplateInfoFile(const TEString &teinfoPath, ProjectTemplateInfo &outInfo)
{
    if (teinfoPath.IsEmpty() || !TEFileSystem::Exists(teinfoPath))
        return false;

    bool parsedAny = false;
    TEFileSystem::ForEachLine(
        teinfoPath,
        [&](const TEString &line)
        {
            const TEString trimmed = line.Trim();
            if (trimmed.IsEmpty() || trimmed.StartsWith("#"))
                return true;
            const int32 colon = trimmed.Find(":");
            if (colon <= 0)
                return true;
            const TEString key = trimmed.Left(static_cast<size_t>(colon)).Trim();
            const TEString val = trimmed.Mid(static_cast<size_t>(colon + 1)).Trim();
            parsedAny = true;

            if (key == "FormatVersion")
                outInfo.FormatVersion = val.ToInt();
            else if (key == "Name")
                outInfo.Name = val;
            else if (key == "Description")
                outInfo.Description = val;
            else if (key == "Category")
                outInfo.Category = val;
            else if (key == "BasePath")
            {
                if (!val.IsEmpty() && !val.Contains(".."))
                    outInfo.BasePath = val;
            }
            else if (key == "DefaultScriptMode")
                outInfo.DefaultScriptMode = val;
            else if (key == "SupportedScriptModes")
            {
                outInfo.SupportedScriptModes.Clear();
                for (const auto &tok : val.Split(','))
                {
                    const TEString mode = tok.Trim();
                    if (!mode.IsEmpty() && !outInfo.SupportedScriptModes.Contains(mode))
                        outInfo.SupportedScriptModes.Add(mode);
                }
            }
            else if (key == "IsMultiplayer")
                outInfo.IsMultiplayer = val.Equals("true", ESearchCase::IgnoreCase) || val == "1";
            else if (key == "MultiplayerAuthority")
            {
                if (val.Equals("DedicatedServer", ESearchCase::IgnoreCase))
                    outInfo.MultiplayerAuthority = "DedicatedServer";
                else
                    outInfo.MultiplayerAuthority = "ListenServer";
            }
            else if (key == "Variant")
            {
                TEArray<TEString> parts = val.Split('|');
                if (parts.Num() >= 3)
                {
                    TemplateVariant v;
                    v.ScriptMode = parts[0].Trim();
                    const TEString mpStr = parts[1].Trim();
                    v.IsMultiplayer = mpStr.Equals("true", ESearchCase::IgnoreCase) || mpStr == "1";
                    v.RelativePath = parts[2].Trim();
                    if (!v.ScriptMode.IsEmpty() && !v.RelativePath.IsEmpty() && !v.RelativePath.Contains(".."))
                        outInfo.Variants.Add(v);
                }
            }
            return true;
        });
    return parsedAny;
}

void ProjectHubLayer::ApplySelectedTemplateDefaults()
{
    if (m_SelectedTemplateIndex > 0 && static_cast<size_t>(m_SelectedTemplateIndex - 1) < m_DiscoveredTemplates.Num())
    {
        const auto &tpl = m_DiscoveredTemplates[static_cast<size_t>(m_SelectedTemplateIndex - 1)];
        m_NewProjectMultiplayer = tpl.SupportsMultiplayer ? tpl.IsMultiplayer : false;
        if (!tpl.DefaultScriptMode.IsEmpty() && tpl.SupportedScriptModes.Contains(tpl.DefaultScriptMode))
            m_SelectedScriptMode = tpl.DefaultScriptMode;
        else if (!tpl.Variants.IsEmpty())
            m_SelectedScriptMode = tpl.Variants[0].ScriptMode;
        else
            m_SelectedScriptMode = "TScript";
        m_NewProjectAuthority = tpl.MultiplayerAuthority.Equals("DedicatedServer", ESearchCase::IgnoreCase) ? 1 : 0;
    }
    else
    {
        m_SelectedScriptMode = "TScript";
        m_NewProjectMultiplayer = false;
        m_NewProjectAuthority = 0;
    }
}

void ProjectHubLayer::ScanTemplateDirectory(const TEString &templateRoot, TEArray<ProjectTemplateInfo> &outTemplates)
{
    outTemplates.Clear();
    if (templateRoot.IsEmpty() || !TEFileSystem::Exists(templateRoot) || !TEFileSystem::IsDirectory(templateRoot))
        return;

    auto subDirs = TEFileSystem::GetDirectories(templateRoot, false);
    for (const auto &dir : subDirs)
    {
        const TEString teinfoPath = dir / "Template.teinfo";
        if (!TEFileSystem::Exists(teinfoPath))
            continue;

        ProjectTemplateInfo info;
        info.Path = dir;
        info.FolderName = dir.GetFilename();
        info.Name = info.FolderName;

        if (!ParseTemplateInfoFile(teinfoPath, info))
        {
            TE_CORE_WARN("ProjectHub: Failed to parse Template.teinfo in '{0}'.", dir.c_str());
            continue;
        }

        if (!info.BasePath.IsEmpty())
        {
            const TEString baseDir = dir / info.BasePath;
            if (!TEFileSystem::Exists(baseDir) || !TEFileSystem::IsDirectory(baseDir))
            {
                TE_CORE_WARN("ProjectHub: Skipping template '{0}' (missing BasePath folder '{1}').",
                             info.Name.c_str(), baseDir.c_str());
                continue;
            }
            info.ResolvedBasePath = baseDir;
        }

        // Validate declared nested variant project folders strictly (zero flat/fallback guessing)
        TEArray<TemplateVariant> validVariants;
        for (size_t i = 0; i < info.Variants.Num(); ++i)
        {
            TemplateVariant v = info.Variants[i];
            const TEString variantDir = dir / v.RelativePath;
            if (!TEFileSystem::Exists(variantDir) || !TEFileSystem::IsDirectory(variantDir))
            {
                TE_CORE_WARN("ProjectHub: Template '{0}' declares missing variant folder '{1}'.",
                             info.Name.c_str(), variantDir.c_str());
                continue;
            }
            auto projFiles = TEFileSystem::GetFiles(variantDir, ".teproj", false);
            if (projFiles.IsEmpty())
            {
                TE_CORE_WARN("ProjectHub: Template '{0}' variant '{1}' contains no .teproj file.",
                             info.Name.c_str(), variantDir.c_str());
                continue;
            }
            v.ResolvedPath = variantDir;
            v.TeprojPath = projFiles[0];
            validVariants.Add(v);
        }

        if (validVariants.IsEmpty())
        {
            TE_CORE_WARN("ProjectHub: Skipping template '{0}' (no valid nested Variant folders found).",
                         dir.c_str());
            continue;
        }

        info.Variants = validVariants;
        info.SupportedScriptModes.Clear();
        info.SupportsMultiplayer = false;
        for (size_t i = 0; i < info.Variants.Num(); ++i)
        {
            const auto &v = info.Variants[i];
            if (!info.SupportedScriptModes.Contains(v.ScriptMode))
                info.SupportedScriptModes.Add(v.ScriptMode);
            if (v.IsMultiplayer)
                info.SupportsMultiplayer = true;
        }

        const TemplateVariant *defaultVar = info.FindVariant(info.DefaultScriptMode, info.IsMultiplayer);
        if (!defaultVar)
            defaultVar = &info.Variants[0];
        info.DefaultVariantPath = defaultVar->ResolvedPath;

        // Read .teproj from default nested variant strictly for project branding/start scene
        TERef<Project> tempProj = CreateRef<Project>();
        ProjectSerializer serializer(tempProj);
        if (serializer.Deserialize(defaultVar->TeprojPath))
        {
            if (info.Name == info.FolderName && !tempProj->GetConfig().Name.IsEmpty())
                info.Name = tempProj->GetConfig().Name;
            info.StartScene = tempProj->GetConfig().StartScene;
            info.ThumbnailPath = tempProj->GetConfig().ThumbnailPath;
            info.IconPath = tempProj->GetConfig().IconPath;
        }

        outTemplates.Add(info);
    }

    outTemplates.Sort([](const ProjectTemplateInfo &a, const ProjectTemplateInfo &b) { return a.Name < b.Name; });
}

void ProjectHubLayer::ScanTemplates()
{
    m_DiscoveredTemplates.Clear();

    const TEString engineRoot = PlatformUtils::GetEngineRootDirectory();
    TEArray<TEString> searchPaths;
    searchPaths.Add("Resources/Templates");
    if (!engineRoot.IsEmpty())
        searchPaths.Add(engineRoot / "Resources" / "Templates");
    searchPaths.Add(TEFileSystem::GetCurrentWorkingDirectory() / "Resources" / "Templates");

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

    ScanTemplateDirectory(validTemplateRoot, m_DiscoveredTemplates);
    ApplySelectedTemplateDefaults();
}

void ProjectHubLayer::UI_DrawCreateProjectView()
{
    const UITheme theme = TimeGUI::GetTheme();
    TimeGUI::TextColored(theme.TextPrimary, "Create New Project");
    TimeGUI::Separator();
    TimeGUI::Spacer(TEVector2(0.0f, 8.0f));

    // -- Responsive Template Icon/Thumbnail Grid --
    TimeGUI::TextMuted("Choose Template");
    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));

    const float cardW = 200.0f;
    const float cardH = 132.0f;
    const float thumbH = 68.0f;
    const float gap = 12.0f;
    const float availW = Max(cardW, TimeGUI::GetAvailableRegion().x - 16.0f);
    const int cols = Max(1, static_cast<int>((availW + gap) / (cardW + gap)));
    const int totalCards = 1 + static_cast<int>(m_DiscoveredTemplates.Num());
    const TimeGUIDrawList dl = TimeGUI::GetDrawList();

    for (int idx = 0; idx < totalCards; idx += cols)
    {
        TimeGUI::BeginRow(gap, cardH, UIAlign::Start, UIRowFlags::Shrink);
        for (int c = 0; c < cols && (idx + c) < totalCards; ++c)
        {
            const int cardIdx = idx + c;
            const bool isEmpty = (cardIdx == 0);
            const bool isSelected = (m_SelectedTemplateIndex == cardIdx);
            const ProjectTemplateInfo *tpl = isEmpty ? nullptr : &m_DiscoveredTemplates[static_cast<size_t>(cardIdx - 1)];
            const TEString title = isEmpty ? TEString("Empty Project") : tpl->Name;
            const TEString category = isEmpty ? TEString("Blank") : tpl->Category;
            const TEString desc = isEmpty ? TEString("Clean blank canvas with a single camera scene.") : tpl->Description;

            const bool clicked = TimeGUI::InvisibleButton("##TplCard_" + TEString::FromInt(cardIdx),
                                                          TEVector2(cardW, cardH));
            const bool hovered = TimeGUI::IsItemHovered();
            const TEVector4 rect = TimeGUI::GetItemRect();
            const TEVector2 pMin(rect.x, rect.y);
            const TEVector2 pMax(rect.x + cardW, rect.y + cardH);

            if (clicked)
            {
                m_SelectedTemplateIndex = cardIdx;
                m_NewProjectName = isEmpty ? TEString("NewProject") : (tpl->FolderName + "_Game");
                ApplySelectedTemplateDefaults();
            }

            if (hovered)
                TimeGUI::SetTooltip(title + " (" + category + ")\n" + desc);

            ScopedClip clip(pMin, pMax);
            dl.AddRectFilled(pMin, pMax, isSelected ? theme.WidgetActive : (hovered ? theme.WidgetHover : theme.WidgetBase),
                             8.0f);
            dl.AddRect(pMin, pMax, isSelected ? theme.Accent : (hovered ? theme.AccentHover : theme.Border), 8.0f,
                       isSelected ? 1.8f : 1.0f);

            // Thumbnail / icon slot
            dl.AddRectFilled(TEVector2(pMin.x + 1.0f, pMin.y + 1.0f), TEVector2(pMax.x - 1.0f, pMin.y + thumbH),
                             theme.PanelBg, 7.0f);
            TERef<Texture> tplTex = nullptr;
            if (tpl)
            {
                const TEString previewRoot = (!tpl->ResolvedBasePath.IsEmpty() &&
                                              (tpl->ThumbnailPath.IsEmpty() ||
                                               !TEFileSystem::Exists(tpl->DefaultVariantPath / tpl->ThumbnailPath)))
                                                 ? tpl->ResolvedBasePath
                                                 : tpl->DefaultVariantPath;
                tplTex = GetOrLoadPreviewTexture(tpl->Path, previewRoot, tpl->ThumbnailPath, tpl->IconPath);
            }
            if (tplTex && tplTex->GetRendererID() != 0)
            {
                dl.AddImage(static_cast<TimeGUITextureID>(tplTex->GetRendererID()),
                            TEVector2(pMin.x + 2.0f, pMin.y + 2.0f),
                            TEVector2(pMax.x - 2.0f, pMin.y + thumbH - 2.0f));
            }
            else
            {
                const float iconSz = 34.0f;
                const float ix = pMin.x + (cardW - iconSz) * 0.5f;
                const float iy = pMin.y + (thumbH - iconSz) * 0.5f;
                UIIconAtlas::Get().DrawIcon(dl, isEmpty ? "UI/AddIcon" : "Assets/Core/SceneIcon",
                                            TEVector2(ix, iy), TEVector2(ix + iconSz, iy + iconSz));
            }

            const TEString shortDesc = (desc.Length() > 30) ? (desc.Left(28) + "..") : desc;
            dl.AddText(TEVector2(pMin.x + 10.0f, pMin.y + thumbH + 8.0f), title,
                       isSelected ? TEColor::White() : theme.TextPrimary, 13.0f);
            dl.AddText(TEVector2(pMin.x + 10.0f, pMin.y + thumbH + 28.0f), category, theme.Accent, 11.0f);
            dl.AddText(TEVector2(pMin.x + 10.0f, pMin.y + thumbH + 44.0f), shortDesc, theme.TextMuted, 11.0f);
        }
        TimeGUI::EndRow();
    }

    TimeGUI::Spacer(TEVector2(0.0f, 8.0f));
    TimeGUI::Separator();
    TimeGUI::Spacer(TEVector2(0.0f, 8.0f));

    // -- Creation Options (Scripting Mode + Multiplayer checkbox + 2-option Authority) --
    const TEArray<TEString> *modesPtr = nullptr;
    TEArray<TEString> fallbackModes;
    if (m_SelectedTemplateIndex > 0 && static_cast<size_t>(m_SelectedTemplateIndex - 1) < m_DiscoveredTemplates.Num())
    {
        modesPtr = &m_DiscoveredTemplates[static_cast<size_t>(m_SelectedTemplateIndex - 1)].SupportedScriptModes;
    }
    else
    {
        fallbackModes.Add("TScript");
        fallbackModes.Add("Cpp");
        fallbackModes.Add("Hybrid");
        modesPtr = &fallbackModes;
    }

    TimeGUI::BeginRow(14.0f, 28.0f, UIAlign::Center, UIRowFlags::Shrink);
    TimeGUI::TextMuted("Scripting:");
    for (size_t i = 0; i < modesPtr->Num(); ++i)
    {
        const TEString &mode = (*modesPtr)[i];
        const TEString label = (mode == "Cpp") ? TEString("C++") : mode;
        const bool active = (m_SelectedScriptMode == mode);
        ButtonConfig modeCfg;
        modeCfg.Width = UIDimension::Fit();
        modeCfg.Height = UIDimension::Px(24.0f);
        modeCfg.Primary = active;
        if (TimeGUI::Button(label + "##ScriptMode_" + mode, modeCfg))
            m_SelectedScriptMode = mode;
    }

    const bool isTemplateSelected =
        (m_SelectedTemplateIndex > 0 && static_cast<size_t>(m_SelectedTemplateIndex - 1) < m_DiscoveredTemplates.Num());
    const ProjectTemplateInfo *activeTpl =
        isTemplateSelected ? &m_DiscoveredTemplates[static_cast<size_t>(m_SelectedTemplateIndex - 1)] : nullptr;
    const bool allowMultiplayer = !activeTpl || activeTpl->SupportsMultiplayer;
    if (!allowMultiplayer)
        m_NewProjectMultiplayer = false;

    if (allowMultiplayer)
    {
        TimeGUI::Checkbox("Is Multiplayer", &m_NewProjectMultiplayer);
    }
    else
    {
        bool mpDisabled = false;
        TimeGUI::Checkbox("Is Multiplayer", &mpDisabled);
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("No multiplayer Variant declared in Template.teinfo for this template.");
    }
    if (m_NewProjectMultiplayer)
    {
        const char *kAuthLabels[] = {"Listen Server", "Dedicated Server"};
        if (TimeGUI::BeginCombo("Authority##NetAuth", kAuthLabels[m_NewProjectAuthority == 1 ? 1 : 0],
                                UIDimension::Px(150.0f)))
        {
            for (int a = 0; a < 2; ++a)
            {
                if (EditorUtils::SelectableArrowItem(kAuthLabels[a], m_NewProjectAuthority == a))
                    m_NewProjectAuthority = a;
            }
            TimeGUI::EndCombo();
        }
    }
    TimeGUI::EndRow();

    TimeGUI::Spacer(TEVector2(0.0f, 8.0f));
    const float rowAvailW = Max(200.0f, TimeGUI::GetAvailableRegion().x - 16.0f);
    const float fieldWithBtnW = Max(140.0f, rowAvailW - 44.0f);

    TimeGUI::Text("Project Name");
    TimeGUI::InputText("##project_name", m_NewProjectName, UIDimension::Px(rowAvailW));

    TimeGUI::Text("Location");
    TimeGUI::BeginRow(6.0f, 28.0f, UIAlign::Center);
    TimeGUI::InputText("##project_path", m_NewProjectPath, UIDimension::Px(fieldWithBtnW));
    if (EditorUtils::PrimaryButton("...", TEVector2(34.0f, 28.0f)))
    {
        TEString folder = PlatformUtils::OpenFolder(m_NewProjectPath);
        if (!folder.empty())
            m_NewProjectPath = folder;
    }
    TimeGUI::EndRow();

    TimeGUI::Text("Thumbnail (Optional)");
    TimeGUI::BeginRow(6.0f, 28.0f, UIAlign::Center);
    TimeGUI::InputText("##thumbnail_path", m_NewProjectThumbnailPath, UIDimension::Px(fieldWithBtnW));
    if (EditorUtils::PrimaryButton("...##thumb", TEVector2(34.0f, 28.0f)))
    {
        TEString file = PlatformUtils::OpenFile("Image Files\0*.png;*.jpg;*.jpeg\0");
        if (!file.empty())
            m_NewProjectThumbnailPath = file;
    }
    TimeGUI::EndRow();

    TimeGUI::TextMuted("Project will be created at: " + (m_NewProjectPath / m_NewProjectName));
    TimeGUI::Separator();
    TimeGUI::Spacer(TEVector2(0.0f, 8.0f));

    const bool hasValidVariant =
        !activeTpl || (activeTpl->FindVariant(m_SelectedScriptMode, m_NewProjectMultiplayer) != nullptr);
    if (hasValidVariant)
    {
        if (EditorUtils::SuccessIconButton("Create Project", "UI/AddIcon", TEVector2(160.0f, 36.0f)))
            CreateProject(m_NewProjectName, m_NewProjectPath, m_NewProjectThumbnailPath);
    }
    else
    {
        ButtonConfig createCfg;
        createCfg.Width = UIDimension::Px(160.0f);
        createCfg.Height = UIDimension::Px(36.0f);
        createCfg.Disabled = true;
        createCfg.Tooltip = "No nested Variant folder configured for this Scripting Mode / Multiplayer selection.";
        TimeGUI::Button("Create Project", createCfg);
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
        const TemplateVariant *variant = selectedTpl.FindVariant(m_SelectedScriptMode, m_NewProjectMultiplayer);
        if (!variant || !TEFileSystem::Exists(variant->ResolvedPath))
        {
            TE_CORE_ERROR("Template '{0}' has no nested variant for mode='{1}' multiplayer={2}.",
                          selectedTpl.Name.c_str(), m_SelectedScriptMode.c_str(),
                          m_NewProjectMultiplayer ? "true" : "false");
            return;
        }

        if (!selectedTpl.ResolvedBasePath.IsEmpty())
        {
            TE_CORE_INFO("Copying template base: {0} -> {1}", selectedTpl.ResolvedBasePath.c_str(),
                         projectPath.c_str());
            CopyDirectoryRecursive(selectedTpl.ResolvedBasePath, projectPath);
        }

        const TEString &templateDir = variant->ResolvedPath;
        TE_CORE_INFO("Creating project from template variant: {0} -> {1}", templateDir.c_str(), projectPath.c_str());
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

        // Load project and update name & thumbnail (do not persist wizard-only fields into .teproj)
        TERef<Project> loadedProj = Project::Load(finalProjFile);
        if (loadedProj)
        {
            loadedProj->GetConfig().Name = name;
            if (!thumbnailPath.empty())
                loadedProj->GetConfig().ThumbnailPath = thumbnailPath;
            Project::SaveActive(finalProjFile);
        }

        if (m_NewProjectMultiplayer)
        {
            const TEString cfgDir = projectPath / "Config";
            TEFileSystem::CreateDirectories(cfgDir);
            const TEString iniPath = cfgDir / "ProjectSettings.ini";
            TEString existing = TEFileSystem::Exists(iniPath) ? TEFileSystem::ReadAllText(iniPath) : TEString();
            if (!existing.Contains("[Network]"))
            {
                if (!existing.IsEmpty() && !existing.EndsWith("\n"))
                    existing += "\n";
                existing += "[Network]\n";
                existing += TEString("DefaultAuthority=") +
                            (m_NewProjectAuthority == 1 ? "DedicatedServer" : "ListenServer") + "\n";
                existing += "DefaultServerPort=7777\nMaxPlayers=2\n";
                TEFileSystem::WriteAllText(iniPath, existing);
            }
        }

        m_ProjectToOpen = finalProjFile;
        return;
    }

    // Default Blank Project fallback
    TEFileSystem::CreateDirectories(projectPath);
    TEFileSystem::CreateDirectories(projectPath / "Assets");
    TEFileSystem::CreateDirectories(projectPath / "Assets" / "Scenes");
    TEFileSystem::CreateDirectories(projectPath / "Scripts");

    // Create default MainScene.teasset
    TEString mainScenePath = projectPath / "Assets" / "Scenes" / "MainScene.teasset";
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
    config.StartScene = "Assets/Scenes/MainScene.teasset";
    config.SourceModule = (m_SelectedScriptMode == "Cpp" || m_SelectedScriptMode == "Hybrid");
    if (!thumbnailPath.IsEmpty())
        config.ThumbnailPath = thumbnailPath;

    // Save .teproj (and Config/ProjectSettings.ini [Rendering] using the best available supported API)
    TEString projFile = projectPath / (name + ".teproj");
    Project::SaveActive(projFile);

    // Apply creation-time scaffolding from wizard options (never written into .teproj)
    if (config.SourceModule && !TEFileSystem::Exists(projectPath / "Source"))
    {
        TEFileSystem::CreateDirectories(projectPath / "Source");
        TEFileSystem::WriteAllText(projectPath / "Source" / "GameModule.cpp",
                                   "// Auto-scaffolded native gameplay module\n#include \"PreRequisites.h\"\n");
    }
    if (m_NewProjectMultiplayer)
    {
        const TEString cfgDir = projectPath / "Config";
        TEFileSystem::CreateDirectories(cfgDir);
        const TEString iniPath = cfgDir / "ProjectSettings.ini";
        TEString existing = TEFileSystem::Exists(iniPath) ? TEFileSystem::ReadAllText(iniPath) : TEString();
        if (!existing.Contains("[Network]"))
        {
            if (!existing.IsEmpty() && !existing.EndsWith("\n"))
                existing += "\n";
            const TEString authStr = (m_NewProjectAuthority == 1) ? "DedicatedServer" : "ListenServer";
            existing += "\n[Network]\nDefaultAuthority=" + authStr + "\nDefaultServerPort=7777\nMaxPlayers=2\n";
            TEFileSystem::WriteAllText(iniPath, existing);
        }
    }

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
            TE_CORE_ERROR(
                "[ProjectHub] Failed to launch editor process for project: {0}. Falling back to in-process load.",
                path.c_str());
            if (Project::Load(path))
            {
                Application::Get().QueueAddScreen(EditorLayer::BuildScreen(CreateRef<EditorLayer>()));
                Application::Get().QueueRemoveScreen("ProjectHubLayer");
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
    TEString recentFile = PlatformUtils::GetEngineRootDirectory() / "Config/RecentProjects.teinfo";
    if (!TEFileSystem::Exists(recentFile))
        return;

    TEFileSystem::ForEachLine(recentFile,
                              [this](const TEString &line)
                              {
                                  const TEString trimmed = line.Trim();
                                  if (trimmed.StartsWith("Project:"))
                                  {
                                      const TEString projPath = trimmed.Mid(8).Trim();
                                      if (!projPath.IsEmpty() && TEFileSystem::Exists(projPath))
                                          m_RecentProjects.Add(projPath);
                                  }
                                  return true;
                              });
}

void ProjectHubLayer::SaveRecentProjects()
{
    TEString configDir = PlatformUtils::GetEngineRootDirectory() / "Config";
    TEFileSystem::CreateDirectories(configDir);
    TEString content = "FormatVersion: 1\n";
    for (const auto &path : m_RecentProjects)
    {
        content += "Project: " + path + "\n";
    }
    TEFileSystem::WriteAllText(configDir / "RecentProjects.teinfo", content);
}

void ProjectHubLayer::SetDarkThemeColors()
{
    UITheme theme = UITheme::Dark();
    theme.PanelBg.a = 0.99f;
    theme.PanelHeader.a = 0.98f;
    TimeGUI::SetTheme(theme);
}