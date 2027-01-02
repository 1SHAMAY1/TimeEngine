#include "PreRequisites.h"
#include "Editor/ECS/EditorWorld.hpp"
#include "GameplayTagManager.hpp"
#include "GameplayTagWidgets.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "TimeGUIToolkit.hpp"

static TEString s_NewTagBuffer = "";
static TEString s_NewDescBuffer = "";
static TEString s_SearchFilter = "";
static bool s_ShowAddTagModal = false;
static TEString s_SelectedTagPath = "";

static void DrawTagTreeRecursive(const GameplayTagTreeNode &node)
{
    for (const auto &pair : node.Children)
    {
        if (!pair.second)
            continue;
        const auto &child = *pair.second;
        const bool isLeaf = child.Children.IsEmpty();
        const bool isSelected = (s_SelectedTagPath == child.FullTagPath);

        const bool open = TimeGUI::TreeNode(child.SegmentName + "##" + child.FullTagPath, false, isSelected, isLeaf);
        if (TimeGUI::IsItemClicked())
            s_SelectedTagPath = child.FullTagPath;

        if (open)
        {
            DrawTagTreeRecursive(child);
            TimeGUI::TreePop();
        }
    }
}

static ButtonConfig MakeSettingsSemanticButton(const TEColor &tint, const TEVector2 &size = {0.0f, 0.0f})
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

static void DrawGameplayTagProjectSettings()
{
    auto &manager = GameplayTagManager::Get();
    const UITheme theme = TimeGUI::GetTheme();

    TimeGUIToolkit::SectionHeader("Gameplay Tags Manager");

    if (ScopedRow actionRow{6.0f})
    {
        TimeGUIToolkit::SearchBox("SearchGameplayTags", s_SearchFilter, "Search tags...");
        if (TimeGUI::Button("Add New Tag", MakeSettingsSemanticButton(theme.Success, TEVector2(120.0f, 0.0f))))
            s_ShowAddTagModal = true;
        if (TimeGUI::Button("Save Tag Table", MakeSettingsSemanticButton(theme.Success, TEVector2(130.0f, 0.0f))))
            manager.SaveTagsToINI("Config/GameplayTags.ini");
    }

    TimeGUI::Spacing(6.0f);

    if (s_ShowAddTagModal)
    {
        if (ScopedPanel addBox{"AddTagBox", TEVector2(0.0f, 118.0f), true})
        {
            TimeGUI::TextColored(theme.Success, "Add New Tag Definition");
            TimeGUI::InputText("Tag Path##NewTag", s_NewTagBuffer, "e.g. Player.Status.Stunned");
            TimeGUI::InputText("Description##NewDesc", s_NewDescBuffer, "Optional tag documentation");
            if (ScopedRow btnRow{6.0f})
            {
                if (TimeGUI::Button("Confirm Add", MakeSettingsSemanticButton(theme.Success, TEVector2(110.0f, 0.0f))))
                {
                    const TEString tagStr = s_NewTagBuffer.Trim();
                    if (!tagStr.IsEmpty())
                    {
                        manager.RegisterTag(tagStr, s_NewDescBuffer);
                        s_NewTagBuffer.Clear();
                        s_NewDescBuffer.Clear();
                        s_ShowAddTagModal = false;
                    }
                }
                if (TimeGUI::Button("Cancel##AddTag", TEVector2(80.0f, 0.0f)))
                    s_ShowAddTagModal = false;
            }
        }
        TimeGUI::Spacing(6.0f);
    }

    if (ScopedRow splitRow{8.0f})
    {
        if (ScopedPanel treePane{"TagTreeRegion", TEVector2(TimeGUI::GetAvailableRegion().x * 0.55f, 280.0f), true})
        {
            TimeGUI::TextMuted("Registered Tag Hierarchy:");
            TimeGUI::Separator();

            const auto registeredTags = manager.GetRegisteredTags();
            TEArray<GameplayTag> filteredTags;
            const TEString filterStr = s_SearchFilter.ToLower();

            for (const auto &tag : registeredTags)
            {
                if (filterStr.IsEmpty() || tag.ToString().ToLower().Contains(filterStr))
                    filteredTags.Add(tag);
            }

            GameplayTagTreeNode tree = BuildTagHierarchyTree(filteredTags);
            DrawTagTreeRecursive(tree);
        }

        if (ScopedPanel detailsPane{"TagDetailsRegion", TEVector2(0.0f, 280.0f), true})
        {
            TimeGUI::TextMuted("Selected Tag Details:");
            TimeGUI::Separator();

            if (!s_SelectedTagPath.IsEmpty())
            {
                const GameplayTag selTag(s_SelectedTagPath);
                TimeGUI::TextColored(theme.Accent, s_SelectedTagPath);
                const TEString desc = manager.GetTagDescription(selTag);
                TimeGUI::Text("Description: " + (desc.IsEmpty() ? TEString("(No description)") : desc));
                TimeGUI::Text(TEString("Native Tag: ") + (manager.IsNativeTag(selTag) ? "Yes" : "No"));

                TimeGUI::Spacing(6.0f);
                if (TimeGUI::Button("Delete Tag", MakeSettingsSemanticButton(theme.Error, TEVector2(100.0f, 0.0f))))
                {
                    manager.RemoveTag(selTag);
                    s_SelectedTagPath.Clear();
                }
            }
            else
            {
                TimeGUI::TextWrapped("Select a tag in the tree to view properties.");
            }
        }
    }

    TimeGUI::Spacing(6.0f);
    TimeGUI::Separator();

    const auto issues = manager.ValidateTags();
    if (!issues.IsEmpty())
    {
        TimeGUI::TextColored(theme.Error, TEString::Format("Validation Issues (%u):", TECast<uint32>(issues.Num())));
        for (const auto &issue : issues)
        {
            TimeGUI::Text(
                TEString::Format("  - [%s] %s: %s", issue.Tag.ToString().c_str(),
                                 issue.IssueSeverity == TagValidationIssue::Severity::Error ? "ERROR" : "WARNING",
                                 issue.Message.c_str()));
        }
    }
    else
    {
        TimeGUI::TextColored(theme.Success, "[OK] All gameplay tags are valid and synchronized.");
    }
}

static SettingsPageComponent BuildGameplayTagProjectSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.GameplayTags";
    page.Category = "Project";
    page.DisplayName = "Gameplay Tags";
    page.Tooltip = "Hierarchical gameplay tag registry, descriptions, INI export, and validation";
    page.Order = 25;
    page.CustomDrawFn = DrawGameplayTagProjectSettings;
    return page;
}

TE_REGISTER_SETTINGS_PAGE(GameplayTagProjectSettings, BuildGameplayTagProjectSettingsPage);
