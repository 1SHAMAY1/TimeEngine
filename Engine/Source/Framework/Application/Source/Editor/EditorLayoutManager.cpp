#include "PreRequisites.h"
#include "EditorLayoutManager.hpp"
#include "AssetEditorRegistry.hpp"
#include "Log.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "Layers/EditorLayer.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"
static EditorLayoutManager *s_ActiveLayoutManager = nullptr;

EditorLayoutManager &EditorLayoutManager::Get()
{
    if (s_ActiveLayoutManager)
        return *s_ActiveLayoutManager;
    static EditorLayoutManager s_Instance;
    return s_Instance;
}

void EditorLayoutManager::SetActiveInstance(EditorLayoutManager *instance) { s_ActiveLayoutManager = instance; }

void EditorLayoutManager::Init(const TEString &projectConfigDir)
{
    TEFileSystem::CreateDirectories(projectConfigDir);
    m_LayoutIniPath = projectConfigDir / "Layout.ini";
    m_LayoutIniPath.Replace("\\", "/");

    // Register with pure-ECS EditorWorld savables
    EditorSavableComponent sav;
    sav.Id = "EditorLayoutManager";
    sav.DisplayName = "Workspace Layout";
    sav.Type = "Layout";
    sav.Path = m_LayoutIniPath;
    sav.IsDirtyFn = []() { return EditorLayoutManager::Get().IsDirty(); };
    sav.SetDirtyFn = [](bool d) { EditorLayoutManager::Get().MarkDirty(d); };
    sav.SaveFn = []() { return EditorLayoutManager::Get().Save(); };
    EditorWorld::RegisterSavable(sav);

    if (TEFileSystem::Exists(m_LayoutIniPath))
    {
        if (!Load())
            m_NeedsDefaultRebuild = true;
    }
    else
    {
        m_NeedsDefaultRebuild = true;
    }
}

void EditorLayoutManager::BuildDefaultTopology(unsigned int dockspaceID, bool persist)
{
    m_NeedsDefaultRebuild = false;

    const TEVector2 displaySize = TimeGUI::GetDisplaySize();
    const float topChromeH = 68.0f;
    const TEVector2 dockSize(displaySize.x, Max(64.0f, displaySize.y - topChromeH));
    TimeGUI::DockBuilderRemoveNode(dockspaceID);
    TimeGUI::DockBuilderAddNode(dockspaceID);
    TimeGUI::DockBuilderSetNodeSize(dockspaceID, dockSize);

    unsigned int dock_main_id = dockspaceID;

    // Split Right: 26% width (Scene Hierarchy top, Properties/Settings bottom)
    unsigned int dock_id_right =
        TimeGUI::DockBuilderSplitNode(dock_main_id, TimeGUISplitDir::Right, 0.26f, nullptr, &dock_main_id);

    // Split Bottom: 36% height from central workspace (Content Browser / Console / History)
    unsigned int dock_id_bottom =
        TimeGUI::DockBuilderSplitNode(dock_main_id, TimeGUISplitDir::Down, 0.36f, nullptr, &dock_main_id);

    // Split Right into Top (45%) and Bottom (55%)
    unsigned int dock_id_right_bottom =
        TimeGUI::DockBuilderSplitNode(dock_id_right, TimeGUISplitDir::Down, 0.55f, nullptr, &dock_id_right);

    // Save slot node IDs on EditorDockStateComponent so dynamically opened panels can dock to their preferred slot
    EditorDockStateComponent &dockState = EditorWorld::GetDockState();
    dockState.RootDockSpaceId = dockspaceID;
    dockState.MainDockNodeId = dock_main_id;
    dockState.SlotNodeIds[static_cast<size_t>(EEditorDockSlot::Center)] = dock_main_id;
    dockState.SlotNodeIds[static_cast<size_t>(EEditorDockSlot::RightTop)] = dock_id_right;
    dockState.SlotNodeIds[static_cast<size_t>(EEditorDockSlot::RightBottom)] = dock_id_right_bottom;
    dockState.SlotNodeIds[static_cast<size_t>(EEditorDockSlot::Bottom)] = dock_id_bottom;
    dockState.SlotNodeIds[static_cast<size_t>(EEditorDockSlot::Left)] = dock_main_id;
    dockState.LayoutInitialized = true;

    // Query registered pure-ECS panels and sort them by priority for deterministic tab ordering.
    // Only dock panels that start open (DefaultOpen == true) so closed panels never crowd the tab bar.
    TEArray<EditorPanelComponent> panels = EditorWorld::GetPanels();
    panels.Sort([](const EditorPanelComponent &a, const EditorPanelComponent &b)
                { return a.DefaultDockPriority < b.DefaultDockPriority; });

    for (const auto &panel : panels)
    {
        if (!panel.DefaultOpen)
            continue;

        const TEString &title = panel.Title.IsEmpty() ? panel.PanelId : panel.Title;
        switch (panel.DefaultDockSlot)
        {
        case EEditorDockSlot::Center:
            TimeGUI::DockBuilderDockWindow(title, dock_main_id);
            break;
        case EEditorDockSlot::RightTop:
            TimeGUI::DockBuilderDockWindow(title, dock_id_right);
            break;
        case EEditorDockSlot::RightBottom:
            TimeGUI::DockBuilderDockWindow(title, dock_id_right_bottom);
            break;
        case EEditorDockSlot::Bottom:
            TimeGUI::DockBuilderDockWindow(title, dock_id_bottom);
            break;
        case EEditorDockSlot::Left:
            TimeGUI::DockBuilderDockWindow(title, dock_main_id);
            break;
        case EEditorDockSlot::None:
        default:
            break;
        }
    }

    TimeGUI::DockBuilderFinish(dockspaceID);
    TimeGUI::SetWindowPinnedToMainViewport("Viewport", true);
    TimeGUI::SetDockWindowFlags("Viewport",
                                UIWindowFlags::NoClose | UIWindowFlags::NoCollapse | UIWindowFlags::NoResize);
    AssetEditorRegistry::SetDefaultDockID(dock_main_id);
    if (persist)
        Save();
    TE_CORE_INFO("EditorLayoutManager: Default dock topology created dynamically.");
}

void EditorLayoutManager::ResetToDefaultLayout(TERef<EditorLayer> /*editor*/)
{
    EditorWorld::ResetPanelsToDefault();
    m_NeedsDefaultRebuild = true;
    MarkDirty(true);
}

bool EditorLayoutManager::Save()
{
    if (m_LayoutIniPath.empty())
        return false;

    TimeGUI::SaveIniSettingsToDisk(m_LayoutIniPath);
    const TEString raw = TEFileSystem::ReadAllText(m_LayoutIniPath);
    if (!raw.IsEmpty() && !raw.StartsWith("; TimeEngine.LayoutV5"))
        TEFileSystem::WriteAllText(m_LayoutIniPath, TEString("; TimeEngine.LayoutV5\n") + raw);
    MarkDirty(false);
    TE_CORE_INFO("EditorLayoutManager: Workspace layout saved to {0}.", m_LayoutIniPath);
    return true;
}

void EditorLayoutManager::SyncDockStateFromLoadedLayout()
{
    EditorDockStateComponent &dockState = EditorWorld::GetDockState();
    const TEArray<EditorPanelComponent> &panels = EditorWorld::GetPanels();
    for (size_t i = 0; i < panels.Num(); ++i)
    {
        const EditorPanelComponent &panel = panels[i];
        if (panel.DefaultDockSlot == EEditorDockSlot::None)
            continue;
        const size_t slotIdx = static_cast<size_t>(panel.DefaultDockSlot);
        if (slotIdx >= 6u)
            continue;
        uint32_t node = 0u;
        if (!panel.Title.IsEmpty())
            node = TimeGUI::GetWindowDockNode(panel.Title);
        if (node == 0u && !panel.PanelId.IsEmpty())
            node = TimeGUI::GetWindowDockNode(panel.PanelId);
        if (node != 0u)
        {
            dockState.SlotNodeIds[slotIdx] = node;
            if (panel.DefaultDockSlot == EEditorDockSlot::Center)
                dockState.MainDockNodeId = node;
        }
    }

    if (dockState.MainDockNodeId == 0u)
    {
        const uint32_t vpNode = TimeGUI::GetWindowDockNode("Viewport");
        if (vpNode != 0u)
        {
            dockState.MainDockNodeId = vpNode;
            dockState.SlotNodeIds[static_cast<size_t>(EEditorDockSlot::Center)] = vpNode;
        }
    }

    if (dockState.MainDockNodeId != 0u)
    {
        dockState.LayoutInitialized = true;
        AssetEditorRegistry::SetDefaultDockID(dockState.MainDockNodeId);
    }
}

bool EditorLayoutManager::Load()
{
    if (m_LayoutIniPath.empty() || !TEFileSystem::Exists(m_LayoutIniPath))
        return false;

    const TEString iniContent = TEFileSystem::ReadAllText(m_LayoutIniPath);
    if (!iniContent.StartsWith("; TimeEngine.LayoutV5"))
    {
        TE_CORE_WARN("EditorLayoutManager: Upgrading legacy layout file '{0}' to LayoutV5.", m_LayoutIniPath);
        return false;
    }

    // Self-heal any pre-C1 Layout.ini that saved truncated AssetEditor_ ghost tabs
    if (iniContent.Contains("AssetEditor_"))
    {
        TE_CORE_WARN("EditorLayoutManager: Pruning stale AssetEditor_ ghost tabs from '{0}' via clean rebuild.",
                     m_LayoutIniPath);
        return false;
    }

    if (!TimeGUI::LoadIniSettingsFromDisk(m_LayoutIniPath))
        return false;

    SyncDockStateFromLoadedLayout();
    MarkDirty(false);
    TE_CORE_INFO("EditorLayoutManager: Native ForgeUI layout loaded from: {0}", m_LayoutIniPath);
    return true;
}
