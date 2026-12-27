#include "PreRequisites.h"
#include "Editor/Panels/ContentBrowserPanel.hpp"
#include "AssetManager.hpp"
#include "AssetRegistry.hpp"
#include "Project/Project.hpp"
#include "SceneSerializer.hpp"
#include "AssetEditorRegistry.hpp"
#include "EditorSaveManager.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Widgets/UITileView.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Utils/PlatformUtils.hpp"
#include "TimeGUI.hpp"
#include "Editor/DragDrop/DragDropManager.hpp"
#include "Editor/ToolbarOverlays/VCSToolbarOverlay.hpp"
#include "Plugin/PluginManager.hpp"

ContentBrowserPanel::ContentBrowserPanel() : IEditorPanel("Content Browser")
{
    m_SearchBar = CreateRef<UISearchBar>("Search assets...", "##ContentBrowserSearchBar");
    m_TileView = CreateRef<UITileView>(TEVector2(96.0f, 110.0f), "##ContentBrowserTileView");

    m_TileView->OnItemDragSource = [this](const UITileItem &item)
    {
        if (m_TileView->GetSelectedItems().Size() > 1 && m_TileView->IsItemSelected(item.ID))
        {
            TEArray<TEString> paths;
            for (const auto &selectedId : m_TileView->GetSelectedItems())
                paths.Add(selectedId);
            DragDropManager::BeginSourcePathArray(paths, TEString::FromInt((int)paths.Size()) + " Items");
        }
        else
        {
            DragDropManager::BeginSourceString(TE_DND_ASSET_PATH, item.ID, item.Title);
        }
    };
}

void ContentBrowserPanel::OnAttach() {}

TEString ContentBrowserPanel::GetProjectAssetsDirectory() const { return Project::GetAssetDirectory(); }

TEString ContentBrowserPanel::GetEngineResourcesDirectory() const
{
    TEString searchStarts[] = {Project::GetProjectDirectory(), TEFileSystem::GetCurrentWorkingDirectory()};
    for (const auto &start : searchStarts)
    {
        TEString curr = start;
        while (!curr.empty())
        {
            if (curr.GetFilename() == "Resources" && TEFileSystem::Exists(curr / "Editor"))
            {
                return TEFileSystem::GetAbsolutePath(curr);
            }
            TEString candidate = curr / "Resources";
            if (TEFileSystem::Exists(candidate) && TEFileSystem::Exists(candidate / "Editor"))
            {
                return TEFileSystem::GetAbsolutePath(candidate);
            }
            if (!curr.HasParentPath() || curr.GetParentPath() == curr)
                break;
            curr = curr.GetParentPath();
        }
    }

    if (TEFileSystem::Exists("Resources"))
        return TEFileSystem::GetAbsolutePath("Resources");

    return "Resources";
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

        auto importEditor = AssetEditorRegistry::GetEditorForImportExtension(ext);
        if (importEditor)
        {
            TEString targetExt = importEditor->GetImportTargetExtension(ext);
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
                    config.AssetType = importEditor->GetAssetType();
                    importEditor->OnInitImportConfig(config);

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

    if (!TimeGUI::Begin(GetTitle().c_str(), &m_Visible))
    {
        TimeGUI::End();
        return;
    }

    m_Focused = TimeGUI::IsWindowFocused(TimeGUIFocusedFlags_RootAndChildWindows);
    m_Hovered = TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_RootAndChildWindows);

    double nowSec = TimeGUI::GetTime();
    if (nowSec - m_LastPluginCheckTime >= 2.0)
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

    if (m_CurrentDirectory.empty() || (m_CurrentDirectory != "Plugins://" && !TEFileSystem::Exists(m_CurrentDirectory)))
    {
        NavigateTo(rootDir, true);
    }

    // Navigation History Icon Buttons: Back (<) and Forth (>) via EditorUtils
    bool canBack = CanNavigateBack() || (m_CurrentDirectory != rootDir);
    if (EditorUtils::DrawNavIconButton("##NavBack", false, canBack))
    {
        NavigateBack();
    }
    TimeGUI::SameLine(0, 2);

    bool canForth = CanNavigateForward();
    if (EditorUtils::DrawNavIconButton("##NavForward", true, canForth))
    {
        NavigateForward();
    }
    TimeGUI::SameLine(0, 8);

    // Content Root Switcher Buttons (Assets / Resources)
    bool isAssets = (m_ActiveRoot == ContentRoot::Assets);
    if (isAssets)
    {
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.27f, 0.33f, 1.0f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.30f, 0.34f, 0.42f, 1.0f));
    }
    if (TimeGUI::Button("Assets"))
    {
        SetActiveRoot(ContentRoot::Assets);
    }
    if (isAssets)
        TimeGUI::PopStyleColor(2);

    TimeGUI::SameLine(0, 4);

    bool isResources = (m_ActiveRoot == ContentRoot::Resources);
    if (isResources)
    {
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.27f, 0.33f, 1.0f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.30f, 0.34f, 0.42f, 1.0f));
    }
    if (TimeGUI::Button("Resources"))
    {
        SetActiveRoot(ContentRoot::Resources);
    }
    if (isResources)
        TimeGUI::PopStyleColor(2);

    if (hasPluginResources)
    {
        TimeGUI::SameLine(0, 4);
        bool isPlugins = (m_ActiveRoot == ContentRoot::Plugins);
        if (isPlugins)
        {
            TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.24f, 0.27f, 0.33f, 1.0f));
            TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.30f, 0.34f, 0.42f, 1.0f));
        }
        if (TimeGUI::Button("Plugins"))
        {
            SetActiveRoot(ContentRoot::Plugins);
        }
        if (isPlugins)
            TimeGUI::PopStyleColor(2);
    }

    TimeGUI::SameLine(0, 8);

    // Green + Import Button
    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.18f, 0.65f, 0.28f, 1.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.24f, 0.78f, 0.36f, 1.0f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonActive, TEVector4(0.14f, 0.55f, 0.22f, 1.0f));
    bool importClicked = EditorUtils::SuccessButton("     Import");
    {
        TEVector2 bMin = TimeGUI::GetItemRectMin();
        TEVector2 bMax = TimeGUI::GetItemRectMax();
        float h = bMax.y - bMin.y;
        float iconSz = h * 0.68f;
        float padY = (h - iconSz) * 0.5f;
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        UIIconAtlas::Get().DrawIcon(dl, "UI/ImportIcon", TEVector2(bMin.x + 6.0f, bMin.y + padY),
                                    TEVector2(bMin.x + 6.0f + iconSz, bMin.y + padY + iconSz));
    }
    TimeGUI::PopStyleColor(3);
    if (importClicked)
    {
        AssetEditorRegistry::OpenImportDialog(m_CurrentDirectory);
        m_TileCacheDirty = true;
    }

    TimeGUI::SameLine(0, 10);

    // Interactive & Editable Path Input Bar (Dynamically fitted with Search Bar)
    float searchBarWidth = 220.0f;
    float availWidth = TimeGUI::GetContentRegionAvail().x;
    float pathWidth = availWidth - searchBarWidth - 12.0f;
    if (pathWidth < 80.0f)
        pathWidth = 80.0f;
    TimeGUI::SetNextItemWidth(pathWidth);

    if (m_PathInputBuffer.empty() || (!m_IsEditingPath && m_PathInputBuffer != m_CurrentDirectory))
    {
        m_PathInputBuffer = m_CurrentDirectory;
    }

    if (TimeGUI::InputTextWithHint("##ContentBrowserPathInput", "Enter directory path...", m_PathInputBuffer,
                                   TimeGUIInputTextFlags_EnterReturnsTrue | TimeGUIInputTextFlags_AutoSelectAll))
    {
        if (TEFileSystem::Exists(m_PathInputBuffer) && TEFileSystem::IsDirectory(m_PathInputBuffer))
        {
            NavigateTo(m_PathInputBuffer, true);
        }
        else
        {
            m_PathInputBuffer = m_CurrentDirectory;
        }
    }
    m_IsEditingPath = TimeGUI::IsItemActive();

    TimeGUI::SameLine(0, 8.0f);
    if (m_SearchBar)
    {
        m_SearchBar->SetSize(TEVector2(searchBarWidth, 0.0f));
        m_SearchBar->Draw();
    }

    TimeGUI::Separator();

    // Dynamic Category Quick Filters (cached, invalidated only when registered editor count changes)
    const auto &registeredEditors = AssetEditorRegistry::GetRegisteredEditors();
    if (m_CachedCategories.IsEmpty() || m_CachedEditorCount != registeredEditors.Num())
    {
        m_CachedCategories.Clear();
        m_CachedCategories.Add("All");
        m_CachedCategories.Add("Scenes");
        for (const auto &ed : registeredEditors)
        {
            if (!ed)
                continue;
            TEString cat = ed->GetAssetCategory();
            if (!cat.empty() && !m_CachedCategories.Contains(cat))
                m_CachedCategories.Add(cat);
        }
        m_CachedEditorCount = registeredEditors.Num();
    }

    if (!m_CachedCategories.Contains(m_ActiveCategoryFilter))
        m_ActiveCategoryFilter = "All";

    for (size_t i = 0; i < m_CachedCategories.Num(); ++i)
    {
        bool isSelected = (m_ActiveCategoryFilter == m_CachedCategories[i]);
        if (isSelected)
        {
            TimeGUI::PushStyleColor(TimeGUI::TimeGUICol_Button, TEVector4(0.25f, 0.28f, 0.35f, 1.0f));
            TimeGUI::PushStyleColor(TimeGUI::TimeGUICol_ButtonHovered, TEVector4(0.32f, 0.36f, 0.44f, 1.0f));
        }

        if (TimeGUI::Button(m_CachedCategories[i].c_str()))
        {
            m_ActiveCategoryFilter = m_CachedCategories[i];
        }

        if (isSelected)
            TimeGUI::PopStyleColor(2);

        TimeGUI::SameLine();
    }
    TimeGUI::NewLine();
    TimeGUI::Separator();

    // Directory & Asset Tile View (cached to avoid per-frame filesystem & .teasset header scans)
    TEString currentSearchQuery = m_SearchBar ? m_SearchBar->GetQuery() : TEString();
    bool hasSearchQuery = !currentSearchQuery.empty();
    bool needsTileRefresh = m_TileCacheDirty || (m_CachedDir != m_CurrentDirectory) ||
                            (m_CachedCategoryFilter != m_ActiveCategoryFilter) ||
                            (m_CachedSearchQuery != currentSearchQuery);

    if (needsTileRefresh)
    {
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
            item.BadgeText = "PLUGIN";
            item.BadgeColor = TEVector4(0.25f, 0.55f, 0.85f, 1.0f);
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

                auto registeredEditor = AssetEditorRegistry::GetEditorForPath(filePath);
                bool isEngineAsset = (registeredEditor != nullptr) || EditorUtils::IsKnownAssetExtension(filePath);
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
                        TEString fileCategory = registeredEditor ? registeredEditor->GetAssetCategory() : "";
                        if (fileCategory != m_ActiveCategoryFilter)
                            continue;
                    }
                }

                bool isScene = AssetRegistry::MatchesAssetType(filePath, "Scene");
                UITileItem item;
                item.ID = filePath;
                item.Title = stem;
                item.Subtitle =
                    registeredEditor ? registeredEditor->GetAssetType() : EditorUtils::GetAssetTypeLabel(filePath);
                item.BadgeText = ext.IsEmpty() ? "FILE" : ext.Mid(1);
                item.BadgeColor = isScene ? TEVector4(0.25f, 0.55f, 0.90f, 1.0f)
                                          : (registeredEditor ? TEVector4(0.25f, 0.75f, 0.55f, 1.0f)
                                                              : TEVector4(0.45f, 0.48f, 0.55f, 1.0f));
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
                    item.CustomDrawIcon = [registeredEditor, filePath, assetType = item.Subtitle](
                                              TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                    {
                        if (registeredEditor && registeredEditor->DrawThumbnail(filePath, min, max))
                            return;
                        if (!AssetEditorRegistry::DrawAssetIcon(assetType, min, max))
                        {
                            dl.AddRectFilled(min, max, TIMEGUI_COL32(40, 45, 58, 230), 4.0f);
                            dl.AddRect(min, max, TIMEGUI_COL32(80, 90, 110, 200), 4.0f, 0, 1.0f);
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
            item.BadgeText = "DIR";
            bool dirHasDirty = false;
            for (const auto &savable : EditorSaveManager::GetDirtySavables())
            {
                if (savable && savable->GetSavablePath().StartsWith(dirPath))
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
            auto registeredEditor = AssetEditorRegistry::GetEditorForPath(filePath);
            bool isEngineAsset = (registeredEditor != nullptr) || EditorUtils::IsKnownAssetExtension(filePath);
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
                    TEString fileCategory = registeredEditor ? registeredEditor->GetAssetCategory() : "";
                    if (fileCategory != m_ActiveCategoryFilter)
                        continue;
                }
            }

            UITileItem item;
            item.ID = hasSearchQuery ? filePath : filename;
            item.Title = stem;
            item.Subtitle =
                registeredEditor ? registeredEditor->GetAssetType() : EditorUtils::GetAssetTypeLabel(filePath);
            item.BadgeText = ext.IsEmpty() ? "FILE" : ext.Mid(1);

            bool isDirty = false;
            if (auto savable = EditorSaveManager::FindSavable(filePath))
                isDirty = savable->IsDirty();
            else if (AssetEditorRegistry::IsAssetDirty(filePath))
                isDirty = true;
            item.IsDirty = isDirty;

            if (isScene)
            {
                item.BadgeColor = TEVector4(0.25f, 0.55f, 0.90f, 1.0f);
                item.CustomDrawIcon = [](TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                {
                    float pad = 4.0f;
                    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/SceneIcon", TEVector2(min.x + pad, min.y + pad),
                                                TEVector2(max.x - pad, max.y - pad));
                };
            }
            else
            {
                item.BadgeColor =
                    registeredEditor ? TEVector4(0.25f, 0.75f, 0.55f, 1.0f) : TEVector4(0.45f, 0.48f, 0.55f, 1.0f);

                item.CustomDrawIcon = [registeredEditor, filePath, assetType = item.Subtitle](
                                          TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
                {
                    if (registeredEditor && registeredEditor->DrawThumbnail(filePath, min, max))
                        return;
                    if (!AssetEditorRegistry::DrawAssetIcon(assetType, min, max))
                    {
                        dl.AddRectFilled(min, max, TIMEGUI_COL32(40, 45, 58, 230), 4.0f);
                        dl.AddRect(min, max, TIMEGUI_COL32(80, 90, 110, 200), 4.0f, 0, 1.0f);
                    }
                };
            }

            tileItems.push_back(item);
        }
    }

        if (m_TileView)
            m_TileView->SetItems(tileItems);
    }

    if (m_TileView)
    {
        m_TileView->OnItemClicked = [this](const UITileItem &item)
        {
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
        m_TileView->OnItemDoubleClicked = [this, editor](const UITileItem &item)
        {
            TEString fullPath = ResolveItemPath(item.ID);
            if (TEFileSystem::IsDirectory(fullPath))
            {
                NavigateTo(fullPath, true);
            }
            else if (AssetRegistry::MatchesAssetType(fullPath, "Scene"))
            {
                auto loadSceneAction = [editor, fullPath]()
                {
                    auto newScene = CreateRef<Scene>();
                    SceneSerializer serializer(newScene);
                    if (serializer.Deserialize(fullPath))
                    {
                        newScene->SetName(fullPath.GetStem());
                        newScene->SetAssetPath(fullPath);
                        editor->SetActiveScene(newScene);
                        EditorSaveManager::RegisterSavable(newScene);
                    }
                };

                auto activeScene = editor->GetActiveScene();
                if (activeScene && activeScene->IsDirty())
                {
                    EditorSaveManager::RequestSavePromptWithAction(loadSceneAction);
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
                DragDropManager::BeginSourcePathArray(m_SelectedPaths);
            }
            else
            {
                DragDropManager::BeginSourceString(TE_DND_ASSET_PATH, fullPath, "Drag " + item.Title);
            }
        };
        m_TileView->OnItemDropTarget = [this, editor](const UITileItem &item)
        {
            if (item.Subtitle == "Folder")
            {
                TEString folderPath = ResolveItemPath(item.ID);
                DragDropManager::ExecuteTarget(DragDropTargetContext::ContentBrowserFolder, &folderPath, editor);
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
        m_TileView->Draw();
    }

    // Left Click in empty space clears selection
    if (TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_RootAndChildWindows) && TimeGUI::IsMouseClicked(0) &&
        !TimeGUI::IsAnyItemHovered())
    {
        if (m_TileView)
            m_TileView->ClearSelection();
        m_SelectedPath = "";
        m_SelectedPaths.Clear();
    }

    // Right Click in empty space opens context menu
    if (!m_OpenContextMenu && TimeGUI::IsWindowHovered(TimeGUIHoveredFlags_RootAndChildWindows) &&
        TimeGUI::IsMouseClicked(1) && !TimeGUI::IsAnyItemHovered())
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
                            EditorSaveManager::RegisterSavable(newScene);
                        }
                    };

                    auto activeScene = editor->GetActiveScene();
                    if (activeScene && activeScene->IsDirty())
                    {
                        EditorSaveManager::RequestSavePromptWithAction(loadSceneAction);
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
                m_OpenRenamePopup = true;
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
                            EditorSaveManager::UnregisterSavable(src);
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
                                dest = parentDir /
                                       (stem + " - Copy" + (counter > 1 ? (" " + TEString::FromInt(counter)) : "") +
                                        ext);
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
                            EditorSaveManager::UnregisterSavable(target);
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
                auto editorForAsset = AssetEditorRegistry::GetEditorForPath(m_SelectedPath);
                if (editorForAsset)
                {
                    if (editorForAsset->SupportsReimport())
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

                    // Let the owning AssetEditor (engine or plugin) append its own context actions
                    editorForAsset->OnContentBrowserContextMenu(m_SelectedPath);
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
                TEFileSystem::WriteAllText(newMatPath, "Material: " + newMatPath.GetStem() + "\nAlbedo: 1.0 1.0 1.0 1.0\n");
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

    // Rename Modal Popup
    if (m_OpenRenamePopup)
    {
        TimeGUI::OpenPopup("Rename Asset");
        m_OpenRenamePopup = false;
    }

    if (TimeGUI::BeginPopupModal("Rename Asset", nullptr, TimeGUIWindowFlags_AlwaysAutoResize))
    {
        TimeGUI::Text("Enter new name:");
        TimeGUI::InputText("##RenameInput", m_RenameBuffer);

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
                    EditorSaveManager::UnregisterSavable(m_RenamingPath);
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
            TimeGUI::CloseCurrentPopup();
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("Cancel"))
        {
            m_RenamingPath = "";
            TimeGUI::CloseCurrentPopup();
        }
        TimeGUI::EndPopup();
    }

    TimeGUI::End();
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
                    EditorSaveManager::UnregisterSavable(srcPath);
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
                EditorSaveManager::UnregisterSavable(targetPath);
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

TE_REGISTER_EDITOR_PANEL(ContentBrowserPanel);
