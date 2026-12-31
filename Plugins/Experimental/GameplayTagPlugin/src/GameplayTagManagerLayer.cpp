#include "GameplayTagManagerLayer.hpp"
#include "Log.h"
#include "GameplayTagWidgets.hpp"

GameplayTagManagerLayer::GameplayTagManagerLayer(const TEString &name)
{
    if (!name.IsEmpty())
        m_WindowTitle = name;
    m_SearchBar = CreateRef<UISearchBar>("Search gameplay tags...", "##GameplayTagManagerSearch");
}

GameplayTagManagerLayer::~GameplayTagManagerLayer() {}

void GameplayTagManagerLayer::OnAttach()
{
    TE_CORE_INFO("[GameplayTagManagerLayer] Attached.");
    RefreshDiagnostics();
}

void GameplayTagManagerLayer::OnDetach() { TE_CORE_INFO("[GameplayTagManagerLayer] Detached."); }

void GameplayTagManagerLayer::OnUpdate(Timestep ts)
{
    if (m_StatusTimer > 0.0f)
    {
        m_StatusTimer -= ts.GetSeconds();
        if (m_StatusTimer <= 0.0f)
        {
            m_StatusMessage.Clear();
        }
    }
}

void GameplayTagManagerLayer::OnTimeGUIRender()
{
    if (!m_IsVisible)
        return;

    RenderMainWindow();
}

void GameplayTagManagerLayer::OnEvent(Event &event) {}

void GameplayTagManagerLayer::RefreshDiagnostics() { m_CachedIssues = GameplayTagManager::Get().ValidateTags(); }

static ButtonConfig MakePluginSemanticButton(const TEColor &tint, const TEVector2 &size = {0.0f, 0.0f})
{
    const UITheme theme = TimeGUI::GetTheme();
    ButtonConfig cfg;
    if (size.x > 0.0f)
        cfg.Width = UIDimension::Px(size.x);
    if (size.y > 0.0f)
        cfg.Height = UIDimension::Px(size.y);
    cfg.NormalBg = TEColor(tint.r * 0.24f + theme.WidgetBase.r * 0.76f, tint.g * 0.24f + theme.WidgetBase.g * 0.76f,
                           tint.b * 0.24f + theme.WidgetBase.b * 0.76f, 0.96f);
    cfg.HoveredBg = TEColor(tint.r * 0.40f + theme.WidgetHover.r * 0.60f, tint.g * 0.40f + theme.WidgetHover.g * 0.60f,
                            tint.b * 0.40f + theme.WidgetHover.b * 0.60f, 1.0f);
    cfg.ActiveBg = TEColor(tint.r * 0.56f + theme.WidgetActive.r * 0.44f, tint.g * 0.56f + theme.WidgetActive.g * 0.44f,
                           tint.b * 0.56f + theme.WidgetActive.b * 0.44f, 1.0f);
    cfg.TextColor = TEColor::White();
    return cfg;
}

void GameplayTagManagerLayer::RenderMainWindow()
{
    if (!TimeGUI::BeginWindow(m_WindowTitle, &m_IsVisible, false, m_WindowPos, m_WindowSize))
    {
        return;
    }

    // Top Header & Stats Bar
    size_t totalTags = GameplayTagManager::Get().GetTagCount();
    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text(TEString::Format("Registered Tags: %zu", totalTags));
    TimeGUI::Text(TEString::Format(" | Issues: %zu", m_CachedIssues.size()));

    if (!m_StatusMessage.empty())
    {
        TimeGUI::TextColored(TimeGUI::GetTheme().Success, " | " + m_StatusMessage);
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    // 1. Search Bar Widget
    if (m_SearchBar)
    {
        m_SearchBar->Draw();
        TimeGUI::Spacer(6.0f);
    }

    // 2. Main Content Split: Left (Tag Tree & Flat List), Right (Details / Editor)
    float windowWidth = m_WindowSize.x > 0.0f ? m_WindowSize.x : 700.0f;
    float leftColWidth = windowWidth * 0.50f;

    TimeGUI::BeginRow(8.0f);
    TimeGUI::BeginPanel("TagHierarchyPanel", TEVector2(leftColWidth, 260.0f), true);
    RenderTagHierarchyTree();
    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("TagDetailsPanel", TEVector2(0.0f, 260.0f), true);
    RenderSelectedTagDetails();
    TimeGUI::EndPanel();
    TimeGUI::EndRow();

    TimeGUI::Separator();

    // 3. Tab bar or sections: Add New Tag | INI File Management | Diagnostics & Auto-Fix
    if (TimeGUI::CollapsingHeader("+ Add New Gameplay Tag", true))
    {
        RenderAddNewTagSection();
    }

    if (TimeGUI::CollapsingHeader("INI Configuration File (Load / Save)"))
    {
        RenderINISection();
    }

    if (TimeGUI::CollapsingHeader("Tag Diagnostics & Auto-Fix"))
    {
        RenderDiagnosticsSection();
    }

    TimeGUI::EndWindow();
}

static void RenderTagTreeNodeInManager(const GameplayTagTreeNode &node, GameplayTag &selectedTag,
                                       const TERef<UISearchBar> &searchBar)
{
    for (const auto &pair : node.Children)
    {
        if (!pair.second)
            continue;
        const GameplayTagTreeNode &child = *pair.second;
        GameplayTag tag(child.FullTagPath);

        if (searchBar && !searchBar->GetQuery().empty())
        {
            if (!searchBar->Matches(child.FullTagPath) && !searchBar->Matches(child.SegmentName))
            {
                // Continue recursively if subchildren might match
                RenderTagTreeNodeInManager(child, selectedTag, searchBar);
                continue;
            }
        }

        bool hasSubChildren = !child.Children.empty();
        bool isSelected = (selectedTag == tag);

        TimeGUI::PushID(child.FullTagPath);

        if (hasSubChildren)
        {
            TimeGUI::BeginRow(4.0f);
            bool isOpen = TimeGUI::TreeNode(child.SegmentName, true, isSelected, false);
            if (TimeGUI::Button("Select"))
            {
                selectedTag = tag;
            }
            TimeGUI::EndRow();

            if (isOpen)
            {
                RenderTagTreeNodeInManager(child, selectedTag, searchBar);
                TimeGUI::TreePop();
            }
        }
        else
        {
            if (TimeGUI::Selectable(child.SegmentName, isSelected))
            {
                selectedTag = tag;
            }
        }

        TimeGUI::PopID();
    }
}

void GameplayTagManagerLayer::RenderTagHierarchyTree()
{
    TimeGUI::Text("Tag Hierarchy");
    TimeGUI::Separator();

    auto tags = GameplayTagManager::Get().GetRegisteredTags();
    if (tags.empty())
    {
        TimeGUI::TextMuted("No gameplay tags registered.");
        return;
    }

    GameplayTagTreeNode tree = BuildTagHierarchyTree(tags);
    RenderTagTreeNodeInManager(tree, m_SelectedTag, m_SearchBar);
}

void GameplayTagManagerLayer::RenderSelectedTagDetails()
{
    TimeGUI::Text("Tag Inspector");
    TimeGUI::Separator();

    if (!m_SelectedTag.IsValid())
    {
        TimeGUI::TextMuted("Select a tag from the hierarchy tree to inspect and edit.");
        return;
    }

    TimeGUI::Text("Tag Name: " + m_SelectedTag.ToString());
    TimeGUI::Text("Root Tag: " + m_SelectedTag.GetRootName());
    TimeGUI::Text("Leaf Name: " + m_SelectedTag.GetLeafName());
    TimeGUI::Text(TEString::Format("Depth: %zu", m_SelectedTag.GetDepth()));

    bool isNative = GameplayTagManager::Get().IsNativeTag(m_SelectedTag);
    if (isNative)
    {
        TimeGUI::TextColored(TimeGUI::GetTheme().Accent, "Source: Native (C++ Code)");
    }
    else
    {
        TimeGUI::TextMuted("Source: Dynamic / INI");
    }

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();
    TimeGUI::Text("Description:");

    TEString currentDesc = GameplayTagManager::Get().GetTagDescription(m_SelectedTag);
    if (m_DescEditBuffer.IsEmpty() && !currentDesc.empty())
    {
        m_DescEditBuffer = currentDesc;
    }

    TimeGUI::InputText("##DescEdit", m_DescEditBuffer);
    const UITheme theme = TimeGUI::GetTheme();
    if (TimeGUI::Button("Update Description", MakePluginSemanticButton(theme.Accent)))
    {
        GameplayTagManager::Get().SetTagDescription(m_SelectedTag, m_DescEditBuffer);
        m_StatusMessage = "Updated description for " + m_SelectedTag.ToString();
        m_StatusTimer = 3.0f;
    }

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();
    TimeGUI::Text("Rename Tag:");

    TimeGUI::BeginRow(6.0f);
    TimeGUI::InputText("New Name##RenameInput", m_RenameBuffer);
    if (TimeGUI::Button("Rename", MakePluginSemanticButton(theme.Accent)))
    {
        TEString newName = m_RenameBuffer;
        if (!newName.empty())
        {
            if (GameplayTagManager::Get().RenameTag(m_SelectedTag, newName))
            {
                m_StatusMessage = "Renamed " + m_SelectedTag.ToString() + " -> " + newName;
                m_SelectedTag = GameplayTag(newName);
                m_RenameBuffer.Clear();
                m_DescEditBuffer.Clear();
                m_StatusTimer = 3.0f;
                RefreshDiagnostics();
            }
        }
    }
    TimeGUI::EndRow();

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();

    if (TimeGUI::Button("Delete Tag", MakePluginSemanticButton(theme.Error, TEVector2(120.0f, 0.0f))))
    {
        TEString deletedName = m_SelectedTag.ToString();
        GameplayTagManager::Get().RemoveTag(m_SelectedTag);
        m_SelectedTag = GameplayTag();
        m_RenameBuffer.Clear();
        m_DescEditBuffer.Clear();
        m_StatusMessage = "Deleted tag: " + deletedName;
        m_StatusTimer = 3.0f;
        RefreshDiagnostics();
    }
}

void GameplayTagManagerLayer::RenderAddNewTagSection()
{
    TimeGUI::InputText("Tag Name (e.g. Character.Enemy.Boss)##NewTagInput", m_NewTagNameBuffer);
    TimeGUI::InputText("Description (Optional)##NewTagDescInput", m_NewTagDescBuffer);

    if (TimeGUI::Button("Add Tag to Registry", MakePluginSemanticButton(TimeGUI::GetTheme().Success, TEVector2(160.0f, 0.0f))))
    {
        TEString newTagStr = m_NewTagNameBuffer;
        if (!newTagStr.empty())
        {
            GameplayTag registered = GameplayTagManager::Get().RegisterTag(newTagStr, m_NewTagDescBuffer);
            m_SelectedTag = registered;
            m_StatusMessage = "Added tag: " + registered.ToString();
            m_StatusTimer = 3.0f;
            m_NewTagNameBuffer.Clear();
            m_NewTagDescBuffer.Clear();
            RefreshDiagnostics();
        }
    }
}

void GameplayTagManagerLayer::RenderINISection()
{
    TimeGUI::InputText("INI File Path##INIPathInput", m_INIFilePathBuffer);

    const UITheme theme = TimeGUI::GetTheme();
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Load / Import from INI", MakePluginSemanticButton(theme.Accent, TEVector2(200.0f, 0.0f))))
    {
        if (GameplayTagManager::Get().LoadTagsFromINI(m_INIFilePathBuffer))
        {
            m_StatusMessage = "Successfully imported tags from " + TEString(m_INIFilePathBuffer);
            RefreshDiagnostics();
        }
        else
        {
            m_StatusMessage = "Failed to open INI file: " + TEString(m_INIFilePathBuffer);
        }
        m_StatusTimer = 4.0f;
    }

    if (TimeGUI::Button("Save / Export to INI", MakePluginSemanticButton(theme.Success, TEVector2(200.0f, 0.0f))))
    {
        if (GameplayTagManager::Get().SaveTagsToINI(m_INIFilePathBuffer))
        {
            m_StatusMessage = "Successfully saved tags to " + TEString(m_INIFilePathBuffer);
        }
        else
        {
            m_StatusMessage = "Failed to write INI file: " + TEString(m_INIFilePathBuffer);
        }
        m_StatusTimer = 4.0f;
    }
    TimeGUI::EndRow();
}

void GameplayTagManagerLayer::RenderDiagnosticsSection()
{
    const UITheme theme = TimeGUI::GetTheme();
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Refresh Diagnostics"))
    {
        RefreshDiagnostics();
    }

    if (TimeGUI::Button("Auto-Fix All Tags", MakePluginSemanticButton(theme.Accent, TEVector2(160.0f, 0.0f))))
    {
        size_t fixed = GameplayTagManager::Get().FixTags();
        m_StatusMessage = "Fixed " + TEString::FromInt64(static_cast<int64_t>(fixed)) + " tag issue(s).";
        m_StatusTimer = 4.0f;
        RefreshDiagnostics();
    }
    TimeGUI::EndRow();

    TimeGUI::Spacer(6.0f);

    if (m_CachedIssues.IsEmpty())
    {
        TimeGUI::TextColored(theme.Success,
                             "All registered gameplay tags are valid! No issues found.");
    }
    else
    {
        TimeGUI::TextColored(theme.Warning,
                             TEString::Format("Found %zu issue(s):", static_cast<size_t>(m_CachedIssues.Num())));
        for (int32_t i = 0; i < m_CachedIssues.Num(); ++i)
        {
            const auto &issue = m_CachedIssues[i];
            if (issue.IssueSeverity == TagValidationIssue::Severity::Error)
            {
                TimeGUI::TextColored(theme.Error, "  [ERROR] " + issue.Message);
            }
            else
            {
                TimeGUI::TextColored(theme.Warning, "  [WARN]  " + issue.Message);
            }
        }
    }
}
