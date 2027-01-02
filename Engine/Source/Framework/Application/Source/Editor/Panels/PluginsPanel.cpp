#include "PreRequisites.h"
#include "Editor/Panels/PluginsPanel.hpp"
#include "Plugin/PluginManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Editor/ToolbarOverlays/RestartEditorToolbarOverlay.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"

static bool s_PluginRestartRequired = false;

PluginsPanel::PluginsPanel()
{
    m_Visible = false;
    m_SearchBar = CreateRef<UISearchBar>("Search installed plugins...", "##PluginsSearchBar");
}

void PluginsPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    WindowConfig wcfg;
    wcfg.Open = &m_Visible;
    wcfg.Pos = TEVector2(0.0f, 0.0f);
    wcfg.Size = TEVector2(720.0f, 520.0f);
    ScopedWindow win{GetTitle(), wcfg};
    if (!win)
        return;

    const UITheme theme = TimeGUI::GetTheme();

    // ── 1. Top Action Bar: Search Bar, + Create Plugin & Refresh Button ───────
    const float availWidth = TimeGUI::GetAvailableRegion().x;
    const float createBtnWidth = 140.0f;
    const float refreshBtnWidth = 135.0f;
    const float searchWidth = availWidth - createBtnWidth - refreshBtnWidth - 24.0f;

    TimeGUI::BeginRow(10.0f);
    if (EditorUtils::SuccessIconButton("Create Plugin", "UI/AddIcon", TEVector2(createBtnWidth, 30.0f)))
    {
        m_ShowCreateWizard = !m_ShowCreateWizard;
        m_WizardStatusMsg = "";
    }

    if (EditorUtils::PrimaryIconButton("Refresh Plugins", "Playback/RestartIcon", TEVector2(refreshBtnWidth, 30.0f)))
    {
        PluginManager::DiscoverPlugins();
        UIIconAtlas::Get().MountLoadedPlugins();
        UIIconAtlas::Get().RebuildAtlas();
    }

    if (m_SearchBar)
    {
        m_SearchBar->SetSize(TEVector2(searchWidth > 160.0f ? searchWidth : 160.0f, 0.0f));
        m_SearchBar->Draw();
    }
    TimeGUI::EndRow();

    if (m_ShowCreateWizard)
    {
        TimeGUI::Spacing(4.0f);
        if (ScopedPanel wiz{"##CreatePluginWizard", TEVector2(0.0f, 205.0f), true})
        {
            TimeGUI::TextColored(theme.Success, "New Designer Plugin Wizard (Zero Engine C++ Required)");
            TimeGUI::Separator();

            TimeGUI::InputText("Plugin Name", m_NewPluginName);
            TimeGUI::InputText("Author", m_NewPluginAuthor);
            TimeGUI::InputText("Description", m_NewPluginDesc);

            static const char *s_TypeLabels[] = {"Designer Plugin (Zero-C++ TScript + ComponentSchema .teasset)",
                                                 "Content Pack (ComponentSchema + Assets .teasset Only)",
                                                 "C++ Native Plugin Skeleton (.dll / .so)"};
            if (ScopedCombo combo{"Plugin Template", s_TypeLabels[m_NewPluginTypeIdx]})
            {
                for (int t = 0; t < 3; ++t)
                {
                    if (TimeGUI::Selectable(s_TypeLabels[t], m_NewPluginTypeIdx == t))
                        m_NewPluginTypeIdx = t;
                }
            }

            TimeGUI::Checkbox("Generate starter ComponentSchema (.teasset, auto-Inspector & Scene ready)",
                              &m_IncludeStarterComp);

            if (ScopedRow wizBtns{6.0f})
            {
                if (EditorUtils::SuccessIconButton("Create & Enable Plugin", "UI/AddIcon", TEVector2(190.0f, 28.0f)))
                {
                    TEString rootDir = Project::GetActive()
                                           ? (Project::GetProjectDirectory() / "Plugins")
                                           : (TEFileSystem::GetCurrentWorkingDirectory() / "Plugins/User");
                    TEString typeCode =
                        (m_NewPluginTypeIdx == 0) ? "Script" : ((m_NewPluginTypeIdx == 1) ? "Content" : "Native");
                    TEString descPath;
                    if (PluginManager::CreateUserPlugin(rootDir, m_NewPluginName, m_NewPluginAuthor, m_NewPluginDesc,
                                                        typeCode, m_IncludeStarterComp, descPath))
                    {
                        PluginManager::DiscoverPlugins();
                        UIIconAtlas::Get().MountLoadedPlugins();
                        UIIconAtlas::Get().RebuildAtlas();
                        if (m_NewPluginTypeIdx != 2)
                            PluginManager::LoadPlugin(descPath);
                        m_WizardStatusMsg = "Created & loaded: " + descPath;
                        m_ShowCreateWizard = false;
                    }
                    else
                    {
                        m_WizardStatusMsg = "Failed to create plugin. Check plugin name.";
                    }
                }
                if (EditorUtils::ButtonWithIcon("Cancel", "UI/DeleteIcon", TEVector4(0.18f, 0.20f, 0.25f, 0.90f),
                                                TEVector2(95.0f, 28.0f)))
                {
                    m_ShowCreateWizard = false;
                }
                if (!m_WizardStatusMsg.IsEmpty())
                    TimeGUI::TextMuted(m_WizardStatusMsg);
            }
        }
    }

    TimeGUI::Separator();

    // ── 2. Discover Plugins Check ─────────────────────────────────────────────
    if (!m_HasAttemptedDiscovery && PluginManager::GetDiscoveredPlugins().empty())
    {
        m_HasAttemptedDiscovery = true;
        PluginManager::DiscoverPlugins();
        UIIconAtlas::Get().MountLoadedPlugins();
        UIIconAtlas::Get().RebuildAtlas();
    }

    const auto &plugins = PluginManager::GetDiscoveredPlugins();

    // Compute counts & warning conditions
    size_t enabledCount = 0;
    size_t experimentalEnabledCount = 0;
    TEArray<TEString> missingDepWarnings;

    for (const auto &p : plugins)
    {
        if (!p.Enabled)
            continue;
        enabledCount++;
        if (p.State == EPluginState::Experimental)
            experimentalEnabledCount++;

        for (const auto &dep : p.Dependencies)
        {
            bool depEnabled = false;
            for (const auto &other : plugins)
            {
                if (other.Name == dep && other.Enabled)
                {
                    depEnabled = true;
                    break;
                }
            }
            if (!depEnabled)
            {
                missingDepWarnings.Add(p.Name + " requires " + dep);
            }
        }
    }

    // ── 2b. Top Warning Prompt Banners ───────────────────────────────────────
    if (s_PluginRestartRequired || PluginManager::HasPendingRestart())
    {
        if (ScopedPanel banner{"##PluginRestartBanner", TEVector2(0.0f, 42.0f), true})
        {
            if (ScopedRow row{8.0f})
            {
                TimeGUI::TextColored(theme.Warning,
                                     "Restart Required: Plugin changes will take effect after restarting TimeEditor.");
                if (EditorUtils::WarningIconButton("Restart Editor", "Playback/RestartIcon", TEVector2(140.0f, 26.0f)))
                    RestartEditorToolbarOverlay::RequestRestart();
            }
        }
    }

    if (!missingDepWarnings.IsEmpty())
    {
        if (ScopedPanel banner{"##PluginMissingDepBanner", TEVector2(0.0f, 38.0f), true})
        {
            TEString depMsg = "Missing Dependencies: " + missingDepWarnings[0];
            if (missingDepWarnings.size() > 1)
                depMsg += " (+" + TEString::FromInt(TECast<int>(missingDepWarnings.size() - 1)) + " more)";
            TimeGUI::TextColored(theme.Error, depMsg);
        }
    }

    if (experimentalEnabledCount > 0 && !m_DismissedExperimentalWarning)
    {
        if (ScopedPanel banner{"##PluginExperimentalBanner", TEVector2(0.0f, 38.0f), true})
        {
            if (ScopedRow row{8.0f})
            {
                TEString expMsg = TEString::FromInt(TECast<int>(experimentalEnabledCount)) +
                                  " experimental plugin(s) enabled. APIs and behavior may change.";
                TimeGUI::TextColored(theme.Warning, expMsg);
                if (EditorUtils::ButtonWithIcon("Dismiss", "UI/DeleteIcon", TEVector4(0.18f, 0.20f, 0.25f, 0.90f),
                                                TEVector2(90.0f, 24.0f)))
                {
                    m_DismissedExperimentalWarning = true;
                }
            }
        }
    }

    // ── 2c. Compact 3-Column Body ─────────────────────────────────────────────
    auto matchesPrimaryFilter = [this](const PluginInfo &p) -> bool
    {
        switch (m_ActiveFilterIdx)
        {
        case 1:
            return p.State == EPluginState::Shipping;
        case 2:
            return p.State == EPluginState::Experimental;
        case 3:
            return p.Category.Equals("Engine", ESearchCase::IgnoreCase);
        case 4:
            return p.Category.Equals("Project", ESearchCase::IgnoreCase);
        case 5:
            return p.Enabled;
        case 6:
            return !p.Enabled;
        default:
            return true;
        }
    };

    // Build dynamic SubCategory list from parsed plugins matching the selected left bucket
    TEArray<TEPair<TEString, int>> subCategories;
    int primaryTotalCount = 0;
    for (const auto &p : plugins)
    {
        if (!matchesPrimaryFilter(p))
            continue;
        primaryTotalCount++;
        TEString subCat = p.SubCategory.IsEmpty() ? TEString("General") : p.SubCategory;
        bool found = false;
        for (auto &entry : subCategories)
        {
            if (entry.Key.Equals(subCat, ESearchCase::IgnoreCase))
            {
                entry.Value++;
                found = true;
                break;
            }
        }
        if (!found)
            subCategories.Add({subCat, 1});
    }

    // Reset selected subcategory if it no longer exists in the active left bucket
    if (!m_ActiveSubCategory.IsEmpty())
    {
        bool stillValid = false;
        for (const auto &entry : subCategories)
        {
            if (entry.Key.Equals(m_ActiveSubCategory, ESearchCase::IgnoreCase))
            {
                stillValid = true;
                break;
            }
        }
        if (!stillValid)
            m_ActiveSubCategory = "";
    }

    if (plugins.empty())
    {
        TimeGUI::TextMuted("No plugins discovered in engine or project directories.");
        if (EditorUtils::PrimaryIconButton("Scan Again", "Playback/RestartIcon", TEVector2(128.0f, 28.0f)))
        {
            PluginManager::DiscoverPlugins();
            UIIconAtlas::Get().MountLoadedPlugins();
            UIIconAtlas::Get().RebuildAtlas();
        }
    }
    else
    {
        constexpr float kLeftColWidth = 112.0f;
        constexpr float kMidColWidth = 142.0f;

        TimeGUI::BeginRow(6.0f);
        // ── Column 1 (Compact): Primary Buckets ──────────────────────────────
        if (TimeGUI::BeginPanel("##PluginsPrimaryFilter", TEVector2(kLeftColWidth, 0.0f), true))
        {
            static const char *kFilterLabels[] = {"All",     "Shipping", "Experimental", "Engine",
                                                  "Project", "Enabled",  "Disabled"};
            for (int f = 0; f < 7; ++f)
            {
                if (TimeGUI::Selectable(kFilterLabels[f], m_ActiveFilterIdx == f))
                    m_ActiveFilterIdx = f;
            }
            TimeGUI::Separator();
            TEString summaryText = TEString::FromInt(TECast<int>(enabledCount)) + "/" +
                                   TEString::FromInt(TECast<int>(plugins.size())) + " on";
            TimeGUI::TextMuted(summaryText);
            TimeGUI::EndPanel();
        }

        // ── Column 2 (Compact): Auto-Filled SubCategories ────────────────────
        if (TimeGUI::BeginPanel("##PluginsSubCategoryFilter", TEVector2(kMidColWidth, 0.0f), true))
        {
            TEString allSubLabel = "All (" + TEString::FromInt(primaryTotalCount) + ")";
            if (TimeGUI::Selectable(allSubLabel, m_ActiveSubCategory.IsEmpty()))
                m_ActiveSubCategory = "";
            TimeGUI::Separator();
            for (size_t s = 0; s < subCategories.size(); ++s)
            {
                const auto &entry = subCategories[s];
                TEString label = entry.Key + " (" + TEString::FromInt(entry.Value) + ")";
                bool isActive = m_ActiveSubCategory.Equals(entry.Key, ESearchCase::IgnoreCase);
                if (TimeGUI::Selectable(label, isActive))
                    m_ActiveSubCategory = entry.Key;
            }
            TimeGUI::EndPanel();
        }

        // ── Column 3 (Main): Scrollable List of Plugin Cards ─────────────────
        if (TimeGUI::BeginPanel("##PluginsListRegion", TEVector2(0, 0), false))
        {
            int visibleCount = 0;
            for (size_t i = 0; i < plugins.size(); ++i)
            {
                const auto &plugin = plugins[i];
                if (!matchesPrimaryFilter(plugin))
                    continue;

                TEString subCat = plugin.SubCategory.IsEmpty() ? TEString("General") : plugin.SubCategory;
                if (!m_ActiveSubCategory.IsEmpty() && !subCat.Equals(m_ActiveSubCategory, ESearchCase::IgnoreCase))
                    continue;

                bool matchesSearch = true;
                if (m_SearchBar)
                {
                    matchesSearch = m_SearchBar->Matches(plugin.Name) ||
                                    (!plugin.DisplayName.IsEmpty() && m_SearchBar->Matches(plugin.DisplayName)) ||
                                    m_SearchBar->Matches(plugin.Description) || m_SearchBar->Matches(plugin.Author) ||
                                    m_SearchBar->Matches(plugin.Category) || m_SearchBar->Matches(plugin.SubCategory) ||
                                    m_SearchBar->Matches(plugin.Type);
                    if (!matchesSearch)
                    {
                        for (const auto &tag : plugin.Tags)
                        {
                            if (m_SearchBar->Matches(tag))
                            {
                                matchesSearch = true;
                                break;
                            }
                        }
                    }
                }
                if (!matchesSearch)
                    continue;

                visibleCount++;
                TimeGUI::PushID((int)i);

                const bool isEnabled = plugin.Enabled;
                const TEString titleText = plugin.DisplayName.IsEmpty() ? plugin.Name : plugin.DisplayName;
                const TEString verText = "v" + (plugin.Version.empty() ? TEString("1.0.0") : plugin.Version);
                const bool isShipping = (plugin.State == EPluginState::Shipping);

                if (TimeGUI::BeginPanel("##PluginCard", TEVector2(0.0f, plugin.Dependencies.IsEmpty() ? 92.0f : 108.0f),
                                        true))
                {
                    TimeGUI::BeginRow(8.0f);
                    TimeGUI::Text(titleText);
                    TimeGUI::TextMuted(verText);
                    TimeGUI::TextColored(isShipping ? theme.Success : theme.Warning,
                                         isShipping ? "[SHIPPING]" : "[EXPERIMENTAL]");
                    bool switchState = isEnabled;
                    if (TimeGUI::ToggleSwitch("##PluginToggle", &switchState, TEVector2(52.0f, 24.0f)))
                    {
                        PluginManager::SetPluginEnabled(plugin.Name, switchState);
                        const bool isHot = plugin.Type.Equals("Script", ESearchCase::IgnoreCase) ||
                                           plugin.Type.Equals("Content", ESearchCase::IgnoreCase);
                        if (!isHot)
                            s_PluginRestartRequired = true;
                    }
                    TimeGUI::EndRow();

                    TEString catLabel = (plugin.Category.empty() ? TEString("Engine") : plugin.Category) + " / " +
                                        (plugin.SubCategory.empty() ? TEString("General") : plugin.SubCategory);
                    TEString authorText = catLabel + "  |  Author: " +
                                          (plugin.Author.empty() ? TEString("TimeEngine Team") : plugin.Author);
                    TimeGUI::TextMuted(authorText);

                    TEString descText = plugin.Description.empty() ? "No description provided." : plugin.Description;
                    TimeGUI::TextWrapped(descText, Max(120.0f, TimeGUI::GetAvailableRegion().x - 8.0f));

                    if (!plugin.Dependencies.IsEmpty())
                    {
                        TEString depsStr = "Requires: ";
                        for (size_t d = 0; d < plugin.Dependencies.size(); ++d)
                        {
                            if (d > 0)
                                depsStr += ", ";
                            depsStr += plugin.Dependencies[d];
                        }
                        TimeGUI::TextMuted(depsStr);
                    }
                    TimeGUI::EndPanel();
                }

                TimeGUI::PopID();
            }

            if (visibleCount == 0 && !plugins.empty())
                TimeGUI::TextMuted("  No plugins matched the search filter.");

            TimeGUI::EndPanel();
        }
        TimeGUI::EndRow();
    }
}

static EditorPanelComponent BuildPluginsPanelDesc()
{
    auto panel = CreateRef<PluginsPanel>();
    EditorPanelComponent desc;
    desc.PanelId = panel->GetID();
    desc.Title = panel->GetTitle();
    desc.DefaultDockSlot = panel->GetDefaultDockLocation();
    desc.DefaultDockPriority = 40;
    desc.DefaultOpen = panel->IsDefaultOpen();
    desc.Open = panel->IsVisible();
    desc.MenuExposed = panel->IsWindowMenuExposed();
    desc.MenuCategories = {"Edit", "Window"};
    desc.ManagesOwnWindow = true;
    desc.DrawWithEditorFn = [panel](TERef<EditorLayer> ed) { panel->OnTimeGUIRender(ed); };
    desc.IsOpenFn = [panel]() { return panel->IsVisible(); };
    desc.SetOpenFn = [panel](bool open) { panel->SetVisible(open); };
    return desc;
}

TE_REGISTER_EDITOR_PANEL_DESC(PluginsPanel, BuildPluginsPanelDesc);
