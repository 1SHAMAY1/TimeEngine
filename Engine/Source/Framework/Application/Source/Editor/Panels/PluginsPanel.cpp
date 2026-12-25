#include "PreRequisites.h"
#include "Editor/Panels/PluginsPanel.hpp"
#include "Plugin/PluginManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "Editor/Panels/IEditorPanel.hpp"
#include "EditorUtils.hpp"
#include "Layers/EditorLayer.hpp"
#include "Widgets/UISearchBar.hpp"
#include "Widgets/UIToggleSwitch.hpp"
#include "Editor/ToolbarOverlays/RestartEditorToolbarOverlay.hpp"

static bool s_PluginRestartRequired = false;

PluginsPanel::PluginsPanel() : IEditorPanel("Plugins")
{
    m_Visible = false;
    m_SearchBar = CreateRef<UISearchBar>("Search installed plugins...", "##PluginsSearchBar");
}

void PluginsPanel::OnTimeGUIRender(TERef<EditorLayer> editor)
{
    if (!editor || !m_Visible)
        return;

    TimeGUI::SetNextWindowSize(TEVector2(720.0f, 520.0f), TimeGUICond_FirstUseEver);
    TimeGUI::Begin(GetTitle().c_str(), &m_Visible);

    // ── 1. Top Action Bar: Search Bar, + Create Plugin & Refresh Button ───────
    float availWidth = TimeGUI::GetContentRegionAvail().x;
    float createBtnWidth = 140.0f;
    float refreshBtnWidth = 135.0f;
    float searchWidth = availWidth - createBtnWidth - refreshBtnWidth - 24.0f;

    if (m_SearchBar)
    {
        m_SearchBar->SetSize(TEVector2(searchWidth > 160.0f ? searchWidth : 160.0f, 0.0f));
        m_SearchBar->Draw();
    }

    TimeGUI::SameLine(0, 10.0f);
    if (EditorUtils::SuccessIconButton("Create Plugin", "UI/AddIcon", TEVector2(createBtnWidth, 30.0f)))
    {
        m_ShowCreateWizard = !m_ShowCreateWizard;
        m_WizardStatusMsg = "";
    }

    TimeGUI::SameLine(0, 10.0f);
    if (EditorUtils::PrimaryIconButton("Refresh Plugins", "Playback/RestartIcon", TEVector2(refreshBtnWidth, 30.0f)))
    {
        PluginManager::DiscoverPlugins();
        UIIconAtlas::Get().MountLoadedPlugins();
        UIIconAtlas::Get().RebuildAtlas();
    }

    if (m_ShowCreateWizard)
    {
        TimeGUI::Spacing();
        TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.11f, 0.15f, 0.20f, 0.98f));
        TimeGUI::BeginChild("##CreatePluginWizard", TEVector2(0.0f, 205.0f), true);
        TimeGUI::TextColored(TEVector4(0.45f, 0.92f, 0.70f, 1.0f),
                             "New Designer Plugin Wizard (Zero Engine C++ Required)");
        TimeGUI::Separator();

        TimeGUI::InputText("Plugin Name", m_NewPluginName);
        TimeGUI::InputText("Author", m_NewPluginAuthor);
        TimeGUI::InputText("Description", m_NewPluginDesc);

        static const char *s_TypeLabels[] = {"Designer Plugin (Zero-C++ TScript + ComponentSchema .teasset)",
                                             "Content Pack (ComponentSchema + Assets .teasset Only)",
                                             "C++ Native Plugin Skeleton (.dll / .so)"};
        if (TimeGUI::BeginCombo("Plugin Template", s_TypeLabels[m_NewPluginTypeIdx]))
        {
            for (int t = 0; t < 3; ++t)
            {
                bool sel = (m_NewPluginTypeIdx == t);
                if (TimeGUI::Selectable(s_TypeLabels[t], sel))
                    m_NewPluginTypeIdx = t;
            }
            TimeGUI::EndCombo();
        }

        TimeGUI::Checkbox("Generate starter ComponentSchema (.teasset, auto-Inspector & .tescene ready)",
                          &m_IncludeStarterComp);

        if (EditorUtils::SuccessIconButton("Create & Enable Plugin", "UI/AddIcon", TEVector2(190.0f, 28.0f)))
        {
            TEString rootDir = Project::GetActive() ? (Project::GetProjectDirectory() / "Plugins")
                                                    : (TEFileSystem::GetCurrentWorkingDirectory() / "Plugins/User");
            TEString typeCode =
                (m_NewPluginTypeIdx == 0) ? "Script" : ((m_NewPluginTypeIdx == 1) ? "Content" : "Native");
            TEString descPath;
            if (PluginManager::CreateUserPlugin(rootDir, m_NewPluginName, m_NewPluginAuthor, m_NewPluginDesc, typeCode,
                                                m_IncludeStarterComp, descPath))
            {
                PluginManager::DiscoverPlugins();
                UIIconAtlas::Get().MountLoadedPlugins();
                UIIconAtlas::Get().RebuildAtlas();
                if (m_NewPluginTypeIdx != 2)
                {
                    PluginManager::LoadPlugin(descPath);
                }
                m_WizardStatusMsg = "Created & loaded: " + descPath;
                m_ShowCreateWizard = false;
            }
            else
            {
                m_WizardStatusMsg = "Failed to create plugin. Check plugin name.";
            }
        }
        TimeGUI::SameLine();
        if (EditorUtils::ButtonWithIcon("Cancel", "UI/DeleteIcon", TEVector4(0.18f, 0.20f, 0.25f, 0.90f),
                                        TEVector2(95.0f, 28.0f)))
        {
            m_ShowCreateWizard = false;
        }
        if (!m_WizardStatusMsg.IsEmpty())
        {
            TimeGUI::SameLine();
            TimeGUI::TextDisabled(m_WizardStatusMsg.c_str());
        }
        TimeGUI::EndChild();
        TimeGUI::PopStyleColor();
    }

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Spacing();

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

    // ── 2b. Top Warning Prompt Banners (PanelFrame 9-slice + Resource Icons) ──
    if (s_PluginRestartRequired || PluginManager::HasPendingRestart())
    {
        TEVector2 bMin = TimeGUI::GetCursorScreenPos();
        float bW = TimeGUI::GetContentRegionAvail().x;
        UIIconAtlas::Get().DrawNineSlice("PanelFrame", bMin, TEVector2(bW, 42.0f),
                                         TEVector4(10.0f, 10.0f, 10.0f, 10.0f),
                                         TEVector4(1.0f, 0.68f, 0.22f, 0.45f));
        TimeGUI::BeginChild("##PluginRestartBanner", TEVector2(0.0f, 42.0f), false);
        TimeGUIDrawList bdl = TimeGUI::GetWindowDrawList();
        TEVector2 iconPos = TimeGUI::GetCursorScreenPos();
        UIIconAtlas::Get().DrawIcon(bdl, "Playback/RestartIcon", TEVector2(iconPos.x + 8.0f, iconPos.y + 5.0f),
                                    TEVector2(iconPos.x + 26.0f, iconPos.y + 23.0f), TIMEGUI_COL32(255, 204, 76, 255));
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + 34.0f);
        TimeGUI::AlignTextToFramePadding();
        TimeGUI::TextColored(TEColor(1.0f, 0.80f, 0.32f, 1.0f),
                             "Restart Required: Plugin changes will take effect after restarting TimeEditor.");
        TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 152.0f);
        if (EditorUtils::WarningIconButton("Restart Editor", "Playback/RestartIcon", TEVector2(140.0f, 26.0f)))
        {
            RestartEditorToolbarOverlay::RequestRestart();
        }
        TimeGUI::EndChild();
        TimeGUI::Spacing();
    }

    if (!missingDepWarnings.IsEmpty())
    {
        TEVector2 bMin = TimeGUI::GetCursorScreenPos();
        float bW = TimeGUI::GetContentRegionAvail().x;
        UIIconAtlas::Get().DrawNineSlice("PanelFrame", bMin, TEVector2(bW, 38.0f),
                                         TEVector4(10.0f, 10.0f, 10.0f, 10.0f),
                                         TEVector4(1.0f, 0.28f, 0.28f, 0.45f));
        TimeGUI::BeginChild("##PluginMissingDepBanner", TEVector2(0.0f, 38.0f), false);
        TimeGUIDrawList bdl = TimeGUI::GetWindowDrawList();
        TEVector2 iconPos = TimeGUI::GetCursorScreenPos();
        UIIconAtlas::Get().DrawIcon(bdl, "Playback/StopIcon", TEVector2(iconPos.x + 8.0f, iconPos.y + 4.0f),
                                    TEVector2(iconPos.x + 24.0f, iconPos.y + 20.0f), TIMEGUI_COL32(255, 115, 115, 255));
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + 32.0f);
        TimeGUI::AlignTextToFramePadding();
        TEString depMsg = "Missing Dependencies: " + missingDepWarnings[0];
        if (missingDepWarnings.size() > 1)
            depMsg += " (+" + TEString::FromInt(TECast<int>(missingDepWarnings.size() - 1)) + " more)";
        TimeGUI::TextColored(TEColor(1.0f, 0.48f, 0.48f, 1.0f), depMsg.c_str());
        TimeGUI::EndChild();
        TimeGUI::Spacing();
    }

    if (experimentalEnabledCount > 0 && !m_DismissedExperimentalWarning)
    {
        TEVector2 bMin = TimeGUI::GetCursorScreenPos();
        float bW = TimeGUI::GetContentRegionAvail().x;
        UIIconAtlas::Get().DrawNineSlice("PanelFrame", bMin, TEVector2(bW, 38.0f),
                                         TEVector4(10.0f, 10.0f, 10.0f, 10.0f),
                                         TEVector4(1.0f, 0.80f, 0.24f, 0.35f));
        TimeGUI::BeginChild("##PluginExperimentalBanner", TEVector2(0.0f, 38.0f), false);
        TimeGUIDrawList bdl = TimeGUI::GetWindowDrawList();
        TEVector2 iconPos = TimeGUI::GetCursorScreenPos();
        UIIconAtlas::Get().DrawIcon(bdl, "UI/PackageIcon", TEVector2(iconPos.x + 8.0f, iconPos.y + 4.0f),
                                    TEVector2(iconPos.x + 24.0f, iconPos.y + 20.0f), TIMEGUI_COL32(255, 219, 97, 255));
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + 32.0f);
        TimeGUI::AlignTextToFramePadding();
        TEString expMsg = TEString::FromInt(TECast<int>(experimentalEnabledCount)) +
                          " experimental plugin(s) enabled. APIs and behavior may change.";
        TimeGUI::TextColored(TEColor(1.0f, 0.86f, 0.38f, 1.0f), expMsg.c_str());
        TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 102.0f);
        if (EditorUtils::ButtonWithIcon("Dismiss", "UI/DeleteIcon", TEVector4(0.18f, 0.20f, 0.25f, 0.90f),
                                        TEVector2(90.0f, 24.0f)))
        {
            m_DismissedExperimentalWarning = true;
        }
        TimeGUI::EndChild();
        TimeGUI::Spacing();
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
        TimeGUI::Spacing();
        TimeGUI::TextColored(TEVector4(0.6f, 0.65f, 0.75f, 1.0f),
                             "No plugins discovered in engine or project directories.");
        TimeGUI::Spacing();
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

        // ── Column 1 (Compact): Primary Buckets ──────────────────────────────
        TEVector2 col1Min = TimeGUI::GetCursorScreenPos();
        float colH = TimeGUI::GetContentRegionAvail().y;
        UIIconAtlas::Get().DrawNineSlice("PanelFrame", col1Min, TEVector2(kLeftColWidth, colH),
                                         TEVector4(10.0f, 10.0f, 10.0f, 10.0f),
                                         TEVector4(0.85f, 0.88f, 0.94f, 0.85f));
        TimeGUI::BeginChild("##PluginsPrimaryFilter", TEVector2(kLeftColWidth, 0.0f), false);
        static const char *kFilterLabels[] = {"All", "Shipping", "Experimental", "Engine", "Project", "Enabled", "Disabled"};
        for (int f = 0; f < 7; ++f)
        {
            bool isActive = (m_ActiveFilterIdx == f);
            if (TimeGUI::Selectable(kFilterLabels[f], isActive))
            {
                m_ActiveFilterIdx = f;
            }
        }
        TimeGUI::Spacing();
        TimeGUI::Separator();
        TimeGUI::Spacing();
        TEString summaryText = TEString::FromInt(TECast<int>(enabledCount)) + "/" +
                               TEString::FromInt(TECast<int>(plugins.size())) + " on";
        TimeGUI::TextDisabled(summaryText.c_str());
        TimeGUI::EndChild();

        TimeGUI::SameLine(0.0f, 6.0f);

        // ── Column 2 (Compact): Auto-Filled SubCategories ────────────────────
        TEVector2 col2Min = TimeGUI::GetCursorScreenPos();
        UIIconAtlas::Get().DrawNineSlice("PanelFrame", col2Min, TEVector2(kMidColWidth, colH),
                                         TEVector4(10.0f, 10.0f, 10.0f, 10.0f),
                                         TEVector4(0.85f, 0.88f, 0.94f, 0.80f));
        TimeGUI::BeginChild("##PluginsSubCategoryFilter", TEVector2(kMidColWidth, 0.0f), false);
        TEString allSubLabel = "All (" + TEString::FromInt(primaryTotalCount) + ")";
        if (TimeGUI::Selectable(allSubLabel.c_str(), m_ActiveSubCategory.IsEmpty()))
        {
            m_ActiveSubCategory = "";
        }
        TimeGUI::Separator();
        for (size_t s = 0; s < subCategories.size(); ++s)
        {
            const auto &entry = subCategories[s];
            TEString label = entry.Key + " (" + TEString::FromInt(entry.Value) + ")";
            bool isActive = m_ActiveSubCategory.Equals(entry.Key, ESearchCase::IgnoreCase);
            if (TimeGUI::Selectable(label.c_str(), isActive))
            {
                m_ActiveSubCategory = entry.Key;
            }
        }
        TimeGUI::EndChild();

        TimeGUI::SameLine(0.0f, 8.0f);

        // ── Column 3 (Main): Scrollable List of Plugin Cards ─────────────────
        TimeGUI::BeginChild("##PluginsListRegion", TEVector2(0, 0), false, TimeGUIWindowFlags_AlwaysVerticalScrollbar);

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

            // Card Container Layout Allocation with generous dimensions
            float cardWidth = TimeGUI::GetContentRegionAvail().x;
            float cardHeight = plugin.Dependencies.IsEmpty() ? 100.0f : 114.0f;
            TimeGUI::Dummy(TEVector2(cardWidth, cardHeight));

            TEVector2 cardMin = TimeGUI::GetItemRectMin();
            TEVector2 cardMax = TimeGUI::GetItemRectMax();
            bool isHovered = TimeGUI::IsItemHovered();
            TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

            // Background & Border with 9-slice PanelFrame
            bool isEnabled = plugin.Enabled;
            TEVector4 cardTint =
                isHovered ? (isEnabled ? TEVector4(1.0f, 1.0f, 1.0f, 1.0f) : TEVector4(0.8f, 0.8f, 0.8f, 0.85f))
                          : (isEnabled ? TEVector4(0.9f, 0.9f, 0.95f, 0.95f) : TEVector4(0.7f, 0.7f, 0.75f, 0.75f));
            if (!UIIconAtlas::Get().DrawNineSlice("PanelFrame", cardMin,
                                                  TEVector2(cardMax.x - cardMin.x, cardMax.y - cardMin.y),
                                                  TEVector4(10.0f, 10.0f, 10.0f, 10.0f), cardTint))
            {
                unsigned int bgCol =
                    isHovered ? (isEnabled ? 0xDD1B2433 : 0xBB161A22) : (isEnabled ? 0xBB141B26 : 0x8811151D);
                unsigned int borderCol =
                    isHovered ? (isEnabled ? 0xFF4A88E8 : 0x88405068) : (isEnabled ? 0x66334D6E : 0x44242C38);
                dl.AddRectFilled(cardMin, cardMax, bgCol, 8.0f);
                dl.AddRect(cardMin, cardMax, borderCol, 8.0f, 0, 1.2f);
            }

            // Left Thumbnail / Icon Box (64x64, vertically centered with 16px padding)
            float thumbSize = 64.0f;
            float thumbPad = (cardHeight - thumbSize) * 0.5f;
            TEVector2 thumbMin = TEVector2(cardMin.x + 16.0f, cardMin.y + thumbPad);
            TEVector2 thumbMax = TEVector2(thumbMin.x + thumbSize, thumbMin.y + thumbSize);

            if (!UIIconAtlas::Get().DrawIcon(dl, plugin.Name + "/PluginIcon", thumbMin, thumbMax))
            {
                auto instance = PluginManager::GetPluginInstance(plugin.Name);
                if (instance)
                {
                    instance->DrawThumbnail(dl, thumbMin, thumbMax);
                }
                else
                {
                    UIIconAtlas::Get().DrawNineSlice("PanelFrame", thumbMin, TEVector2(thumbSize, thumbSize),
                                                     TEVector4(8.0f, 8.0f, 8.0f, 8.0f),
                                                     TEVector4(0.85f, 0.90f, 1.0f, 0.85f));
                    UIIconAtlas::Get().DrawIcon(dl, "UI/PackageIcon",
                                                TEVector2(thumbMin.x + 12.0f, thumbMin.y + 12.0f),
                                                TEVector2(thumbMax.x - 12.0f, thumbMax.y - 12.0f),
                                                TIMEGUI_COL32(153, 199, 250, 230));
                }
            }

            // Right Metadata Column (starts with comfortable 20px gap from thumbnail)
            float textStartX = thumbMax.x + 18.0f;

            // Row 1: Plugin Title, Version, State & Optional Metadata Badges
            TEString titleText = plugin.DisplayName.IsEmpty() ? plugin.Name : plugin.DisplayName;
            TEVector2 titlePos = TEVector2(textStartX, cardMin.y + 13.0f);
            dl.AddText(titlePos, 0xFFFFFFFF, titleText.c_str());

            float badgeX = textStartX + TimeGUI::CalcTextSize(titleText).x + 12.0f;
            float badgeY = cardMin.y + 14.0f;

            TEString verText = "v" + (plugin.Version.empty() ? TEString("1.0.0") : plugin.Version);
            TEVector2 verSize = TimeGUI::CalcTextSize(verText);
            dl.AddRectFilled(TEVector2(badgeX - 4.0f, badgeY - 1.0f),
                             TEVector2(badgeX + verSize.x + 4.0f, badgeY + verSize.y + 1.0f), 0x334477AA, 4.0f);
            dl.AddText(TEVector2(badgeX, badgeY), 0xFF9FC4E8, verText.c_str());
            badgeX += verSize.x + 12.0f;

            bool isShipping = (plugin.State == EPluginState::Shipping);
            TEString stateText = isShipping ? "SHIPPING" : "EXPERIMENTAL";
            TEVector2 stateSize = TimeGUI::CalcTextSize(stateText);
            dl.AddRectFilled(TEVector2(badgeX - 4.0f, badgeY - 1.0f),
                             TEVector2(badgeX + stateSize.x + 4.0f, badgeY + stateSize.y + 1.0f),
                             isShipping ? 0x3322AA55 : 0x33CC8822, 4.0f);
            dl.AddText(TEVector2(badgeX, badgeY), isShipping ? 0xFF55DD88 : 0xFFFFB84D, stateText.c_str());
            badgeX += stateSize.x + 12.0f;

            if (plugin.IsBetaVersion)
            {
                TEString betaText = "BETA";
                TEVector2 betaSize = TimeGUI::CalcTextSize(betaText);
                dl.AddRectFilled(TEVector2(badgeX - 4.0f, badgeY - 1.0f),
                                 TEVector2(badgeX + betaSize.x + 4.0f, badgeY + betaSize.y + 1.0f), 0x33AA55CC, 4.0f);
                dl.AddText(TEVector2(badgeX, badgeY), 0xFFD99BFF, betaText.c_str());
                badgeX += betaSize.x + 12.0f;
            }

            if (plugin.CanContainContent)
            {
                TEString contentText = "CONTENT";
                TEVector2 contentSize = TimeGUI::CalcTextSize(contentText);
                dl.AddRectFilled(TEVector2(badgeX - 4.0f, badgeY - 1.0f),
                                 TEVector2(badgeX + contentSize.x + 4.0f, badgeY + contentSize.y + 1.0f), 0x333399BB,
                                 4.0f);
                dl.AddText(TEVector2(badgeX, badgeY), 0xFF7AD8F5, contentText.c_str());
                badgeX += contentSize.x + 12.0f;
            }

            if (!plugin.Type.IsEmpty() && !plugin.Type.Equals("Native", ESearchCase::IgnoreCase))
            {
                TEString typeText = plugin.Type.ToUpper();
                TEVector2 typeSize = TimeGUI::CalcTextSize(typeText);
                dl.AddRectFilled(TEVector2(badgeX - 4.0f, badgeY - 1.0f),
                                 TEVector2(badgeX + typeSize.x + 4.0f, badgeY + typeSize.y + 1.0f), 0x33557799, 4.0f);
                dl.AddText(TEVector2(badgeX, badgeY), 0xFFB0C8E0, typeText.c_str());
            }

            // Row 2: Category / SubCategory, Author & Optional EngineVersion/Docs
            TEString catLabel = (plugin.Category.empty() ? TEString("Engine") : plugin.Category) + " / " +
                                (plugin.SubCategory.empty() ? TEString("General") : plugin.SubCategory);
            TEString authorText =
                catLabel + "  |  Author: " + (plugin.Author.empty() ? TEString("TimeEngine Team") : plugin.Author);
            if (!plugin.EngineVersion.IsEmpty())
                authorText += "  |  Engine: " + plugin.EngineVersion;
            if (!plugin.DocsURL.IsEmpty())
                authorText += "  |  Docs: " + plugin.DocsURL;
            if (!plugin.SupportURL.IsEmpty())
                authorText += "  |  Support: " + plugin.SupportURL;
            TEVector2 authorPos = TEVector2(textStartX, cardMin.y + 38.0f);
            dl.AddText(authorPos, 0xFF6D829A, authorText.c_str());

            // Row 3: Description (clean word-aware truncation if longer than card width)
            TEString descText = plugin.Description.empty() ? "No description provided." : plugin.Description;
            if (descText.length() > 110)
            {
                int cut = descText.Left(107).FindLast(" ");
                if (cut > 40)
                    descText = descText.Left(cut) + "...";
                else
                    descText = descText.substr(0, 107) + "...";
            }
            TEVector2 descPos = TEVector2(textStartX, cardMin.y + 60.0f);
            dl.AddText(descPos, 0xFFA0AFBE, descText.c_str());

            // Row 4 (optional): Dependencies
            if (!plugin.Dependencies.IsEmpty())
            {
                TEString depsStr = "Requires: ";
                for (size_t d = 0; d < plugin.Dependencies.size(); ++d)
                {
                    if (d > 0)
                        depsStr += ", ";
                    depsStr += plugin.Dependencies[d];
                }
                dl.AddText(TEVector2(textStartX, cardMin.y + 82.0f), 0xFF8CA4BE, depsStr.c_str());
            }

            // Phone-Style Pill Toggle Switch on Right of Card (vertically centered)
            float switchWidth = 52.0f;
            float switchHeight = 28.0f;
            float switchY = cardMin.y + (cardHeight - switchHeight) * 0.5f;
            TimeGUI::SetCursorScreenPos(TEVector2(cardMax.x - switchWidth - 22.0f, switchY));

            bool switchState = isEnabled;
            if (UIToggleSwitch::DrawToggle("##PluginToggle", switchState, TEVector2(switchWidth, switchHeight)))
            {
                PluginManager::SetPluginEnabled(plugin.Name, switchState);
                const bool isHot = plugin.Type.Equals("Script", ESearchCase::IgnoreCase) ||
                                   plugin.Type.Equals("Content", ESearchCase::IgnoreCase);
                if (!isHot)
                    s_PluginRestartRequired = true;
            }

            // Generous vertical spacing between cards (12px)
            TimeGUI::Dummy(TEVector2(0.0f, 12.0f));
            TimeGUI::PopID();
        }

        if (visibleCount == 0 && !plugins.empty())
        {
            TimeGUI::Spacing();
            TimeGUI::TextDisabled("  No plugins matched the search filter.");
        }

        TimeGUI::EndChild();
    }

    TimeGUI::End();
}

TE_REGISTER_EDITOR_PANEL(PluginsPanel);
