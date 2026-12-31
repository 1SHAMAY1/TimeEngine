#include "PreRequisites.h"
#include "Editor/Panels/SettingsPanels.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Layers/EditorLayer.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"

void EditorSettingsPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    WindowConfig cfg;
    cfg.Open = &m_Visible;
    cfg.Pos = TEVector2(100.0f, 76.0f);
    cfg.Size = TEVector2(820.0f, 580.0f);
    if (ScopedWindow win{GetTitle(), cfg})
    {
        EditorSettingsSystem::RenderSettingsPanel(ESettingsScope::Editor, m_SearchQuery, m_SelectedIdx);
    }
}

void ProjectSettingsPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    WindowConfig cfg;
    cfg.Open = &m_Visible;
    cfg.Pos = TEVector2(120.0f, 74.0f);
    cfg.Size = TEVector2(820.0f, 624.0f);
    if (ScopedWindow win{GetTitle(), cfg})
    {
        EditorSettingsSystem::RenderSettingsPanel(ESettingsScope::Project, m_SearchQuery, m_SelectedIdx);
    }
}

bool EditorSettingsPanel::SelectPage(const TEString &pageIdOrName)
{
    m_SearchQuery.Clear();
    const int32_t idx = EditorSettingsSystem::FindSortedPageIndex(ESettingsScope::Editor, pageIdOrName);
    if (idx < 0)
        return false;
    m_SelectedIdx = idx;
    return true;
}

bool ProjectSettingsPanel::SelectPage(const TEString &pageIdOrName)
{
    m_SearchQuery.Clear();
    const int32_t idx = EditorSettingsSystem::FindSortedPageIndex(ESettingsScope::Project, pageIdOrName);
    if (idx < 0)
        return false;
    m_SelectedIdx = idx;
    return true;
}

static EditorPanelComponent BuildEditorSettingsPanelDesc()
{
    auto panel = CreateRef<EditorSettingsPanel>();
    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = panel->IsWindowMenuExposed();
    desc.MenuCategories = {"Edit", "Window"};
    desc.ManagesOwnWindow = true;
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.EnumerateSubStatesFn = []() { return EditorSettingsSystem::CollectScopePageIds(ESettingsScope::Editor); };
    desc.SetSubStateFn = [panel](const TEString &sub) { return panel->SelectPage(sub); };
    return desc;
}

static EditorPanelComponent BuildProjectSettingsPanelDesc()
{
    auto panel = CreateRef<ProjectSettingsPanel>();
    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = panel->GetDefaultDockPriority();
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = panel->IsWindowMenuExposed();
    desc.MenuCategories = {"Edit", "Window"};
    desc.ManagesOwnWindow = true;
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    desc.EnumerateSubStatesFn = []() { return EditorSettingsSystem::CollectScopePageIds(ESettingsScope::Project); };
    desc.SetSubStateFn = [panel](const TEString &sub) { return panel->SelectPage(sub); };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(EditorSettingsPanel, BuildEditorSettingsPanelDesc);
TE_REGISTER_EDITOR_PANEL_DESC(ProjectSettingsPanel, BuildProjectSettingsPanelDesc);
