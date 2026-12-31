#pragma once
#include "Editor/ECS/EditorWorld.hpp"

class TE_API ContentBrowserPanel
{
public:
    enum class ContentRoot
    {
        Assets,
        Resources,
        Plugins
    };

    ContentBrowserPanel();
    TEString GetID() const { return "ContentBrowser"; }
    TEString GetTitle() const { return "Content Browser"; }
    bool IsVisible() const { return m_Visible; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsDefaultOpen() const { return true; }
    EEditorDockSlot GetDefaultDockLocation() const { return EEditorDockSlot::Bottom; }
    int GetDefaultDockPriority() const { return 10; }
    void OnAttach();
    void OnTimeGUIRender(TERef<EditorLayer> editor);
    void DrawRenameModal();
    bool IsRenameModalOpen() const { return m_ShowRenameModal; }
    void OpenRenameModalForCapture(const TEString &sampleName = "SampleAsset")
    {
        m_RenameBuffer = sampleName;
        m_ShowRenameModal = true;
    }
    void CloseRenameModal()
    {
        m_ShowRenameModal = false;
        m_RenamingPath.Clear();
    }
    void RequestOpenContextMenuForCapture() { m_OpenContextMenu = true; }
    void ClearContextMenuCapture() { m_OpenContextMenu = false; }
    bool OnShortcut(const TEString &shortcutId, TERef<EditorLayer> editor);

    ContentRoot GetActiveRoot() const { return m_ActiveRoot; }
    void SetActiveRoot(ContentRoot root);
    TEString GetEngineResourcesDirectory() const;
    TEString GetProjectAssetsDirectory() const;
    const TEString &GetCurrentDirectory() const { return m_CurrentDirectory; }
    static TEString GetActiveContentBrowserDirectory();
    static bool AutoImportDirectory(const TEString &directory, bool recursive = true);

    void NavigateTo(const TEString &newDir, bool recordHistory = true);
    bool RevealAsset(const TEString &assetPath);
    bool CanNavigateBack() const { return m_HistoryIndex > 0; }
    bool CanNavigateForward() const { return m_HistoryIndex >= 0 && m_HistoryIndex + 1 < (int)m_History.Num(); }
    void NavigateBack();
    void NavigateForward();

private:
    void PasteClipboard(const TEString &targetFolder);
    TEString ResolveItemPath(const TEString &itemId) const;
    TEArray<TEPair<TEString, TEString>> GetEnabledPluginResourceRoots() const;
    bool HasEnabledPluginResources() const;

    TERef<class UISearchBar> m_SearchBar;
    TERef<class UITileView> m_TileView;

    ContentRoot m_ActiveRoot = ContentRoot::Assets;
    TEString m_CurrentDirectory;
    TEString m_PathInputBuffer;
    bool m_IsEditingPath = false;
    bool m_FocusPathInputNextFrame = false;
    bool m_PathEditWasActive = false;
    TEArray<TEString> m_History;
    int m_HistoryIndex = -1;
    TEString m_SelectedPath;
    TEArray<TEString> m_SelectedPaths;
    TEString m_PendingRevealItemPath;
    TEString m_RenamingPath;
    TEString m_RenameBuffer;
    bool m_ShowRenameModal = false;
    bool m_OpenContextMenu = false;
    TEString m_ClipboardPath;
    TEArray<TEString> m_ClipboardPaths;
    bool m_ClipboardIsCut = false;
    TEString m_ActiveCategoryFilter = "All";

    int m_ActiveTabRequest = -1;
    TERef<class Asset> m_SelectedBrowserAsset;

    bool m_Visible = true;
    bool m_Focused = false;
    bool m_Hovered = false;

    TERef<class Texture> m_FileIcon;
    TERef<class Texture> m_FolderIcon;
    TERef<class Texture> m_LeftArrowIcon;

    struct BreadcrumbSegment
    {
        TEString Label;
        TEString FullPath;
        TEString ButtonId;
    };

    // Cached directory scan, breadcrumbs & plugin root check (avoids per-frame filesystem + string churn)
    TEString m_CachedDir;
    TEString m_CachedCategoryFilter;
    TEString m_CachedSearchQuery;
    TEString m_CachedBreadcrumbRoot;
    TEString m_CachedBreadcrumbDir;
    TEArray<BreadcrumbSegment> m_CachedBreadcrumbs;
    double m_LastTileRefreshTime = -10.0;
    bool m_CachedHasPluginResources = false;
    double m_LastPluginCheckTime = -10.0;
    TEArray<TEString> m_CachedCategories;
    size_t m_CachedEditorCount = 0;
    bool m_TileCacheDirty = true;
    bool m_TileViewCallbacksBound = false;
    TEWeakRef<EditorLayer> m_LastEditor;
    mutable TEString m_CachedEngineResourcesDir;
};
