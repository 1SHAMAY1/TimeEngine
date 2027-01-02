#include "PreRequisites.h"
#include "Editor/Panels/ContentBrowserPanel.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Project/Project.hpp"
#include "SceneSerializer.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Widgets/UITileView.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"
#include "Editor/DragDrop/DragDropTypes.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ToolbarOverlays/NewCppClassModal.hpp"
#include "Editor/ToolbarOverlays/VCSToolbarOverlay.hpp"
#include "Plugin/PluginManager.hpp"

ContentBrowserPanel::ContentBrowserPanel()
{
    m_SearchBar = CreateRef<UISearchBar>("Search assets...", "##ContentBrowserSearchBar");
    m_TileView = CreateRef<UITileView>(TEVector2(96.0f, 88.0f), "##ContentBrowserTileView");

    m_TileView->OnItemDragSource = [this](const UITileItem &item)
    {
        if (m_TileView->GetSelectedItems().Size() > 1 && m_TileView->IsItemSelected(item.ID))
        {
            TEArray<TEString> paths;
            for (const auto &selectedId : m_TileView->GetSelectedItems())
                paths.Add(selectedId);
            EditorDragDropSystem::BeginSourcePathArray(paths, TEString::FromInt((int)paths.Size()) + " Items");
        }
        else
        {
            EditorDragDropSystem::BeginSourceString(TE_DND_ASSET_PATH, item.ID, item.Title);
        }
    };
}

void ContentBrowserPanel::OnAttach() {}

TEString ContentBrowserPanel::GetProjectAssetsDirectory() const { return Project::GetAssetDirectory(); }

TEString ContentBrowserPanel::GetEngineResourcesDirectory() const
{
    if (!m_CachedEngineResourcesDir.IsEmpty())
        return m_CachedEngineResourcesDir;

    TEString searchStarts[] = {Project::GetProjectDirectory(), TEFileSystem::GetCurrentWorkingDirectory()};
    for (const auto &start : searchStarts)
    {
        TEString curr = start;
        while (!curr.empty())
        {
            if (curr.GetFilename() == "Resources" && TEFileSystem::Exists(curr / "Editor"))
            {
                m_CachedEngineResourcesDir = TEFileSystem::GetAbsolutePath(curr);
                return m_CachedEngineResourcesDir;
            }
            TEString candidate = curr / "Resources";
            if (TEFileSystem::Exists(candidate) && TEFileSystem::Exists(candidate / "Editor"))
            {
                m_CachedEngineResourcesDir = TEFileSystem::GetAbsolutePath(candidate);
                return m_CachedEngineResourcesDir;
            }
            if (!curr.HasParentPath() || curr.GetParentPath() == curr)
                break;
            curr = curr.GetParentPath();
        }
    }

    if (TEFileSystem::Exists("Resources"))
    {
        m_CachedEngineResourcesDir = TEFileSystem::GetAbsolutePath("Resources");
        return m_CachedEngineResourcesDir;
    }

    m_CachedEngineResourcesDir = "Resources";
    return m_CachedEngineResourcesDir;
}

static TEString s_ActiveContentBrowserDir;

TEString ContentBrowserPanel::GetActiveContentBrowserDirectory()
{
    if (!s_ActiveContentBrowserDir.empty() && TEFileSystem::Exists(s_ActiveContentBrowserDir))
        return s_ActiveContentBrowserDir;
    return Project::GetAssetDirectory();
}

bool ContentBrowserPanel::AutoImportDirectory(const TEString &directory, bool recursive)
{
    if (directory.empty() || !TEFileSystem::Exists(directory))
        return false;

    bool didAutoImport = false;
    auto initialFiles = TEFileSystem::GetFiles(directory, "", recursive);
    for (const auto &filePath : initialFiles)
    {
        TEString ext = filePath.GetExtension();
        TEString stem = filePath.GetStem();
        TEString fileDir = filePath.GetParentPath();

        AssetEditorDescriptorComponent *importDesc = AssetEditorRegistry::FindDescriptorForImportExtension(ext);
        if (importDesc)
        {
            TEString targetExt =
                importDesc->ImportTargetExtensionFn ? importDesc->ImportTargetExtensionFn(ext) : importDesc->Extension;
            if (!targetExt.empty())
            {
                TEString companionAsset = fileDir / (stem + targetExt);
                if (!TEFileSystem::Exists(companionAsset))
                {
                    AssetImportConfig config;
                    config.SourceFilePath = filePath;
                    config.TargetDirectory = fileDir;
                    config.TargetAssetName = stem;
                    config.TargetExtension = targetExt;
                    config.AssetType = importDesc->AssetType;
                    if (importDesc->InitImportConfigFn)
                        importDesc->InitImportConfigFn(config);

                    TEString createdPath;
                    if (AssetManager::ImportAsset(config, createdPath))
                    {
                        didAutoImport = true;
                    }
                }
            }
        }
    }
    return didAutoImport;
}

TEString ContentBrowserPanel::ResolveItemPath(const TEString &itemId) const
{
    if (itemId.empty())
        return "";
    if (TEFileSystem::Exists(itemId))
        return itemId;
    if (m_CurrentDirectory == "Plugins://")
        return itemId;
    return m_CurrentDirectory / itemId;
}

TEArray<TEPair<TEString, TEString>> ContentBrowserPanel::GetEnabledPluginResourceRoots() const
{
    TEArray<TEPair<TEString, TEString>> result;
    const auto &plugins = PluginManager::GetLoadedPlugins();
    for (const auto &plugin : plugins)
    {
        if (!plugin.Enabled || plugin.Path.empty())
            continue;
        TEString resDir = plugin.Path / "Resources";
        if (TEFileSystem::Exists(resDir) && TEFileSystem::IsDirectory(resDir))
        {
            result.Add(TEPair<TEString, TEString>(plugin.Name, TEFileSystem::GetAbsolutePath(resDir)));
        }
    }
    return result;
}

bool ContentBrowserPanel::HasEnabledPluginResources() const { return !GetEnabledPluginResourceRoots().IsEmpty(); }

void ContentBrowserPanel::NavigateTo(const TEString &newDir, bool recordHistory)
{
    if (newDir.empty() || (newDir != "Plugins://" && !TEFileSystem::Exists(newDir)))
        return;

    m_CurrentDirectory = newDir;
    m_PathInputBuffer = m_CurrentDirectory;
    if (m_CurrentDirectory != "Plugins://")
        s_ActiveContentBrowserDir = m_CurrentDirectory;

    if (recordHistory)
    {
        if (m_HistoryIndex >= 0 && m_HistoryIndex < (int)m_History.Num() - 1)
        {
            size_t itemsToRemove = m_History.Num() - (m_HistoryIndex + 1);
            for (size_t k = 0; k < itemsToRemove; ++k)
            {
                if (!m_History.IsEmpty())
                    m_History.RemoveAt(m_History.Num() - 1);
            }
        }

        if (m_History.IsEmpty() || m_History.Last() != m_CurrentDirectory)
        {
            m_History.Add(m_CurrentDirectory);
            m_HistoryIndex = (int)m_History.Num() - 1;
        }
    }

    if (m_TileView)
        m_TileView->ClearSelection();
    m_SelectedPath = "";
    m_SelectedPaths.Clear();
    m_TileCacheDirty = true;
}

static TEString NormalizeContentPath(const TEString &path)
{
    TEString out = path.Replace("\\", "/");
    while (out.Length() > 1 && out.EndsWith("/"))
        out = out.Mid(0, out.Length() - 1);
    return out;
}

static bool IsPathWithinRoot(const TEString &path, const TEString &root)
{
    if (root.IsEmpty())
        return false;
    const TEString normPath = NormalizeContentPath(path);
    const TEString normRoot = NormalizeContentPath(root);
    if (normPath.Equals(normRoot, ESearchCase::IgnoreCase))
        return true;
    const TEString prefix = normRoot + "/";
    return normPath.StartsWith(prefix, ESearchCase::IgnoreCase);
}

bool ContentBrowserPanel::RevealAsset(const TEString &assetPath)
{
    if (assetPath.IsEmpty() || !TEFileSystem::Exists(assetPath))
        return false;

    const TEString absPath = TEFileSystem::GetAbsolutePath(assetPath);
    const TEString parentDir = TEFileSystem::IsDirectory(absPath) ? absPath : absPath.GetParentPath();
    if (parentDir.IsEmpty() || !TEFileSystem::Exists(parentDir))
        return false;

    const TEString projectAssetsDir = GetProjectAssetsDirectory();
    const TEString engineResourcesDir = GetEngineResourcesDirectory();
    if (!projectAssetsDir.IsEmpty() && IsPathWithinRoot(parentDir, TEFileSystem::GetAbsolutePath(projectAssetsDir)))
    {
        m_ActiveRoot = ContentRoot::Assets;
    }
    else if (!engineResourcesDir.IsEmpty() &&
             IsPathWithinRoot(parentDir, TEFileSystem::GetAbsolutePath(engineResourcesDir)))
    {
        m_ActiveRoot = ContentRoot::Resources;
    }
    else
    {
        const auto pluginRoots = GetEnabledPluginResourceRoots();
        for (size_t i = 0; i < pluginRoots.Num(); ++i)
        {
            if (IsPathWithinRoot(parentDir, pluginRoots[i].Value))
            {
                m_ActiveRoot = ContentRoot::Plugins;
                break;
            }
        }
    }

    if (m_SearchBar)
        m_SearchBar->Clear();
    m_ActiveCategoryFilter = "All";
    NavigateTo(parentDir, true);
    m_PendingRevealItemPath = TEFileSystem::IsDirectory(absPath) ? TEString("") : absPath;
    m_Visible = true;
    EditorWorld::SetPanelOpen(GetID(), true);
    m_TileCacheDirty = true;
    TimeGUI::RequestRedraw();
    return true;
}

void ContentBrowserPanel::NavigateBack()
{
    if (CanNavigateBack())
    {
        m_HistoryIndex--;
        NavigateTo(m_History[m_HistoryIndex], false);
    }
    else
    {
        if (m_ActiveRoot == ContentRoot::Plugins)
        {
            if (m_CurrentDirectory != "Plugins://")
            {
                bool isPluginRootDir = false;
                auto pluginRoots = GetEnabledPluginResourceRoots();
                for (const auto &pair : pluginRoots)
                {
                    if (m_CurrentDirectory == pair.Value)
                    {
                        isPluginRootDir = true;
                        break;
                    }
                }
                if (isPluginRootDir)
                    NavigateTo("Plugins://", true);
                else
                    NavigateTo(m_CurrentDirectory.GetParentPath(), true);
            }
        }
        else
        {
            TEString rootDir =
                (m_ActiveRoot == ContentRoot::Assets) ? GetProjectAssetsDirectory() : GetEngineResourcesDirectory();
            if (m_CurrentDirectory != rootDir)
            {
                NavigateTo(m_CurrentDirectory.GetParentPath(), true);
            }
        }
    }
}

void ContentBrowserPanel::NavigateForward()
{
    if (CanNavigateForward())
    {
        m_HistoryIndex++;
        NavigateTo(m_History[m_HistoryIndex], false);
    }
}

void ContentBrowserPanel::SetActiveRoot(ContentRoot root)
{
    if (root == ContentRoot::Plugins && !HasEnabledPluginResources())
        root = ContentRoot::Assets;

    m_ActiveRoot = root;
    TEString targetDir;
    if (m_ActiveRoot == ContentRoot::Assets)
        targetDir = GetProjectAssetsDirectory();
    else if (m_ActiveRoot == ContentRoot::Resources)
        targetDir = GetEngineResourcesDirectory();
    else
        targetDir = "Plugins://";

    NavigateTo(targetDir, true);
}

void ContentBrowserPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    if (!TimeGUI::BeginWindow(GetTitle(), &m_Visible))
        return;

    m_Focused = TimeGUI::IsWindowFocused();
    m_Hovered = TimeGUI::IsWindowHovered();

    static double s_ElapsedSec = 0.0;
    s_ElapsedSec += static_cast<double>(TimeGUI::GetDeltaTime());
    const double nowSec = s_ElapsedSec;
    const bool periodicCheckDue = (nowSec - m_LastPluginCheckTime >= 2.0);
    if (periodicCheckDue)
    {
        m_CachedHasPluginResources = HasEnabledPluginResources();
        m_LastPluginCheckTime = nowSec;
    }
    bool hasPluginResources = m_CachedHasPluginResources;
    if (m_ActiveRoot == ContentRoot::Plugins && !hasPluginResources)
    {
        SetActiveRoot(ContentRoot::Assets);
    }

    TEString rootDir;
    if (m_ActiveRoot == ContentRoot::Assets)
        rootDir = GetProjectAssetsDirectory();
    else if (m_ActiveRoot == ContentRoot::Resources)
        rootDir = GetEngineResourcesDirectory();
    else
        rootDir = "Plugins://";

    if (m_CurrentDirectory.empty() ||
        (periodicCheckDue && m_CurrentDirectory != "Plugins://" && !TEFileSystem::Exists(m_CurrentDirectory)))
    {
        NavigateTo(rootDir, true);
    }

    // Dynamic Category Quick Filters (cached, invalidated only when registered editor count changes)
    const auto &registeredDescs = AssetEditorRegistry::GetRegisteredDescriptors();
    if (m_CachedCategories.IsEmpty() || m_CachedEditorCount != registeredDescs.Num())
    {
        m_CachedCategories.Clear();
        m_CachedCategories.Add("All");
        m_CachedCategories.Add("Scenes");
        for (size_t i = 0; i < registeredDescs.Num(); ++i)
        {
            const TEString &cat = registeredDescs[i].Category;
            if (!cat.empty() && !m_CachedCategories.Contains(cat))
                m_CachedCategories.Add(cat);
        }
        m_CachedEditorCount = registeredDescs.Num();
    }

    if (!m_CachedCategories.Contains(m_ActiveCategoryFilter))
        m_ActiveCategoryFilter = "All";

    // Top Navigation, Root Switcher, Import, Path Bar, Category Filter & Search Bar (single compact row)
    const float rowTotalW = Max(420.0f, TimeGUI::GetAvailableRegion().x);
    TimeGUI::BeginRow(6.0f, 28.0f, UIAlign::Center);
    bool canBack = CanNavigateBack() || (m_CurrentDirectory != rootDir);
    if (EditorUtils::DrawNavIconButton("##NavBack", false, canBack))
        NavigateBack();

    bool canForth = CanNavigateForward();
    if (EditorUtils::DrawNavIconButton("##NavForward", true, canForth))
        NavigateForward();

    if (TimeGUI::Button("Assets"))
        SetActiveRoot(ContentRoot::Assets);

    if (TimeGUI::Button("Resources"))
        SetActiveRoot(ContentRoot::Resources);

    if (hasPluginResources)
    {
        if (TimeGUI::Button("Plugins"))
            SetActiveRoot(ContentRoot::Plugins);
    }

    bool importClicked = EditorUtils::SuccessButton("     Import");
    const TEVector4 importRect = TimeGUI::GetItemRect();
    {
        const float h = importRect.w;
        const float iconSz = h * 0.68f;
        const float padY = (h - iconSz) * 0.5f;
        const TimeGUIDrawList dl = TimeGUI::GetDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "UI/ImportIcon", TEVector2(importRect.x + 6.0f, importRect.y + padY),
                                    TEVector2(importRect.x + 6.0f + iconSz, importRect.y + padY + iconSz));
    }
    if (importClicked)
    {
        AssetEditorRegistry::OpenImportDialog(m_CurrentDirectory);
        m_TileCacheDirty = true;
    }

    if (m_PathInputBuffer.empty() || (!m_IsEditingPath && m_PathInputBuffer != m_CurrentDirectory))
        m_PathInputBuffer = m_CurrentDirectory;

    const float catW = 110.0f;
    const float searchW = 165.0f;
    const float fixedLeftW = hasPluginResources ? 395.0f : 325.0f;
    const float pathW = Max(110.0f, rowTotalW - fixedLeftW - catW - searchW - 24.0f);
    if (m_IsEditingPath)
    {
        const float editInputW = Max(70.0f, pathW - 34.0f);
        if (m_FocusPathInputNextFrame)
        {
            TimeGUI::SetKeyboardFocusHere(0);
            m_FocusPathInputNextFrame = false;
        }
        if (TimeGUI::InputTextWithHint("##ContentBrowserPathInput", "Enter directory path...", m_PathInputBuffer,
                                       UIDimension::Px(editInputW)))
        {
            if (TEFileSystem::Exists(m_PathInputBuffer) && TEFileSystem::IsDirectory(m_PathInputBuffer))
                NavigateTo(m_PathInputBuffer, true);
        }
        const bool activeNow = TimeGUI::IsItemActive() || TimeGUI::IsItemFocused();
        if (activeNow)
            m_PathEditWasActive = true;
        if (TimeGUI::Button("OK##ExitPathEdit", TEVector2(30.0f, 0.0f)))
        {
            if (TEFileSystem::Exists(m_PathInputBuffer) && TEFileSystem::IsDirectory(m_PathInputBuffer))
                NavigateTo(m_PathInputBuffer, true);
            else
                m_PathInputBuffer = m_CurrentDirectory;
            m_IsEditingPath = false;
            m_PathEditWasActive = false;
        }
        else if (m_PathEditWasActive && !activeNow)
        {
            m_PathInputBuffer = m_CurrentDirectory;
            m_IsEditingPath = false;
            m_PathEditWasActive = false;
        }
    }
    else
    {
        if (m_CachedBreadcrumbRoot != rootDir || m_CachedBreadcrumbDir != m_CurrentDirectory)
        {
            m_CachedBreadcrumbRoot = rootDir;
            m_CachedBreadcrumbDir = m_CurrentDirectory;
            m_CachedBreadcrumbs.Clear();

            const TEString rootLabel =
                (m_ActiveRoot == ContentRoot::Assets)
                    ? TEString("Assets")
                    : ((m_ActiveRoot == ContentRoot::Resources) ? TEString("Resources") : TEString("Plugins"));
            TEString normRoot = rootDir.Replace("\\", "/");
            if (normRoot.EndsWith("/"))
                normRoot = normRoot.Substr(0, normRoot.Length() - 1);
            TEString normCur = m_CurrentDirectory.Replace("\\", "/");
            if (normCur.EndsWith("/"))
                normCur = normCur.Substr(0, normCur.Length() - 1);

            if (m_ActiveRoot == ContentRoot::Plugins && m_CurrentDirectory == "Plugins://")
            {
                m_CachedBreadcrumbs.Add({"Plugins", "Plugins://", "Plugins##Crumb_0"});
            }
            else
            {
                m_CachedBreadcrumbs.Add({rootLabel, rootDir, rootLabel + "##Crumb_0"});
                TEString rel;
                if (!normRoot.IsEmpty() && normCur.StartsWith(normRoot, ESearchCase::IgnoreCase))
                {
                    rel = normCur.Substr(normRoot.Length());
                    if (rel.StartsWith("/"))
                        rel = rel.Substr(1);
                }
                if (!rel.IsEmpty())
                {
                    TEArray<TEString> parts = rel.Split("/");
                    TEString accum = normRoot;
                    for (size_t i = 0; i < parts.Num(); ++i)
                    {
                        if (parts[i].IsEmpty())
                            continue;
                        accum = accum / parts[i];
                        const uint64 segIdx = static_cast<uint64>(m_CachedBreadcrumbs.Num());
                        m_CachedBreadcrumbs.Add(
                            {parts[i], accum, parts[i] + "##Crumb_" + TEString::FromUInt64(segIdx)});
                    }
                }
            }
        }

        const auto &segs = m_CachedBreadcrumbs;
        const size_t kMaxVisibleSegs = 5u;
        const size_t startIdx = (segs.Num() > kMaxVisibleSegs) ? (segs.Num() - kMaxVisibleSegs) : 0u;
        TimeGUI::BeginPanel("##ContentBrowserBreadcrumbs", TEVector2(pathW, 28.0f), false);
        TimeGUI::BeginRow(2.0f, 24.0f, UIAlign::Center);
        if (startIdx > 0u)
        {
            if (TimeGUI::Button("...##CrumbRoot", TEVector2(0.0f, 22.0f)))
                NavigateTo(segs[0].FullPath, true);
            TimeGUI::TextMuted("/");
        }
        for (size_t i = startIdx; i < segs.Num(); ++i)
        {
            if (i > startIdx)
                TimeGUI::TextMuted("/");
            const bool isLast = (i + 1u == segs.Num());
            if (isLast)
            {
                if (EditorUtils::PrimaryButton(segs[i].ButtonId, TEVector2(0.0f, 22.0f)))
                    NavigateTo(segs[i].FullPath, true);
            }
            else if (TimeGUI::Button(segs[i].ButtonId, TEVector2(0.0f, 22.0f)))
            {
                NavigateTo(segs[i].FullPath, true);
            }
        }
        if (TimeGUI::Button("Edit##CrumbEdit", TEVector2(0.0f, 22.0f)))
        {
            m_PathInputBuffer = m_CurrentDirectory;
            m_IsEditingPath = true;
            m_FocusPathInputNextFrame = true;
            m_PathEditWasActive = false;
        }
        TimeGUI::EndRow();
        TimeGUI::EndPanel();
    }

    int32_t activeCatIdx = 0;
    for (size_t i = 0; i < m_CachedCategories.Num(); ++i)
    {
        if (m_CachedCategories[i] == m_ActiveCategoryFilter)
        {
            activeCatIdx = static_cast<int32_t>(i);
            break;
        }
    }
    if (TimeGUI::Combo("##ContentCategoryFilter", &activeCatIdx, m_CachedCategories, UIDimension::Px(catW)))
    {
        if (activeCatIdx >= 0 && static_cast<size_t>(activeCatIdx) < m_CachedCategories.Num())
            m_ActiveCategoryFilter = m_CachedCategories[static_cast<size_t>(activeCatIdx)];
    }

    if (m_SearchBar)
    {
        m_SearchBar->SetSize(TEVector2(searchW, 0.0f));
        m_SearchBar->Draw();
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    // Directory & Asset Tile View (cached + ForgeUI retained panel signal to avoid idle rebuilds)
    static const TimeGUISignalID s_ContentBrowserSignal = TimeGUI::RegisterSignal("ContentBrowserTiles");
    TEString currentSearchQuery = m_SearchBar ? m_SearchBar->GetQuery() : TEString();
    bool hasSearchQuery = !currentSearchQuery.empty();
    bool needsTileRefresh = m_TileCacheDirty || (m_CachedDir != m_CurrentDirectory) ||
                            (m_CachedCategoryFilter != m_ActiveCategoryFilter) ||
                            (m_CachedSearchQuery != currentSearchQuery);

    if (needsTileRefresh)
    {
        TimeGUI::MarkSignalDirty(s_ContentBrowserSignal);
        m_CachedDir = m_CurrentDirectory;
        m_CachedCategoryFilter = m_ActiveCategoryFilter;
        m_CachedSearchQuery = currentSearchQuery;
        m_LastTileRefreshTime = nowSec;
        m_TileCacheDirty = false;

        TEArray<UITileItem> tileItems;

        if (m_CurrentDirectory == "Plugins://" && !hasSearchQuery)
        {
            auto pluginRoots = GetEnabledPluginResourceRoots();
            for (const auto &pair : pluginRoots)
            {
                UITileItem item;
                item.ID = pair.Value;
                item.Title = pair.Key;
                item.Subtitle = "Folder";
                item.CustomDrawIcon = [](TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                {
                    float pad = 4.0f;
                    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/FolderIcon", TEVector2(min.x + pad, min.y + pad),
                                                TEVector2(max.x - pad, max.y - pad));
                };
                tileItems.push_back(item);
            }
        }
        else if (m_CurrentDirectory == "Plugins://" && hasSearchQuery)
        {
            auto pluginRoots = GetEnabledPluginResourceRoots();
            for (const auto &pair : pluginRoots)
            {
                auto files = TEFileSystem::GetFiles(pair.Value, "", true);
                for (const auto &filePath : files)
                {
                    TEString filename = filePath.GetFilename();
                    TEString ext = filePath.GetExtension();
                    TEString stem = filePath.GetStem();

                    if (!m_SearchBar->Matches(filename))
                        continue;

                    AssetEditorDescriptorComponent *desc = AssetEditorRegistry::FindDescriptorForPath(filePath);
                    bool isEngineAsset = (desc != nullptr) || EditorUtils::IsKnownAssetExtension(filePath);
                    if (!isEngineAsset)
                        continue;

                    if (m_ActiveCategoryFilter != "All")
                    {
                        if (m_ActiveCategoryFilter == "Scenes")
                        {
                            if (!AssetRegistry::MatchesAssetType(filePath, "Scene"))
                                continue;
                        }
                        else
                        {
                            TEString fileCategory = desc ? desc->Category : "";
                            if (fileCategory != m_ActiveCategoryFilter)
                                continue;
                        }
                    }

                    bool isScene = AssetRegistry::MatchesAssetType(filePath, "Scene");
                    UITileItem item;
                    item.ID = filePath;
                    item.Title = stem;
                    item.Subtitle = desc ? desc->AssetType : EditorUtils::GetAssetTypeLabel(filePath);
                    if (isScene)
                    {
                        item.CustomDrawIcon = [](TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                        {
                            float pad = 4.0f;
                            UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/SceneIcon",
                                                        TEVector2(min.x + pad, min.y + pad),
                                                        TEVector2(max.x - pad, max.y - pad));
                        };
                    }
                    else
                    {
                        item.CustomDrawIcon = [filePath, assetType = item.Subtitle](
                                                  TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                        {
                            if (AssetEditorDescriptorComponent *liveDesc =
                                    AssetEditorRegistry::FindDescriptor(assetType);
                                liveDesc && liveDesc->DrawThumbnailFn &&
                                liveDesc->DrawThumbnailFn(dl, filePath, min, max))
                                return;
                            if (!AssetEditorRegistry::DrawAssetIcon(assetType, min, max))
                            {
                                const UITheme theme = TimeGUI::GetTheme();
                                dl.AddRectFilled(min, max, theme.WidgetBase, 4.0f);
                                dl.AddRect(min, max, theme.Border, 4.0f, 1.0f);
                            }
                        };
                    }
                    tileItems.push_back(item);
                }
            }
        }
        else if (TEFileSystem::Exists(m_CurrentDirectory))
        {
            auto dirs = TEFileSystem::GetDirectories(m_CurrentDirectory, false);
            for (const auto &dirPath : dirs)
            {
                TEString filename = dirPath.GetFilename();
                if (filename.Equals("Templates", ESearchCase::IgnoreCase) && m_CurrentDirectory.EndsWith("Resources"))
                    continue;

                if (m_SearchBar && !m_SearchBar->Matches(filename))
                    continue;

                UITileItem item;
                item.ID = filename;
                item.Title = filename;
                item.Subtitle = "Folder";
                bool dirHasDirty = false;
                for (const auto &savable : EditorWorld::GetDirtySavables())
                {
                    if (savable.Path.StartsWith(dirPath))
                    {
                        dirHasDirty = true;
                        break;
                    }
                }
                item.IsDirty = dirHasDirty;

                item.CustomDrawIcon = [](TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                {
                    float pad = 4.0f;
                    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/FolderIcon", TEVector2(min.x + pad, min.y + pad),
                                                TEVector2(max.x - pad, max.y - pad));
                };
                tileItems.push_back(item);
            }

            // ── Auto-Import Scanner: Auto-generate engine asset metadata for raw source files ──
            AutoImportDirectory(m_CurrentDirectory, false);
            auto files = TEFileSystem::GetFiles(m_CurrentDirectory, "", hasSearchQuery);
            for (const auto &filePath : files)
            {
                TEString filename = filePath.GetFilename();
                TEString ext = filePath.GetExtension();
                TEString stem = filePath.GetStem();

                if (m_SearchBar && !m_SearchBar->Matches(filename))
                    continue;

                // Only recognize and show registered/supported engine asset extensions
                AssetEditorDescriptorComponent *desc = AssetEditorRegistry::FindDescriptorForPath(filePath);
                bool isEngineAsset = (desc != nullptr) || EditorUtils::IsKnownAssetExtension(filePath);
                if (!isEngineAsset)
                    continue;

                bool isScene = AssetRegistry::MatchesAssetType(filePath, "Scene");
                if (m_ActiveCategoryFilter != "All")
                {
                    if (m_ActiveCategoryFilter == "Scenes")
                    {
                        if (!isScene)
                            continue;
                    }
                    else
                    {
                        TEString fileCategory = desc ? desc->Category : "";
                        if (fileCategory != m_ActiveCategoryFilter)
                            continue;
                    }
                }

                UITileItem item;
                item.ID = hasSearchQuery ? filePath : filename;
                item.Title = stem;
                item.Subtitle = desc ? desc->AssetType : EditorUtils::GetAssetTypeLabel(filePath);

                bool isDirty = false;
                if (EditorSavableComponent *savable = EditorWorld::FindSavable(filePath))
                    isDirty = savable->IsDirty();
                else if (AssetEditorRegistry::IsAssetDirty(filePath))
                    isDirty = true;
                item.IsDirty = isDirty;

                if (isScene)
                {
                    item.CustomDrawIcon = [](TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                    {
                        float pad = 4.0f;
                        UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/SceneIcon", TEVector2(min.x + pad, min.y + pad),
                                                    TEVector2(max.x - pad, max.y - pad));
                    };
                }
                else
                {
                    item.CustomDrawIcon = [filePath, assetType = item.Subtitle](
                                              TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                    {
                        if (AssetEditorDescriptorComponent *liveDesc = AssetEditorRegistry::FindDescriptor(assetType);
                            liveDesc && liveDesc->DrawThumbnailFn && liveDesc->DrawThumbnailFn(dl, filePath, min, max))
                            return;
                        if (!AssetEditorRegistry::DrawAssetIcon(assetType, min, max))
                        {
                            dl.AddRectFilled(min, max, TEColor::FromRGBA8(40, 45, 58, 230), 4.0f);
                            dl.AddRect(min, max, TEColor::FromRGBA8(80, 90, 110, 200), 4.0f, 1.0f);
                        }
                    };
                }

                tileItems.push_back(item);
            }
        }

        if (m_TileView)
            m_TileView->SetItems(tileItems);

        if (!m_PendingRevealItemPath.IsEmpty() && m_TileView)
        {
            const TEString targetNorm = NormalizeContentPath(m_PendingRevealItemPath);
            for (size_t i = 0; i < tileItems.Num(); ++i)
            {
                const TEString itemAbs =
                    NormalizeContentPath(TEFileSystem::GetAbsolutePath(ResolveItemPath(tileItems[i].ID)));
                if (itemAbs.Equals(targetNorm, ESearchCase::IgnoreCase))
                {
                    m_TileView->SetSelectedItem(tileItems[i].ID);
                    m_SelectedPaths.Clear();
                    m_SelectedPaths.Add(ResolveItemPath(tileItems[i].ID));
                    m_SelectedPath = m_SelectedPaths[0];
                    break;
                }
            }
            m_PendingRevealItemPath.Clear();
        }
    }

    if (m_TileView)
    {
        m_LastEditor = editor;
        if (!m_TileViewCallbacksBound)
        {
            m_TileViewCallbacksBound = true;
            m_TileView->OnItemClicked = [this](const UITileItem &item)
            {
                (void)item;
                m_SelectedPaths.Clear();
                if (m_TileView)
                {
                    for (const auto &id : m_TileView->GetSelectedItems())
                    {
                        m_SelectedPaths.Add(ResolveItemPath(id));
                    }
                }
                m_SelectedPath = m_SelectedPaths.IsEmpty() ? "" : m_SelectedPaths[0];
            };
            m_TileView->OnItemDoubleClicked = [this](const UITileItem &item)
            {
                TERef<EditorLayer> ed = m_LastEditor.Lock();
                if (!ed)
                    return;
                TEString fullPath = ResolveItemPath(item.ID);
                if (TEFileSystem::IsDirectory(fullPath))
                {
                    NavigateTo(fullPath, true);
                }
                else if (AssetRegistry::MatchesAssetType(fullPath, "Scene"))
                {
                    auto loadSceneAction = [ed, fullPath]()
                    {
                        auto newScene = CreateRef<Scene>();
                        SceneSerializer serializer(newScene);
                        if (serializer.Deserialize(fullPath))
                        {
                            newScene->SetName(fullPath.GetStem());
                            newScene->SetAssetPath(fullPath);
                            ed->SetActiveScene(newScene);
                            newScene->RegisterAsSavable();
                        }
                    };

                    auto activeScene = ed->GetActiveScene();
                    if (activeScene && activeScene->IsDirty())
                    {
                        EditorWorld::RequestSavePromptWithAction(loadSceneAction);
                    }
                    else
                    {
                        loadSceneAction();
                    }
                }
                else
                {
                    AssetEditorRegistry::OpenAsset(fullPath);
                }
            };
            m_TileView->OnItemDragSource = [this](const UITileItem &item)
            {
                TEString fullPath = ResolveItemPath(item.ID);
                if (m_SelectedPaths.Size() > 1 && m_SelectedPaths.Contains(fullPath))
                {
                    EditorDragDropSystem::BeginSourcePathArray(m_SelectedPaths);
                }
                else
                {
                    EditorDragDropSystem::BeginSourceString(TE_DND_ASSET_PATH, fullPath, "Drag " + item.Title);
                }
            };
            m_TileView->OnItemDropTarget = [this](const UITileItem &item)
            {
                TERef<EditorLayer> ed = m_LastEditor.Lock();
                if (ed && item.Subtitle == "Folder")
                {
                    TEString folderPath = ResolveItemPath(item.ID);
                    EditorDragDropSystem::ExecuteTarget(DragDropTargetContext::ContentBrowserFolder, &folderPath, ed);
                }
            };
            m_TileView->OnItemContextMenu = [this](const UITileItem &item)
            {
                if (m_TileView && !m_TileView->IsItemSelected(item.ID))
                {
                    m_TileView->SetSelectedItem(item.ID);
                }
                m_SelectedPaths.Clear();
                if (m_TileView)
                {
                    for (const auto &id : m_TileView->GetSelectedItems())
                        m_SelectedPaths.Add(ResolveItemPath(id));
                }
                m_SelectedPath = m_SelectedPaths.IsEmpty() ? "" : m_SelectedPaths[0];
                m_OpenContextMenu = true;
            };
        }
        if (TimeGUI::BeginPanel("##ContentBrowserTiles", TimeGUI::GetAvailableRegion(), false))
        {
            m_TileView->Draw();
            TimeGUI::EndPanel();
        }
    }

    // Left Click in empty space clears selection
    if (TimeGUI::IsWindowHovered() && TimeGUI::IsMouseClicked(0) && !TimeGUI::IsAnyItemHovered())
    {
        if (m_TileView)
            m_TileView->ClearSelection();
        m_SelectedPath = "";
        m_SelectedPaths.Clear();
    }

    // Right Click in empty space opens context menu
    if (!m_OpenContextMenu && TimeGUI::IsWindowHovered() && TimeGUI::IsMouseClicked(1) && !TimeGUI::IsAnyItemHovered())
    {
        m_SelectedPath = "";
        m_SelectedPaths.Clear();
        if (m_TileView)
            m_TileView->ClearSelection();
        m_OpenContextMenu = true;
    }

    // Open popup outside UITileView's PushID(item.ID) scope so OpenPopup/BeginPopup IDs always match
    if (m_OpenContextMenu)
    {
        TimeGUI::OpenPopup("ContentBrowserContextMenu");
        m_OpenContextMenu = false;
    }

    // Context Menu for Content Browser (Items & Background)
    if (TimeGUI::BeginPopup("ContentBrowserContextMenu"))
    {
        size_t selectCount = m_TileView ? m_TileView->GetSelectedItems().Num() : 0;
        bool hasSelection = selectCount > 0;
        bool isSingleItem = (selectCount == 1);
        bool isDirectory = isSingleItem && !m_SelectedPath.empty() && TEFileSystem::IsDirectory(m_SelectedPath);

        if (hasSelection)
        {
            if (isSingleItem && TimeGUI::MenuItem("Open"))
            {
                if (isDirectory)
                {
                    NavigateTo(m_SelectedPath, true);
                }
                else if (AssetRegistry::MatchesAssetType(m_SelectedPath, "Scene"))
                {
                    TEString pathToOpen = m_SelectedPath;
                    auto loadSceneAction = [editor, pathToOpen]()
                    {
                        auto newScene = CreateRef<Scene>();
                        SceneSerializer serializer(newScene);
                        if (serializer.Deserialize(pathToOpen))
                        {
                            newScene->SetName(pathToOpen.GetStem());
                            newScene->SetAssetPath(pathToOpen);
                            editor->SetActiveScene(newScene);
                            newScene->RegisterAsSavable();
                        }
                    };

                    auto activeScene = editor->GetActiveScene();
                    if (activeScene && activeScene->IsDirty())
                    {
                        EditorWorld::RequestSavePromptWithAction(loadSceneAction);
                    }
                    else
                    {
                        loadSceneAction();
                    }
                }
                else
                {
                    AssetEditorRegistry::OpenAsset(m_SelectedPath);
                }
            }

            if (isSingleItem && !m_SelectedPath.empty() && TimeGUI::MenuItem("Rename"))
            {
                m_RenamingPath = m_SelectedPath;
                m_RenameBuffer = isDirectory ? m_SelectedPath.GetFilename() : m_SelectedPath.GetStem();
                m_ShowRenameModal = true;
            }

            TEString cutLabel = isSingleItem ? "Cut" : ("Cut (" + TEString::FromInt((int)selectCount) + " items)");
            if (TimeGUI::MenuItem(cutLabel, "Ctrl+X"))
            {
                m_ClipboardPaths.Clear();
                if (m_TileView)
                {
                    for (const auto &id : m_TileView->GetSelectedItems())
                        m_ClipboardPaths.Add(ResolveItemPath(id));
                }
                m_ClipboardPath = m_ClipboardPaths.IsEmpty() ? "" : m_ClipboardPaths[0];
                m_ClipboardIsCut = true;
            }

            TEString copyLabel = isSingleItem ? "Copy" : ("Copy (" + TEString::FromInt((int)selectCount) + " items)");
            if (TimeGUI::MenuItem(copyLabel, "Ctrl+C"))
            {
                m_ClipboardPaths.Clear();
                if (m_TileView)
                {
                    for (const auto &id : m_TileView->GetSelectedItems())
                        m_ClipboardPaths.Add(ResolveItemPath(id));
                }
                m_ClipboardPath = m_ClipboardPaths.IsEmpty() ? "" : m_ClipboardPaths[0];
                m_ClipboardIsCut = false;
            }

            TEString moveLabel =
                isSingleItem ? "Move To..." : ("Move To... (" + TEString::FromInt((int)selectCount) + " items)");
            if (TimeGUI::MenuItem(moveLabel))
            {
                TEString destFolder = PlatformUtils::OpenFolder(m_CurrentDirectory);
                if (!destFolder.IsEmpty() && TEFileSystem::Exists(destFolder) && TEFileSystem::IsDirectory(destFolder))
                {
                    TEString activeScenePath =
                        (editor && editor->GetActiveScene()) ? editor->GetActiveScene()->GetAssetPath() : "";
                    if (m_TileView)
                    {
                        for (const auto &id : m_TileView->GetSelectedItems())
                        {
                            TEString src = ResolveItemPath(id);
                            if (!TEFileSystem::Exists(src))
                                continue;
                            if (!activeScenePath.empty() && src.Equals(activeScenePath, ESearchCase::IgnoreCase))
                            {
                                TE_CORE_WARN("Cannot move the currently opened active scene: '{0}'.", src);
                                continue;
                            }
                            TEString dest = destFolder / src.GetFilename();
                            if (dest == src || TEFileSystem::Exists(dest))
                                continue;
                            AssetEditorRegistry::CloseAsset(src);
                            EditorWorld::UnregisterSavable(src);
                            if (TEFileSystem::Rename(src, dest))
                            {
                                AssetRegistry::InvalidateAssetType(src);
                                m_TileCacheDirty = true;
                            }
                        }
                        m_TileView->ClearSelection();
                    }
                    m_SelectedPath = "";
                    m_SelectedPaths.Clear();
                }
            }

            TEString dupLabel =
                isSingleItem ? "Duplicate" : ("Duplicate (" + TEString::FromInt((int)selectCount) + " items)");
            if (TimeGUI::MenuItem(dupLabel, "Ctrl+D"))
            {
                if (m_TileView)
                {
                    for (const auto &id : m_TileView->GetSelectedItems())
                    {
                        TEString src = ResolveItemPath(id);
                        if (TEFileSystem::Exists(src) && !TEFileSystem::IsDirectory(src))
                        {
                            TEString parentDir = src.GetParentPath();
                            TEString stem = src.GetStem();
                            TEString ext = src.GetExtension();
                            TEString dest;
                            int counter = 1;
                            do
                            {
                                dest = parentDir / (stem + " - Copy" +
                                                    (counter > 1 ? (" " + TEString::FromInt(counter)) : "") + ext);
                                counter++;
                            } while (TEFileSystem::Exists(dest));

                            if (TEFileSystem::CopyFile(src, dest, true))
                                m_TileCacheDirty = true;
                        }
                    }
                }
            }

            TEString deleteLabel =
                isSingleItem ? "Delete" : ("Delete (" + TEString::FromInt((int)selectCount) + " items)");
            if (TimeGUI::MenuItem(deleteLabel, "Delete"))
            {
                TEString activeScenePath =
                    (editor && editor->GetActiveScene()) ? editor->GetActiveScene()->GetAssetPath() : "";

                if (m_TileView)
                {
                    for (const auto &id : m_TileView->GetSelectedItems())
                    {
                        TEString target = ResolveItemPath(id);
                        if (!activeScenePath.empty() && target.Equals(activeScenePath, ESearchCase::IgnoreCase))
                        {
                            TE_CORE_WARN("Cannot remove the currently opened active scene: '{0}'. Please switch to "
                                         "another scene first.",
                                         target);
                            continue;
                        }

                        if (TEFileSystem::Exists(target))
                        {
                            AssetEditorRegistry::CloseAsset(target);
                            EditorWorld::UnregisterSavable(target);
                            if (TEFileSystem::IsDirectory(target))
                                TEFileSystem::RemoveAll(target);
                            else
                                AssetManager::DeleteAsset(target);
                            m_TileCacheDirty = true;
                        }
                    }
                    m_TileView->ClearSelection();
                }
                m_SelectedPath = "";
                m_SelectedPaths.Clear();
            }

            TimeGUI::Separator();

            // Reimport & Custom Per-Asset Context Actions for Selected Asset
            if (isSingleItem && !TEFileSystem::IsDirectory(m_SelectedPath))
            {
                AssetEditorDescriptorComponent *descForAsset =
                    AssetEditorRegistry::FindDescriptorForPath(m_SelectedPath);
                if (descForAsset)
                {
                    if (descForAsset->SupportsReimport)
                    {
                        if (TimeGUI::MenuItem("Reimport"))
                        {
                            AssetManager::ReimportAsset(m_SelectedPath);
                        }
                        if (TimeGUI::MenuItem("Reimport With New File..."))
                        {
                            TEString filter = AssetEditorRegistry::BuildImportFileDialogFilter();
                            TEString newSrc = PlatformUtils::OpenFile(filter.c_str());
                            if (!newSrc.IsEmpty())
                            {
                                AssetManager::ReimportAssetWithNewSource(m_SelectedPath, newSrc);
                            }
                        }
                        TimeGUI::Separator();
                    }

                    // Let the owning AssetEditor descriptor (engine or plugin) append its own context actions
                    if (descForAsset->ContextMenuFn)
                        descForAsset->ContextMenuFn(m_SelectedPath);
                }

                if (TimeGUI::MenuItem("Show in Local History"))
                {
                    VCSToolbarOverlay::InspectFileHistory(m_SelectedPath);
                }
                TimeGUI::Separator();
            }
        }

        if (TimeGUI::BeginMenu("Create New"))
        {
            if (TimeGUI::MenuItem("Folder"))
            {
                TEString newFolder = m_CurrentDirectory / "NewFolder";
                int counter = 1;
                while (TEFileSystem::Exists(newFolder))
                {
                    newFolder = m_CurrentDirectory / ("NewFolder (" + TEString::FromInt(counter++) + ")");
                }
                TEFileSystem::CreateDirectory(newFolder);
            }

            TimeGUI::Separator();

            if (TimeGUI::MenuItem("Scene (.teasset)"))
            {
                EditorUtils::FileBrowserConfig config;
                config.Title = "Create Scene";
                config.ActionButtonText = "Create";
                config.DefaultFilename = "NewScene";
                config.FilterExtension = ".teasset";
                config.AllowFilenameInput = true;
                config.InitialDirectory = m_CurrentDirectory;

                EditorUtils::OpenFileBrowser(config,
                                             [this, editor](const TEString &chosenPath)
                                             {
                                                 auto newScene = CreateRef<Scene>();
                                                 newScene->SetName(chosenPath.GetStem());
                                                 newScene->SetAssetPath(chosenPath);
                                                 newScene->CreateEntity("Main Camera");
                                                 SceneSerializer serializer(newScene);
                                                 serializer.Serialize(chosenPath);
                                                 TE_CORE_INFO("Created New Scene: {0}", chosenPath);
                                             });
            }

            if (TimeGUI::MenuItem("Material (.teasset)"))
            {
                TEString newMatPath = m_CurrentDirectory / "NewMaterial.teasset";
                int counter = 1;
                while (TEFileSystem::Exists(newMatPath))
                {
                    newMatPath = m_CurrentDirectory / ("NewMaterial (" + TEString::FromInt(counter++) + ").teasset");
                }
                TEFileSystem::WriteAllText(newMatPath,
                                           "Material: " + newMatPath.GetStem() + "\nAlbedo: 1.0 1.0 1.0 1.0\n");
            }

            if (TimeGUI::MenuItem("Script (.teasset)"))
            {
                TEString newScriptPath = m_CurrentDirectory / "NewScript.teasset";
                int counter = 1;
                while (TEFileSystem::Exists(newScriptPath))
                {
                    newScriptPath = m_CurrentDirectory / ("NewScript (" + TEString::FromInt(counter++) + ").teasset");
                }
                TEFileSystem::WriteAllText(newScriptPath,
                                           "// @AssetType: TScript\nfunction OnUpdate(deltaTime) {\n}\n");
            }

            if (TimeGUI::MenuItem("C++ Class..."))
            {
                TEString suggestedSub;
                const TEString assetsDir = Project::GetAssetDirectory().Replace("\\", "/");
                const TEString curDir = m_CurrentDirectory.Replace("\\", "/");
                if (!assetsDir.IsEmpty() && curDir.StartsWith(assetsDir, ESearchCase::IgnoreCase) &&
                    curDir.Length() > assetsDir.Length())
                {
                    suggestedSub = curDir.Mid(assetsDir.Length());
                    while (suggestedSub.StartsWith("/"))
                        suggestedSub = suggestedSub.Mid(1);
                }
                NewCppClassModal::OpenModal(suggestedSub);
            }

            TimeGUI::Separator();

            if (TimeGUI::BeginMenu("Gameplay"))
            {
                auto createTypedAsset = [&](const TEString &typeName)
                {
                    const auto *desc = AssetTypeRegistry::Get().FindByName(typeName);
                    if (!desc)
                        return;
                    static uint64 s_CreateSeq = 0xE000000000000001ULL;
                    AssetHandle tempHandle = s_CreateSeq++;
                    AssetWorld::Get().CreateAssetEntity(tempHandle, desc->TypeID, desc->TypeName, typeName,
                                                        m_CurrentDirectory);
                    if (desc->OnContentBrowserCreateFn)
                        desc->OnContentBrowserCreateFn(AssetWorld::Get(), tempHandle, m_CurrentDirectory);
                    AssetWorld::Get().DestroyAssetEntity(tempHandle);
                };
                if (TimeGUI::MenuItem("Game Manager (.teasset)"))
                    createTypedAsset("GameManager");
                if (TimeGUI::MenuItem("Player Character (.teasset)"))
                    createTypedAsset("Player");
                if (TimeGUI::MenuItem("Player Controller (.teasset)"))
                    createTypedAsset("PlayerController");
                TimeGUI::EndMenu();
            }

            TimeGUI::Separator();

            if (TimeGUI::MenuItem("More Asset Types (Picker)..."))
            {
                AssetEditorRegistry::OpenAssetPicker(m_CurrentDirectory);
            }

            TimeGUI::EndMenu();
        }

        if (TimeGUI::MenuItem("Create Asset (Picker)..."))
        {
            AssetEditorRegistry::OpenAssetPicker(m_CurrentDirectory);
        }

        if (TimeGUI::MenuItem("Import Asset..."))
        {
            AssetEditorRegistry::OpenImportDialog(m_CurrentDirectory);
        }

        bool canPaste =

            !m_ClipboardPaths.IsEmpty() || (!m_ClipboardPath.empty() && TEFileSystem::Exists(m_ClipboardPath));
        if (TimeGUI::MenuItem("Paste", "Ctrl+V", false, canPaste))
        {
            PasteClipboard(m_CurrentDirectory);
        }

        TimeGUI::Separator();

        if (TimeGUI::MenuItem("Select All", "Ctrl+A"))
        {
            if (m_TileView)
                m_TileView->SelectAll();
            m_SelectedPaths.Clear();
            if (m_TileView)
            {
                for (const auto &id : m_TileView->GetSelectedItems())
                    m_SelectedPaths.Add(ResolveItemPath(id));
            }
            m_SelectedPath = m_SelectedPaths.IsEmpty() ? "" : m_SelectedPaths[0];
        }

        if (TimeGUI::MenuItem("Show in Explorer"))
        {
            TEString pathToOpen = hasSelection ? m_SelectedPath : m_CurrentDirectory;
            TEString absPath = TEFileSystem::GetAbsolutePath(pathToOpen);
#if defined(TE_PLATFORM_WINDOWS)
            TEString cmd = "explorer.exe /select,\"" + absPath + "\"";
            system(cmd.c_str());
#endif
        }

        TimeGUI::EndPopup();
    }

    TimeGUI::EndWindow();
}

void ContentBrowserPanel::DrawRenameModal()
{
    if (!m_ShowRenameModal)
        return;

    if (TimeGUI::BeginModal("Rename Asset", &m_ShowRenameModal, TEVector2(360.0f, 150.0f)))
    {
        TimeGUI::Text("Enter new name:");
        TimeGUI::InputText("##RenameInput", m_RenameBuffer);

        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::Button("Rename"))
        {
            if (!m_RenamingPath.empty() && !m_RenameBuffer.empty() && TEFileSystem::Exists(m_RenamingPath))
            {
                bool isDir = TEFileSystem::IsDirectory(m_RenamingPath);
                TEString parentDir = m_RenamingPath.GetParentPath();
                TEString newName = m_RenameBuffer;
                if (!isDir)
                {
                    TEString origExt = m_RenamingPath.GetExtension();
                    if (!origExt.empty() && newName.GetExtension().empty())
                        newName += origExt;
                }
                TEString destPath = parentDir / newName;
                if (destPath != m_RenamingPath && !TEFileSystem::Exists(destPath))
                {
                    AssetEditorRegistry::CloseAsset(m_RenamingPath);
                    EditorWorld::UnregisterSavable(m_RenamingPath);
                    if (TEFileSystem::Rename(m_RenamingPath, destPath))
                    {
                        AssetRegistry::InvalidateAssetType(m_RenamingPath);
                        m_SelectedPath = destPath;
                        m_SelectedPaths.Clear();
                        m_SelectedPaths.Add(destPath);
                        m_TileCacheDirty = true;
                    }
                }
            }
            m_RenamingPath = "";
            m_ShowRenameModal = false;
        }
        if (TimeGUI::Button("Cancel"))
        {
            m_RenamingPath = "";
            m_ShowRenameModal = false;
        }
        TimeGUI::EndRow();
        TimeGUI::EndModal();
    }
}

void ContentBrowserPanel::PasteClipboard(const TEString &targetFolder)
{
    TEArray<TEString> pathsToPaste = m_ClipboardPaths;
    if (pathsToPaste.IsEmpty() && !m_ClipboardPath.empty())
        pathsToPaste.Add(m_ClipboardPath);

    if (pathsToPaste.IsEmpty())
        return;

    for (const auto &srcPath : pathsToPaste)
    {
        if (!TEFileSystem::Exists(srcPath))
            continue;

        TEString filename = srcPath.GetFilename();
        TEString destPath = targetFolder / filename;

        if (destPath == srcPath)
        {
            TEString stem = srcPath.GetStem();
            TEString ext = srcPath.GetExtension();
            int counter = 1;
            do
            {
                destPath =
                    targetFolder / (stem + " - Copy" + (counter > 1 ? (" " + TEString::FromInt(counter)) : "") + ext);
                counter++;
            } while (TEFileSystem::Exists(destPath));
        }

        if (TEFileSystem::IsDirectory(srcPath))
        {
            if (m_ClipboardIsCut)
            {
                if (destPath != srcPath && !TEFileSystem::Exists(destPath))
                {
                    if (TEFileSystem::Rename(srcPath, destPath))
                        m_TileCacheDirty = true;
                }
            }
        }
        else
        {
            if (m_ClipboardIsCut)
            {
                if (destPath != srcPath && !TEFileSystem::Exists(destPath))
                {
                    AssetEditorRegistry::CloseAsset(srcPath);
                    EditorWorld::UnregisterSavable(srcPath);
                    if (TEFileSystem::Rename(srcPath, destPath))
                    {
                        AssetRegistry::InvalidateAssetType(srcPath);
                        m_TileCacheDirty = true;
                    }
                }
            }
            else
            {
                if (TEFileSystem::CopyFile(srcPath, destPath, true))
                    m_TileCacheDirty = true;
            }
        }
    }

    if (m_ClipboardIsCut)
    {
        m_ClipboardPaths.Clear();
        m_ClipboardPath = "";
        m_ClipboardIsCut = false;
    }
}

bool ContentBrowserPanel::OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    if (!m_Focused)
        return false;

    if (shortcutId == "Editor_SelectAll")
    {
        if (m_TileView)
        {
            m_TileView->SelectAll();
            m_SelectedPaths.Clear();
            for (const auto &id : m_TileView->GetSelectedItems())
                m_SelectedPaths.Add(m_CurrentDirectory / id);
            m_SelectedPath = m_SelectedPaths.IsEmpty() ? "" : m_SelectedPaths[0];
            return true;
        }
    }

    if (shortcutId == "Editor_ClearSelection")
    {
        if (m_TileView)
            m_TileView->ClearSelection();
        m_SelectedPath = "";
        m_SelectedPaths.Clear();
        return true;
    }

    if (shortcutId == "Editor_Copy")
    {
        m_ClipboardPaths.Clear();
        if (m_TileView)
        {
            for (const auto &id : m_TileView->GetSelectedItems())
            {
                TEString p = m_CurrentDirectory / id;
                if (TEFileSystem::Exists(p))
                    m_ClipboardPaths.Add(p);
            }
        }
        if (m_ClipboardPaths.IsEmpty() && !m_SelectedPath.empty() && TEFileSystem::Exists(m_SelectedPath))
            m_ClipboardPaths.Add(m_SelectedPath);

        if (!m_ClipboardPaths.IsEmpty())
        {
            m_ClipboardPath = m_ClipboardPaths[0];
            m_ClipboardIsCut = false;
            return true;
        }
    }

    if (shortcutId == "Editor_Cut")
    {
        m_ClipboardPaths.Clear();
        if (m_TileView)
        {
            for (const auto &id : m_TileView->GetSelectedItems())
            {
                TEString p = m_CurrentDirectory / id;
                if (TEFileSystem::Exists(p))
                    m_ClipboardPaths.Add(p);
            }
        }
        if (m_ClipboardPaths.IsEmpty() && !m_SelectedPath.empty() && TEFileSystem::Exists(m_SelectedPath))
            m_ClipboardPaths.Add(m_SelectedPath);

        if (!m_ClipboardPaths.IsEmpty())
        {
            m_ClipboardPath = m_ClipboardPaths[0];
            m_ClipboardIsCut = true;
            return true;
        }
    }

    if (shortcutId == "Editor_Paste")
    {
        if (!m_ClipboardPaths.IsEmpty() || (!m_ClipboardPath.empty() && TEFileSystem::Exists(m_ClipboardPath)))
        {
            PasteClipboard(m_CurrentDirectory);
            return true;
        }
    }

    if (shortcutId == "Editor_Duplicate")
    {
        TESet<TEString> selectedIDs = m_TileView ? m_TileView->GetSelectedItems() : TESet<TEString>();
        if (selectedIDs.IsEmpty() && !m_SelectedPath.empty())
            selectedIDs.Add(m_SelectedPath.GetFilename());

        for (const auto &id : selectedIDs)
        {
            TEString src = m_CurrentDirectory / id;
            if (TEFileSystem::Exists(src) && !TEFileSystem::IsDirectory(src))
            {
                TEString stem = src.GetStem();
                TEString ext = src.GetExtension();
                TEString dest;
                int counter = 1;
                do
                {
                    dest = m_CurrentDirectory /
                           (stem + " - Copy" + (counter > 1 ? (" " + TEString::FromInt(counter)) : "") + ext);
                    counter++;
                } while (TEFileSystem::Exists(dest));

                TEFileSystem::CopyFile(src, dest, true);
            }
        }
        return !selectedIDs.IsEmpty();
    }

    if (shortcutId == "Editor_DeleteSelected")
    {
        TESet<TEString> selectedIDs = m_TileView ? m_TileView->GetSelectedItems() : TESet<TEString>();
        if (selectedIDs.IsEmpty() && !m_SelectedPath.empty())
            selectedIDs.Add(m_SelectedPath.GetFilename());

        if (selectedIDs.IsEmpty())
            return false;

        TEString activeScenePath = (editor && editor->GetActiveScene()) ? editor->GetActiveScene()->GetAssetPath() : "";

        for (const auto &id : selectedIDs)
        {
            TEString targetPath = ResolveItemPath(id);
            if (!activeScenePath.empty() && targetPath.Equals(activeScenePath, ESearchCase::IgnoreCase))
            {
                TE_CORE_WARN(
                    "Cannot remove the currently opened active scene: '{0}'. Please switch to another scene first.",
                    targetPath);
                continue;
            }

            if (TEFileSystem::Exists(targetPath))
            {
                AssetEditorRegistry::CloseAsset(targetPath);
                EditorWorld::UnregisterSavable(targetPath);
                if (TEFileSystem::IsDirectory(targetPath))
                    TEFileSystem::RemoveAll(targetPath);
                else
                    AssetManager::DeleteAsset(targetPath);
                m_TileCacheDirty = true;
            }
        }

        if (m_TileView)
            m_TileView->ClearSelection();
        m_SelectedPath = "";
        m_SelectedPaths.Clear();
        return true;
    }

    return false;
}

static EditorPanelComponent BuildContentBrowserPanelDesc()
{
    auto panel = CreateRef<ContentBrowserPanel>();

    EditorModalComponent renameModal;
    renameModal.ModalId = "rename_asset";
    renameModal.Title = "Rename Asset";
    renameModal.Priority = 140;
    renameModal.IsOpenFn = [panel]() { return panel->IsRenameModalOpen(); };
    renameModal.DrawFn = [panel]() { panel->DrawRenameModal(); };
    renameModal.OpenForCaptureFn = [panel](const TEString &) { panel->OpenRenameModalForCapture(); };
    renameModal.CloseForCaptureFn = [panel]() { panel->CloseRenameModal(); };
    EditorWorld::RegisterModal(renameModal);

    UICaptureTargetDesc ctxCap;
    ctxCap.TargetId = "popup/content_browser_context";
    ctxCap.Category = EUICaptureCategory::Popup;
    ctxCap.Description = "Content Browser Context Action Menu";
    ctxCap.WarmupFrames = 6u;
    ctxCap.SupportsInputAudit = true;
    ctxCap.PrepareFn = [panel](const TEString &)
    {
        EditorWorld::SetPanelOpen("ContentBrowser", true);
        TimeGUI::ActivateDockedWindowTab(panel->GetTitle());
        panel->RequestOpenContextMenuForCapture();
        return true;
    };
    ctxCap.RestoreFn = [panel]()
    {
        panel->ClearContextMenuCapture();
        TimeGUI::CloseCurrentPopup();
    };
    EditorWorld::RegisterCaptureTarget(ctxCap);

    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = true;
    desc.ManagesOwnWindow = true;
    desc.OnAttachFn = [panel]() { panel->OnAttach(); };
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.OnShortcutFn = [panel](const TEString &sc, TERef<EditorLayer> ed) { return panel->OnShortcut(sc, ed); };
    desc.RevealAssetFn = [panel](const TEString &assetPath) { return panel->RevealAsset(assetPath); };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(ContentBrowserPanel, BuildContentBrowserPanelDesc);
