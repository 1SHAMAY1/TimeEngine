#include "PreRequisites.h"
#include "Editor/Panels/PluginsPanel.hpp"
#include "Plugin/PluginManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Project/Project.hpp"
#include "Editor/Panels/IEditorPanel.hpp"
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
    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.16f, 0.52f, 0.36f, 0.95f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.20f, 0.65f, 0.45f, 1.0f));
    if (TimeGUI::Button("+ Create Plugin", TEVector2(createBtnWidth, 30.0f)))
    {
        m_ShowCreateWizard = !m_ShowCreateWizard;
        m_WizardStatusMsg = "";
    }
    TimeGUI::PopStyleColor(2);

    TimeGUI::SameLine(0, 10.0f);
    TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.18f, 0.22f, 0.30f, 0.95f));
    TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.24f, 0.32f, 0.44f, 1.0f));
    if (TimeGUI::Button("Refresh Plugins", TEVector2(refreshBtnWidth, 30.0f)))
    {
        PluginManager::DiscoverPlugins();
    }
    TimeGUI::PopStyleColor(2);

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

        static const char *s_TypeLabels[] = {"Designer Plugin (Zero-C++ TScript + .tecomp Components)",
                                             "Content Pack (.tecomp Components + Assets Only)",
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

        TimeGUI::Checkbox("Generate starter .tecomp Component (auto-Inspector & .tescene ready)",
                          &m_IncludeStarterComp);

        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.18f, 0.60f, 0.40f, 1.0f));
        if (TimeGUI::Button("Create & Enable Plugin", TEVector2(180.0f, 28.0f)))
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
        TimeGUI::PopStyleColor();
        TimeGUI::SameLine();
        if (TimeGUI::Button("Cancel", TEVector2(90.0f, 28.0f)))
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
    if (PluginManager::GetDiscoveredPlugins().empty())
    {
        PluginManager::DiscoverPlugins();
    }

    const auto &plugins = PluginManager::GetDiscoveredPlugins();
    if (plugins.empty())
    {
        TimeGUI::Spacing();
        TimeGUI::TextColored(TEVector4(0.6f, 0.65f, 0.75f, 1.0f),
                             "No plugins discovered in engine or project directories.");
        TimeGUI::Spacing();
        if (TimeGUI::Button("Scan Again", TEVector2(120.0f, 28.0f)))
        {
            PluginManager::DiscoverPlugins();
        }
    }
    else
    {
        // ── 3. Scrollable List of Plugin Cards ─────────────────────────────────
        TimeGUI::BeginChild("##PluginsListRegion", TEVector2(0, 0), false, TimeGUIWindowFlags_AlwaysVerticalScrollbar);

        int visibleCount = 0;
        for (size_t i = 0; i < plugins.size(); ++i)
        {
            const auto &plugin = plugins[i];
            if (m_SearchBar && !m_SearchBar->Matches(plugin.Name) && !m_SearchBar->Matches(plugin.Description) &&
                !m_SearchBar->Matches(plugin.Author) && !m_SearchBar->Matches(plugin.Category) &&
                !m_SearchBar->Matches(plugin.SubCategory))
                continue;

            visibleCount++;
            TimeGUI::PushID((int)i);

            // Card Container Layout Allocation with generous dimensions
            float cardWidth = TimeGUI::GetContentRegionAvail().x;
            float cardHeight = 96.0f;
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
                    dl.AddRectFilled(thumbMin, thumbMax, 0xFF161E2A, 8.0f);
                    dl.AddRect(thumbMin, thumbMax, 0xFF2B3A4F, 8.0f, 0, 1.0f);
                    TEVector2 center = TEVector2(thumbMin.x + thumbSize * 0.5f, thumbMin.y + thumbSize * 0.5f);
                    dl.AddCircleFilled(center, 14.0f, 0xFF24344A);
                    dl.AddCircle(center, 14.0f, 0xFF446690, 16, 1.5f);
                }
            }

            // Right Metadata Column (starts with comfortable 20px gap from thumbnail)
            float textStartX = thumbMax.x + 18.0f;

            // Row 1: Plugin Title, Version & State Badge
            TEVector2 titlePos = TEVector2(textStartX, cardMin.y + 14.0f);
            dl.AddText(titlePos, 0xFFFFFFFF, plugin.Name.c_str());

            float titleWidth = TimeGUI::CalcTextSize(plugin.Name).x;
            TEString verText = "v" + (plugin.Version.empty() ? TEString("1.0.0") : plugin.Version);
            TEVector2 verPos = TEVector2(textStartX + titleWidth + 12.0f, cardMin.y + 15.0f);
            TEVector2 verSize = TimeGUI::CalcTextSize(verText);
            dl.AddRectFilled(TEVector2(verPos.x - 4.0f, verPos.y - 1.0f),
                             TEVector2(verPos.x + verSize.x + 4.0f, verPos.y + verSize.y + 1.0f), 0x334477AA, 4.0f);
            dl.AddText(verPos, 0xFF9FC4E8, verText.c_str());

            bool isShipping = (plugin.State == EPluginState::Shipping);
            TEString stateText = isShipping ? "SHIPPING" : "EXPERIMENTAL";
            TEVector2 statePos = TEVector2(verPos.x + verSize.x + 14.0f, cardMin.y + 15.0f);
            TEVector2 stateSize = TimeGUI::CalcTextSize(stateText);
            dl.AddRectFilled(TEVector2(statePos.x - 4.0f, statePos.y - 1.0f),
                             TEVector2(statePos.x + stateSize.x + 4.0f, statePos.y + stateSize.y + 1.0f),
                             isShipping ? 0x3322AA55 : 0x33CC8822, 4.0f);
            dl.AddText(statePos, isShipping ? 0xFF55DD88 : 0xFFFFB84D, stateText.c_str());

            // Row 2: Category / SubCategory & Author
            TEString catLabel = (plugin.Category.empty() ? TEString("Engine") : plugin.Category) + " / " +
                                (plugin.SubCategory.empty() ? TEString("General") : plugin.SubCategory);
            TEString authorText =
                catLabel + "  |  Author: " + (plugin.Author.empty() ? TEString("TimeEngine Team") : plugin.Author);
            if (!plugin.DocsURL.IsEmpty())
                authorText += "  |  Docs: " + plugin.DocsURL;
            TEVector2 authorPos = TEVector2(textStartX, cardMin.y + 38.0f);
            dl.AddText(authorPos, 0xFF6D829A, authorText.c_str());

            // Row 3: Description (Truncated / Wrapped)
            TEString descText = plugin.Description.empty() ? "No description provided." : plugin.Description;
            if (descText.length() > 95)
                descText = descText.substr(0, 92) + "...";
            TEVector2 descPos = TEVector2(textStartX, cardMin.y + 60.0f);
            dl.AddText(descPos, 0xFFA0AFBE, descText.c_str());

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

    if (s_PluginRestartRequired || PluginManager::HasPendingRestart())
    {
        TimeGUI::Spacing();
        TimeGUI::Separator();
        TimeGUI::Spacing();
        TimeGUI::PushStyleColor(TimeGUICol_ChildBg, TEVector4(0.18f, 0.12f, 0.05f, 0.95f));
        TimeGUI::BeginChild("##PluginRestartNotice", TEVector2(0.0f, 44.0f), true);
        TimeGUI::AlignTextToFramePadding();
        TimeGUI::TextColored(TEColor(1.0f, 0.75f, 0.25f, 1.0f),
                             "  Plugin changes require an editor restart to take effect.");
        TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 150.0f);
        TimeGUI::PushStyleColor(TimeGUICol_Button, TEVector4(0.85f, 0.45f, 0.15f, 0.95f));
        TimeGUI::PushStyleColor(TimeGUICol_ButtonHovered, TEVector4(0.95f, 0.55f, 0.20f, 1.0f));
        if (TimeGUI::Button("Restart Editor", TEVector2(130.0f, 28.0f)))
        {
            RestartEditorToolbarOverlay::RequestRestart();
        }
        TimeGUI::PopStyleColor(2);
        TimeGUI::EndChild();
        TimeGUI::PopStyleColor();
    }

    TimeGUI::End();
}

TE_REGISTER_EDITOR_PANEL(PluginsPanel);
