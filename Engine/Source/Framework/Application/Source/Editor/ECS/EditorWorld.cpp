#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "AssetManager.hpp"
#include "AssetTypeRegistry.hpp"
#include "ComponentRegistry.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "EditorLayoutManager.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Reflection/TEReflection.hpp"
#include "VCSManager.hpp"
#include "LocalHistoryManager.hpp"
#include "MultiplayerPIELauncher.hpp"
#include "TimeGUI.hpp"
#include "EngineTypes/TETime.hpp"

// =============================================================================
// EditorUndoRingBuffer (Zero IEditorCommand Subclasses)
// =============================================================================
static uint64_t GetUndoMonotonicMs()
{
    const int64_t ms = TETimePoint::Now().TicksNanoseconds / 1000000LL;
    return (ms > 0) ? static_cast<uint64_t>(ms) : 1ull;
}

void EditorUndoRingBuffer::PushAndExecute(EditorUndoEntry entry)
{
    if (entry.DoFn)
        entry.DoFn();
    PushExecuted(TEMove(entry));
}

void EditorUndoRingBuffer::PushExecuted(EditorUndoEntry entry)
{
    while (m_Entries.Num() > m_Cursor)
        m_Entries.PopBack();

    if (entry.TimestampMs == 0)
        entry.TimestampMs = GetUndoMonotonicMs();

    bool canMerge = !m_MergeBroken && entry.MergeKey != 0 && !m_Entries.IsEmpty() &&
                    m_Entries.Back().MergeKey == entry.MergeKey;
    if (canMerge && m_MergeWindowMs > 0 && m_Entries.Back().TimestampMs != 0 &&
        entry.TimestampMs >= m_Entries.Back().TimestampMs)
    {
        if ((entry.TimestampMs - m_Entries.Back().TimestampMs) > m_MergeWindowMs)
            canMerge = false;
    }

    m_MergeBroken = false;

    if (canMerge)
    {
        m_Entries.Back().DoFn = TEMove(entry.DoFn);
        m_Entries.Back().Label = TEMove(entry.Label);
        m_Entries.Back().Payload = TEMove(entry.Payload);
        m_Entries.Back().TimestampMs = entry.TimestampMs;
        if (m_OnChanged)
            m_OnChanged();
        return;
    }

    while (m_Entries.Num() >= m_MaxEntries)
    {
        m_Entries.RemoveAt(0);
        if (m_Cursor > 0)
            --m_Cursor;
    }

    m_Entries.Add(TEMove(entry));
    m_Cursor = m_Entries.Num();
    if (m_OnChanged)
        m_OnChanged();
}

TEString EditorUndoRingBuffer::GetNextUndoLabel() const
{
    if (m_Cursor == 0 || m_Cursor > m_Entries.Num())
        return "";
    return m_Entries[m_Cursor - 1].Label;
}

TEString EditorUndoRingBuffer::GetNextRedoLabel() const
{
    if (m_Cursor >= m_Entries.Num())
        return "";
    return m_Entries[m_Cursor].Label;
}

bool EditorUndoRingBuffer::Undo()
{
    if (m_Cursor == 0)
        return false;
    m_MergeBroken = true;
    --m_Cursor;
    if (m_Entries[m_Cursor].UndoFn)
        m_Entries[m_Cursor].UndoFn();
    if (m_OnChanged)
        m_OnChanged();
    return true;
}

bool EditorUndoRingBuffer::Redo()
{
    if (m_Cursor >= m_Entries.Num())
        return false;
    m_MergeBroken = true;
    if (m_Entries[m_Cursor].DoFn)
        m_Entries[m_Cursor].DoFn();
    ++m_Cursor;
    if (m_OnChanged)
        m_OnChanged();
    return true;
}

void EditorUndoRingBuffer::JumpToIndex(size_t targetIndex)
{
    if (targetIndex > m_Entries.Num())
        targetIndex = m_Entries.Num();
    if (targetIndex == m_Cursor)
        return;

    m_MergeBroken = true;
    while (m_Cursor > targetIndex)
    {
        --m_Cursor;
        if (m_Entries[m_Cursor].UndoFn)
            m_Entries[m_Cursor].UndoFn();
    }
    while (m_Cursor < targetIndex)
    {
        if (m_Entries[m_Cursor].DoFn)
            m_Entries[m_Cursor].DoFn();
        ++m_Cursor;
    }
    if (m_OnChanged)
        m_OnChanged();
}

void EditorUndoRingBuffer::SetMaxEntries(size_t maxEntries)
{
    m_MaxEntries = (maxEntries > 0) ? maxEntries : 1u;
    bool trimmed = false;
    while (m_Entries.Num() > m_MaxEntries)
    {
        m_Entries.RemoveAt(0);
        if (m_Cursor > 0)
            --m_Cursor;
        trimmed = true;
    }
    if (trimmed && m_OnChanged)
        m_OnChanged();
}

void EditorUndoRingBuffer::Clear()
{
    m_Entries.Clear();
    m_Cursor = 0;
    m_MergeBroken = true;
    if (m_OnChanged)
        m_OnChanged();
}

// =============================================================================
// EditorWorld Storage & Registration
// =============================================================================
EditorWorld::EditorWorld() = default;

EditorWorld::~EditorWorld()
{
    if (m_ResourcesBound)
    {
        MultiplayerPIELauncher::SetActiveInstance(nullptr);
        LocalHistoryManager::SetActiveInstance(nullptr);
        VCSManager::SetActiveInstance(nullptr);
        UIIconAtlas::SetActiveInstance(nullptr);
        EditorLayoutManager::SetActiveInstance(nullptr);
        m_ResourcesBound = false;
    }
}

EditorWorld &EditorWorld::Get()
{
    static EditorWorld s_Instance;
    return s_Instance;
}

void EditorWorld::BindActiveResources()
{
    auto &w = Get();
    if (!w.m_LayoutManager)
        w.m_LayoutManager = CreateScope<EditorLayoutManager>();
    if (!w.m_IconAtlas)
        w.m_IconAtlas = CreateScope<UIIconAtlas>();
    if (!w.m_LocalHistory)
        w.m_LocalHistory = CreateScope<LocalHistoryManager>();
    if (!w.m_VCSManager)
        w.m_VCSManager = CreateScope<VCSManager>();
    if (!w.m_PIELauncher)
        w.m_PIELauncher = CreateScope<MultiplayerPIELauncher>();

    EditorLayoutManager::SetActiveInstance(w.m_LayoutManager.get());
    UIIconAtlas::SetActiveInstance(w.m_IconAtlas.get());
    LocalHistoryManager::SetActiveInstance(w.m_LocalHistory.get());
    VCSManager::SetActiveInstance(w.m_VCSManager.get());
    MultiplayerPIELauncher::SetActiveInstance(w.m_PIELauncher.get());
    w.m_ResourcesBound = true;
}

void EditorWorld::ShutdownResources()
{
    auto &w = Get();
    if (w.m_PIELauncher)
        w.m_PIELauncher->StopSession();
    if (w.m_VCSManager)
        w.m_VCSManager->Shutdown();
    if (w.m_LocalHistory)
        w.m_LocalHistory->Shutdown();
    if (w.m_IconAtlas)
        w.m_IconAtlas->Shutdown();

    if (w.m_ResourcesBound)
    {
        MultiplayerPIELauncher::SetActiveInstance(nullptr);
        LocalHistoryManager::SetActiveInstance(nullptr);
        VCSManager::SetActiveInstance(nullptr);
        UIIconAtlas::SetActiveInstance(nullptr);
        EditorLayoutManager::SetActiveInstance(nullptr);
        w.m_ResourcesBound = false;
    }

    w.m_PIELauncher.reset();
    w.m_VCSManager.reset();
    w.m_LocalHistory.reset();
    w.m_IconAtlas.reset();
    w.m_LayoutManager.reset();
}

EditorLayoutManager &EditorWorld::GetLayout()
{
    auto &w = Get();
    if (!w.m_LayoutManager)
        w.m_LayoutManager = CreateScope<EditorLayoutManager>();
    return *w.m_LayoutManager;
}

UIIconAtlas &EditorWorld::GetIconAtlas()
{
    auto &w = Get();
    if (!w.m_IconAtlas)
        w.m_IconAtlas = CreateScope<UIIconAtlas>();
    return *w.m_IconAtlas;
}

VCSManager &EditorWorld::GetVCS()
{
    auto &w = Get();
    if (!w.m_VCSManager)
        w.m_VCSManager = CreateScope<VCSManager>();
    return *w.m_VCSManager;
}

LocalHistoryManager &EditorWorld::GetLocalHistory()
{
    auto &w = Get();
    if (!w.m_LocalHistory)
        w.m_LocalHistory = CreateScope<LocalHistoryManager>();
    return *w.m_LocalHistory;
}

MultiplayerPIELauncher &EditorWorld::GetPIELauncher()
{
    auto &w = Get();
    if (!w.m_PIELauncher)
        w.m_PIELauncher = CreateScope<MultiplayerPIELauncher>();
    return *w.m_PIELauncher;
}

void EditorWorld::RegisterCommand(const EditorCommandComponent &cmd)
{
    if (cmd.ID.IsEmpty())
        return;
    auto &list = Get().m_Commands;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ID == cmd.ID)
        {
            list[i] = cmd;
            return;
        }
    }
    list.Add(cmd);
}

void EditorWorld::UnregisterCommand(const TEString &id)
{
    auto &list = Get().m_Commands;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ID == id)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

EditorCommandComponent *EditorWorld::FindCommand(const TEString &id)
{
    auto &list = Get().m_Commands;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ID == id)
            return &list[i];
    }
    return nullptr;
}

TEArray<EditorCommandComponent> &EditorWorld::GetCommands() { return Get().m_Commands; }

void EditorWorld::RegisterSessionContributor(const EditorSessionContributorDesc &desc)
{
    if (desc.Id.IsEmpty())
        return;
    auto &list = Get().m_SessionContributors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Id == desc.Id)
        {
            list[i] = desc;
            return;
        }
    }
    list.Add(desc);
}

void EditorWorld::UnregisterSessionContributor(const TEString &id)
{
    auto &list = Get().m_SessionContributors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Id == id)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

void EditorWorld::PopulateSessionContributors(TERef<EditorLayer> editor)
{
    auto &list = Get().m_SessionContributors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].OnAttachFn)
            list[i].OnAttachFn(editor);
    }
}

bool EditorWorld::DispatchSessionShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    auto &list = Get().m_SessionContributors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].OnShortcutFn && list[i].OnShortcutFn(shortcutId, editor))
            return true;
    }
    return false;
}

TEArray<EditorSessionContributorDesc> &EditorWorld::GetSessionContributors() { return Get().m_SessionContributors; }

static void SyncWindowMenuCommandForPanel(const EditorPanelComponent &panel)
{
    if (!panel.MenuExposed || panel.PanelId.IsEmpty())
        return;

    TEArray<TEString> categories = panel.MenuCategories;
    if (categories.IsEmpty())
        categories.Add("Window");

    const TEString panelId = panel.PanelId;
    for (size_t i = 0; i < categories.Num(); ++i)
    {
        const TEString &cat = categories[i];
        if (cat.IsEmpty())
            continue;
        EditorCommandComponent cmd;
        cmd.ID = cat + "." + panelId;
        cmd.Category = cat;
        cmd.Label = panel.Title.IsEmpty() ? panelId : panel.Title;
        cmd.IsVisibleFn = [panelId]() -> bool
        {
            EditorModeComponent *mode = EditorWorld::GetActiveMode();
            return !mode || mode->IsPanelAllowed(panelId);
        };
        cmd.IsActiveFn = [panelId]() -> bool { return EditorWorld::IsPanelOpen(panelId); };
        cmd.ExecuteFn = [panelId]() { EditorWorld::TogglePanelOpen(panelId); };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::Menubar;
        place.Priority = (cat == "Edit") ? (40 + panel.DefaultDockPriority) : (100 + panel.DefaultDockPriority);
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    }
}

void EditorWorld::RegisterPanel(const EditorPanelComponent &panel)
{
    if (panel.PanelId.IsEmpty())
        return;
    auto &list = Get().m_Panels;
    bool updated = false;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].PanelId == panel.PanelId)
        {
            list[i] = panel;
            updated = true;
            break;
        }
    }
    if (!updated)
        list.Add(panel);
    SyncWindowMenuCommandForPanel(panel);
}

void EditorWorld::UnregisterPanel(const TEString &panelId)
{
    TEArray<TEString> categories;
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].PanelId == panelId)
        {
            categories = list[i].MenuCategories;
            list.RemoveAt(i);
            break;
        }
    }
    if (categories.IsEmpty())
        categories.Add("Window");
    for (size_t i = 0; i < categories.Num(); ++i)
        UnregisterCommand(categories[i] + "." + panelId);
}

EditorPanelComponent *EditorWorld::FindPanel(const TEString &panelId)
{
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].PanelId == panelId)
            return &list[i];
    }
    return nullptr;
}

bool EditorWorld::IsPanelOpen(const TEString &panelId)
{
    EditorPanelComponent *panel = FindPanel(panelId);
    if (!panel)
        return false;
    return panel->IsOpenFn ? panel->IsOpenFn() : panel->Open;
}

void EditorWorld::SetPanelOpen(const TEString &panelId, bool open)
{
    EditorPanelComponent *panel = FindPanel(panelId);
    if (!panel)
        return;
    panel->Open = open;
    if (panel->SetOpenFn)
        panel->SetOpenFn(open);

    const TEString &title = panel->Title.IsEmpty() ? panel->PanelId : panel->Title;
    const EditorDockStateComponent &dockState = GetDockState();
    if (!open)
    {
        if (TimeGUI::GetWindowDockNode(title) != 0u)
        {
            TimeGUI::UndockWindow(title);
            if (dockState.RootDockSpaceId != 0u)
                TimeGUI::CollapseEmptyDockNodes(dockState.RootDockSpaceId);
        }
    }
    else if (panel->DefaultDockSlot != EEditorDockSlot::None && TimeGUI::GetWindowDockNode(title) == 0u)
    {
        const size_t slotIdx = static_cast<size_t>(panel->DefaultDockSlot);
        const uint32_t slotNode = (slotIdx < 6u) ? dockState.SlotNodeIds[slotIdx] : 0u;
        if (slotNode != 0u)
        {
            const UIRect nodeRect = TimeGUI::GetDockNodeRect(slotNode);
            if (nodeRect.W > 40.0f && nodeRect.H > 40.0f)
                TimeGUI::DockBuilderDockWindow(title, slotNode);
        }
    }
}

void EditorWorld::TogglePanelOpen(const TEString &panelId)
{
    SetPanelOpen(panelId, !IsPanelOpen(panelId));
}

void EditorWorld::AttachPanels()
{
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        list[i].Attached = true;
        if (list[i].OnAttachFn)
            list[i].OnAttachFn();
        SyncWindowMenuCommandForPanel(list[i]);
    }
}

bool EditorWorld::DispatchPanelShortcut(const TEString &shortcutId, TERef<EditorLayer> editor)
{
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (!IsPanelOpen(list[i].PanelId))
            continue;
        if (list[i].OnShortcutFn && list[i].OnShortcutFn(shortcutId, editor))
            return true;
    }
    return false;
}

bool EditorWorld::CanRevealAssetInPanel()
{
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Attached && list[i].RevealAssetFn)
            return true;
    }
    return false;
}

bool EditorWorld::RevealAssetInPanel(const TEString &assetPath)
{
    if (assetPath.IsEmpty())
        return false;
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Attached && list[i].RevealAssetFn && list[i].RevealAssetFn(assetPath))
            return true;
    }
    return false;
}

void EditorWorld::ResetPanelsToDefault()
{
    auto &list = Get().m_Panels;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        list[i].Open = list[i].DefaultOpen;
        if (list[i].SetOpenFn)
            list[i].SetOpenFn(list[i].DefaultOpen);
    }
}

TEArray<EditorPanelComponent> &EditorWorld::GetPanels() { return Get().m_Panels; }

void EditorWorld::RegisterMode(const EditorModeComponent &mode)
{
    if (mode.ModeId.IsEmpty())
        return;
    auto &list = Get().m_Modes;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ModeId == mode.ModeId)
        {
            list[i] = mode;
            return;
        }
    }
    list.Add(mode);
}

EditorModeComponent *EditorWorld::FindMode(const TEString &modeId)
{
    auto &list = Get().m_Modes;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ModeId == modeId || list[i].Name == modeId)
            return &list[i];
    }
    return nullptr;
}

TEArray<EditorModeComponent> &EditorWorld::GetModes() { return Get().m_Modes; }

void EditorWorld::SetActiveMode(const TEString &modeId)
{
    auto &w = Get();
    if (modeId.IsEmpty())
    {
        if (!w.m_ActiveModeId.IsEmpty())
        {
            if (auto *prev = FindMode(w.m_ActiveModeId); prev && prev->OnExitFn)
                prev->OnExitFn();
            w.m_ActiveModeId.Clear();
        }
        return;
    }
    EditorModeComponent *next = FindMode(modeId);
    if (!next)
        return;
    if (w.m_ActiveModeId == next->ModeId)
        return;
    if (auto *prev = FindMode(w.m_ActiveModeId); prev && prev->OnExitFn)
        prev->OnExitFn();
    w.m_ActiveModeId = next->ModeId;
    if (next->WantsFullscreen && !next->WorkspaceWindowName.IsEmpty())
        TimeGUI::DockBuilderDockWindow(next->WorkspaceWindowName,
                                       static_cast<uint32_t>(TimeGUI::GetID("MyDockSpace") & 0xFFFFFFFFu));
    if (next->OnEnterFn)
        next->OnEnterFn();
}

void EditorWorld::UnregisterMode(const TEString &modeId)
{
    auto &w = Get();
    auto &list = w.m_Modes;
    for (size_t i = 0; i < list.Num();)
    {
        if (list[i].ModeId == modeId || list[i].Name == modeId)
        {
            if (w.m_ActiveModeId == list[i].ModeId)
            {
                if (list[i].OnExitFn)
                    list[i].OnExitFn();
                w.m_ActiveModeId.Clear();
            }
            list.RemoveAt(i);
        }
        else
        {
            ++i;
        }
    }
}

EditorModeComponent *EditorWorld::GetActiveMode() { return FindMode(Get().m_ActiveModeId); }

const TEString &EditorWorld::GetActiveModeId() { return Get().m_ActiveModeId; }

void EditorWorld::RegisterAssetEditor(const AssetEditorDescriptorComponent &desc)
{
    if (desc.AssetType.IsEmpty())
        return;
    auto &list = Get().m_AssetEditors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].AssetType == desc.AssetType)
        {
            list[i] = desc;
            return;
        }
    }
    list.Add(desc);
}

void EditorWorld::UnregisterAssetEditor(const TEString &assetType)
{
    auto &list = Get().m_AssetEditors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].AssetType == assetType)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

void EditorWorld::EnsureTier0AssetEditors()
{
    auto &w = Get();
    const auto &allTypes = AssetTypeRegistry::Get().GetAllTypes();
    for (const auto &pair : allTypes)
    {
        const AssetTypeDescriptor &typeDesc = pair.second;
        if (typeDesc.TypeName.IsEmpty())
            continue;

        bool alreadyRegistered = false;
        for (size_t i = 0; i < w.m_AssetEditors.Num(); ++i)
        {
            if (w.m_AssetEditors[i].AssetType == typeDesc.TypeName)
            {
                alreadyRegistered = true;
                break;
            }
        }
        if (alreadyRegistered)
            continue;

        TEString matchedReflName;
        if (TEReflectionRegistry::Get().FindClass(typeDesc.TypeName) ||
            TEReflectionRegistry::Get().FindStruct(typeDesc.TypeName))
        {
            matchedReflName = typeDesc.TypeName;
        }
        else if (typeDesc.DataComponentID != NullComponentID)
        {
            const TEString compName = ComponentTypeRegistry::Get().GetName(typeDesc.DataComponentID);
            if (!compName.IsEmpty() && (TEReflectionRegistry::Get().FindClass(compName) ||
                                        TEReflectionRegistry::Get().FindStruct(compName)))
            {
                matchedReflName = compName;
            }
        }

        if (matchedReflName.IsEmpty())
            continue;

        TEString descText;
        TEString iconKey;
#if !defined(TE_DIST)
        descText = typeDesc.DefaultHoverDescription;
        if (!typeDesc.DefaultIconPath.IsEmpty() && !typeDesc.DefaultIconPath.EndsWith("FileIcon.png"))
            iconKey = typeDesc.DefaultIconPath;
#endif
        if (descText.IsEmpty())
            descText = "Reflected " + typeDesc.TypeName + " asset";

        AssetEditorDescriptorComponent autoDesc =
            ReflectedAssetTrait::BuildDescriptor(typeDesc.TypeName, matchedReflName, "General", descText, iconKey);
        autoDesc.AutoSynthesized = true;
        w.m_AssetEditors.Add(autoDesc);
    }
}

AssetEditorDescriptorComponent *EditorWorld::FindAssetEditor(const TEString &assetType)
{
    if (assetType.IsEmpty())
        return nullptr;
    auto &list = Get().m_AssetEditors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].AssetType == assetType)
            return &list[i];
    }
    EnsureTier0AssetEditors();
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].AssetType == assetType)
            return &list[i];
    }
    return nullptr;
}

AssetEditorDescriptorComponent *EditorWorld::FindAssetEditorForPath(const TEString &path)
{
    if (path.IsEmpty())
        return nullptr;
    const TEString ext = path.GetExtension();
    if (ext.Equals(".teasset", ESearchCase::IgnoreCase))
    {
        const TEString assetType = AssetManager::ParseTeAssetLine1Type(path);
        return assetType.IsEmpty() ? nullptr : FindAssetEditor(assetType);
    }

    auto &list = Get().m_AssetEditors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Extension.Equals(ext, ESearchCase::IgnoreCase))
            return &list[i];
    }
    EnsureTier0AssetEditors();
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Extension.Equals(ext, ESearchCase::IgnoreCase))
            return &list[i];
    }
    return nullptr;
}

AssetEditorDescriptorComponent *EditorWorld::FindAssetEditorByImportExt(const TEString &ext)
{
    auto &list = Get().m_AssetEditors;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].SupportsImportExtension(ext))
            return &list[i];
    }
    return nullptr;
}

TEArray<AssetEditorDescriptorComponent> &EditorWorld::GetAssetEditors() { return Get().m_AssetEditors; }
TEArray<AssetEditorTabComponent> &EditorWorld::GetOpenAssetTabs() { return Get().m_OpenTabs; }

void EditorWorld::RegisterSettingsPage(const SettingsPageComponent &page)
{
    if (page.PageId.IsEmpty())
        return;
    auto &list = Get().m_SettingsPages;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].PageId == page.PageId)
        {
            list[i] = page;
            return;
        }
    }
    list.Add(page);
    list.StableSortBy([](const SettingsPageComponent &a, const SettingsPageComponent &b)
                      { return a.Order < b.Order; });
}

void EditorWorld::UnregisterSettingsPage(const TEString &pageId)
{
    auto &list = Get().m_SettingsPages;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].PageId == pageId)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

SettingsPageComponent *EditorWorld::FindSettingsPage(const TEString &pageId)
{
    auto &list = Get().m_SettingsPages;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].PageId == pageId)
            return &list[i];
    }
    return nullptr;
}

TEArray<SettingsPageComponent> &EditorWorld::GetSettingsPages() { return Get().m_SettingsPages; }

EditorDockStateComponent &EditorWorld::GetDockState() { return Get().m_DockState; }
TEArray<EditorWindowRectComponent> &EditorWorld::GetWindowRects() { return Get().m_WindowRects; }

void EditorWorld::RegisterOverlay(const EditorOverlayComponent &overlay)
{
    if (overlay.OverlayId.IsEmpty())
        return;
    auto &list = Get().m_Overlays;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].OverlayId == overlay.OverlayId)
        {
            list[i] = overlay;
            return;
        }
    }
    list.Add(overlay);
    list.StableSortBy([](const EditorOverlayComponent &a, const EditorOverlayComponent &b)
                      { return a.Priority < b.Priority; });
}

void EditorWorld::UnregisterOverlay(const TEString &overlayId)
{
    auto &list = Get().m_Overlays;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].OverlayId == overlayId)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

TEArray<EditorOverlayComponent> &EditorWorld::GetOverlays() { return Get().m_Overlays; }

void EditorWorld::RegisterModal(const EditorModalComponent &modal)
{
    if (modal.ModalId.IsEmpty())
        return;
    auto &list = Get().m_Modals;
    bool updated = false;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ModalId == modal.ModalId)
        {
            list[i] = modal;
            updated = true;
            break;
        }
    }
    if (!updated)
        list.Add(modal);
    list.StableSortBy([](const EditorModalComponent &a, const EditorModalComponent &b)
                      { return a.Priority < b.Priority; });
}

void EditorWorld::UnregisterModal(const TEString &modalId)
{
    auto &list = Get().m_Modals;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ModalId == modalId)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

EditorModalComponent *EditorWorld::FindModal(const TEString &modalId)
{
    auto &list = Get().m_Modals;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].ModalId == modalId)
            return &list[i];
    }
    return nullptr;
}

TEArray<EditorModalComponent> &EditorWorld::GetModals() { return Get().m_Modals; }

bool EditorWorld::IsAnyModalOpen()
{
    const auto &list = Get().m_Modals;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].IsOpenFn && list[i].IsOpenFn())
            return true;
    }
    return false;
}

void EditorWorld::RegisterCaptureTarget(const UICaptureTargetDesc &target)
{
    if (target.TargetId.IsEmpty())
        return;
    auto &list = Get().m_CaptureTargets;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].TargetId.Equals(target.TargetId, ESearchCase::IgnoreCase))
        {
            list[i] = target;
            return;
        }
    }
    list.Add(target);
}

void EditorWorld::UnregisterCaptureTarget(const TEString &targetId)
{
    auto &list = Get().m_CaptureTargets;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].TargetId.Equals(targetId, ESearchCase::IgnoreCase))
        {
            list.RemoveAt(i);
            return;
        }
    }
}

UICaptureTargetDesc *EditorWorld::FindCaptureTarget(const TEString &targetId)
{
    auto &list = Get().m_CaptureTargets;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].TargetId.Equals(targetId, ESearchCase::IgnoreCase))
            return &list[i];
    }
    return nullptr;
}

TEArray<UICaptureTargetDesc> &EditorWorld::GetCaptureTargets() { return Get().m_CaptureTargets; }

void EditorWorld::RegisterDragDropRule(const DragDropRule &rule)
{
    if (rule.RuleId.IsEmpty())
        return;
    auto &list = Get().m_DragDropRules;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].RuleId == rule.RuleId)
        {
            list[i] = rule;
            list.StableSortBy([](const DragDropRule &a, const DragDropRule &b) { return a.Priority > b.Priority; });
            return;
        }
    }
    list.Add(rule);
    list.StableSortBy([](const DragDropRule &a, const DragDropRule &b) { return a.Priority > b.Priority; });
}

void EditorWorld::UnregisterDragDropRule(const TEString &ruleId)
{
    auto &list = Get().m_DragDropRules;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].RuleId == ruleId)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

void EditorWorld::ClearDragDropRules() { Get().m_DragDropRules.Clear(); }

const DragDropRule *EditorWorld::FindDragDropRule(const TEString &payloadType, const TEString &targetContext,
                                                  const void *contextPtr, const void *payloadPtr, const void *rawData,
                                                  size_t rawSize)
{
    const auto &list = Get().m_DragDropRules;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        const auto &rule = list[i];
        if (!rule.PayloadType.IsEmpty() && rule.PayloadType != "*" && rule.PayloadType != payloadType)
            continue;
        if (!rule.TargetContext.IsEmpty() && rule.TargetContext != "*" && rule.TargetContext != targetContext)
            continue;
        if (rule.CanDropCtxFn)
        {
            if (!rule.CanDropCtxFn(contextPtr, payloadPtr))
                continue;
        }
        else if (rule.CanDropFn)
        {
            if (!rule.CanDropFn(rawData, rawSize))
                continue;
        }
        return &rule;
    }
    return nullptr;
}

bool EditorWorld::DispatchDragDrop(const TEString &payloadType, const TEString &targetContext, const void *data,
                                   size_t size, bool executeDrop)
{
    const DragDropRule *rule = FindDragDropRule(payloadType, targetContext, nullptr, nullptr, data, size);
    if (!rule)
        return false;
    if (executeDrop && rule->OnDropFn)
        rule->OnDropFn(data, size);
    return true;
}

bool EditorWorld::DispatchDragDropWithContext(const TEString &payloadType, const TEString &targetContext,
                                              const void *contextPtr, const void *payloadPtr, bool executeDrop)
{
    const DragDropRule *rule = FindDragDropRule(payloadType, targetContext, contextPtr, payloadPtr);
    if (!rule)
        return false;
    if (executeDrop && rule->OnDropCtxFn)
        return rule->OnDropCtxFn(contextPtr, payloadPtr);
    return true;
}

TEArray<DragDropRule> &EditorWorld::GetDragDropRules() { return Get().m_DragDropRules; }

EditorUndoRingBuffer &EditorWorld::GetUndoHistory() { return Get().m_UndoHistory; }

void EditorWorld::RegisterSavable(const EditorSavableComponent &savable)
{
    if (savable.Id.IsEmpty())
        return;
    auto &list = Get().m_Savables;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Id == savable.Id)
        {
            list[i] = savable;
            return;
        }
    }
    list.Add(savable);
}

void EditorWorld::UnregisterSavable(const TEString &id)
{
    auto &w = Get();
    for (size_t i = 0; i < w.m_Savables.Num(); ++i)
    {
        if (w.m_Savables[i].Id == id)
        {
            w.m_Savables.RemoveAt(i);
            break;
        }
    }
    if (w.m_ActiveSavableId == id)
        w.m_ActiveSavableId.Clear();
}

EditorSavableComponent *EditorWorld::FindSavable(const TEString &id)
{
    if (id.IsEmpty())
        return nullptr;
    auto &list = Get().m_Savables;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Id == id)
            return &list[i];
    }
    return nullptr;
}

TEArray<EditorSavableComponent> EditorWorld::GetDirtySavables()
{
    TEArray<EditorSavableComponent> dirty;
    const auto &list = Get().m_Savables;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].IsDirty())
            dirty.Add(list[i]);
    }
    return dirty;
}

bool EditorWorld::HasUnsavedChanges()
{
    const auto &list = Get().m_Savables;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].IsDirty())
            return true;
    }
    return false;
}

size_t EditorWorld::GetDirtyCount()
{
    size_t count = 0;
    const auto &list = Get().m_Savables;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].IsDirty())
            ++count;
    }
    return count;
}

void EditorWorld::SetActiveSavableId(const TEString &id) { Get().m_ActiveSavableId = id; }

const TEString &EditorWorld::GetActiveSavableId() { return Get().m_ActiveSavableId; }

bool EditorWorld::SaveActive()
{
    const TEString activeId = Get().m_ActiveSavableId;
    return !activeId.IsEmpty() && SaveById(activeId);
}

bool EditorWorld::SaveById(const TEString &id)
{
    EditorSavableComponent *sav = FindSavable(id);
    if (!sav)
        return false;
    EditorSavableComponent copy = *sav;
    const bool ok = copy.Save();
    if (ok)
    {
        if (EditorSavableComponent *after = FindSavable(id))
            after->SetDirty(false);
        if (!copy.Path.IsEmpty())
            GetLocalHistory().CreateSnapshot(copy.Path, ESnapshotTrigger::ManualSave,
                                             "Saved " + (copy.DisplayName.IsEmpty() ? copy.Path : copy.DisplayName));
    }
    return ok;
}

bool EditorWorld::SaveAllDirty()
{
    bool allOk = true;
    TEArray<EditorSavableComponent> dirty = GetDirtySavables();
    for (size_t i = 0; i < dirty.Num(); ++i)
    {
        const TEString id = dirty[i].Id;
        if (dirty[i].Save())
        {
            if (EditorSavableComponent *after = FindSavable(id))
                after->SetDirty(false);
            if (!dirty[i].Path.IsEmpty())
                GetLocalHistory().CreateSnapshot(
                    dirty[i].Path, ESnapshotTrigger::ManualSave,
                    "Saved " + (dirty[i].DisplayName.IsEmpty() ? dirty[i].Path : dirty[i].DisplayName));
        }
        else
        {
            allOk = false;
        }
    }
    return allOk;
}

void EditorWorld::ClearSavables()
{
    auto &w = Get();
    w.m_Savables.Clear();
    w.m_ActiveSavableId.Clear();
}

void EditorWorld::UpdateAutoSave(float dt)
{
    auto &w = Get();
    if (!w.m_AutoSaveEnabled)
        return;
    w.m_AutoSaveTimer += dt;
    if (w.m_AutoSaveTimer >= w.m_AutoSaveInterval)
    {
        w.m_AutoSaveTimer = 0.0f;
        if (HasUnsavedChanges())
            SaveAllDirty();
    }
}

void EditorWorld::SetAutoSaveEnabled(bool enabled) { Get().m_AutoSaveEnabled = enabled; }
void EditorWorld::SetAutoSaveInterval(float seconds) { Get().m_AutoSaveInterval = seconds; }
bool EditorWorld::IsAutoSaveEnabled() { return Get().m_AutoSaveEnabled; }

void EditorWorld::SetSavePromptCallback(TEFunction<void(bool)> onRequest) { Get().m_SavePromptCallback = onRequest; }

void EditorWorld::SetSavePromptWithActionCallback(TEFunction<void(TEFunction<void()>)> onRequest)
{
    Get().m_SavePromptWithActionCallback = onRequest;
}

void EditorWorld::RequestSavePrompt(bool isAppExit)
{
    auto &w = Get();
    if (w.m_SavePromptCallback)
        w.m_SavePromptCallback(isAppExit);
}

void EditorWorld::RequestSavePromptWithAction(TEFunction<void()> onProceed)
{
    auto &w = Get();
    if (w.m_SavePromptWithActionCallback)
        w.m_SavePromptWithActionCallback(onProceed);
    else if (onProceed)
        onProceed();
}

TEArray<EditorSavableComponent> &EditorWorld::GetSavables() { return Get().m_Savables; }

void EditorWorld::RegisterViewportClient(const ViewportClientDesc &desc)
{
    if (desc.Id.IsEmpty())
        return;
    auto &list = Get().m_ViewportClients;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Id == desc.Id)
        {
            list[i] = desc;
            return;
        }
    }
    list.Add(desc);
}

void EditorWorld::SetActiveViewportClient(const TEString &id)
{
    auto &w = Get();
    if (w.m_ActiveViewportClientId == id)
        return;
    if (auto *prev = GetActiveViewportClient(); prev && prev->OnDeactivateFn)
        prev->OnDeactivateFn();
    w.m_ActiveViewportClientId = id;
    if (auto *next = GetActiveViewportClient(); next && next->OnActivateFn)
        next->OnActivateFn();
}

ViewportClientDesc *EditorWorld::GetActiveViewportClient()
{
    auto &w = Get();
    for (size_t i = 0; i < w.m_ViewportClients.Num(); ++i)
    {
        if (w.m_ViewportClients[i].Id == w.m_ActiveViewportClientId)
            return &w.m_ViewportClients[i];
    }
    return nullptr;
}

void EditorWorld::RegisterInputProcessor(const InputProcessorDesc &proc) { InputRouting::RegisterProcessor(proc); }

void EditorWorld::UnregisterInputProcessor(const TEString &name) { InputRouting::UnregisterProcessor(name); }

TEArray<InputProcessorDesc> &EditorWorld::GetInputProcessors() { return InputRouting::GetState().Processors; }

void EditorWorld::RegisterCLICommand(const CLICommandDesc &cmd)
{
    if (cmd.Name.IsEmpty())
        return;
    auto &list = Get().m_CLICommands;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Name == cmd.Name)
        {
            list[i] = cmd;
            return;
        }
    }
    list.Add(cmd);
}

void EditorWorld::UnregisterCLICommand(const TEString &name)
{
    auto &list = Get().m_CLICommands;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Name == name)
        {
            list.RemoveAt(i);
            return;
        }
    }
}

CLICommandDesc *EditorWorld::FindCLICommand(const TEString &name)
{
    auto &list = Get().m_CLICommands;
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Name == name)
            return &list[i];
    }
    return nullptr;
}

TEArray<CLICommandDesc> &EditorWorld::GetCLICommands() { return Get().m_CLICommands; }

void EditorWorld::ExtendAssetParamTypes(const TEString &assetType, const TEString &typeName)
{
    if (assetType.IsEmpty() || typeName.IsEmpty())
        return;
    TEArray<TEString> &list = Get().m_AssetParamTypeExtensions[assetType];
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Equals(typeName, ESearchCase::IgnoreCase))
            return;
    }
    list.Add(typeName);
}

TEArray<TEString> EditorWorld::GetExtendedAssetParamTypes(const TEString &assetType)
{
    if (const TEArray<TEString> *found = Get().m_AssetParamTypeExtensions.Find(assetType))
        return *found;
    return {};
}

void EditorWorld::ClearAssetParamTypeExtensions() { Get().m_AssetParamTypeExtensions.Clear(); }

void EditorWorld::ClearAll()
{
    auto &w = Get();
    w.m_Commands.Clear();
    w.m_SessionContributors.Clear();
    w.m_Panels.Clear();
    w.m_Modes.Clear();
    w.m_ActiveModeId.Clear();
    w.m_AssetEditors.Clear();
    w.m_OpenTabs.Clear();
    w.m_AssetParamTypeExtensions.Clear();
    w.m_SettingsPages.Clear();
    w.m_WindowRects.Clear();
    w.m_Overlays.Clear();
    w.m_Modals.Clear();
    w.m_CaptureTargets.Clear();
    w.m_DragDropRules.Clear();
    w.m_UndoHistory.Clear();
    w.m_Savables.Clear();
    w.m_ActiveSavableId.Clear();
    w.m_ViewportClients.Clear();
    w.m_ActiveViewportClientId.Clear();
    w.m_CLICommands.Clear();
}
