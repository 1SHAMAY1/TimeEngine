#pragma once
#include "PreRequisites.h"
#include "PropertyDrawers.hpp"
#include "GameplayTag.hpp"
#include "GameplayTagContainer.hpp"
#include "GameplayTagManager.hpp"
#include "TimeGUI.hpp"

// Node structure for building hierarchical tree views of tags
struct GameplayTagTreeNode
{
    TEString SegmentName;
    TEString FullTagPath;
    bool IsRegisteredTag = false;
    TEMap<TEString, TERef<GameplayTagTreeNode>> Children;
};

inline GameplayTagTreeNode BuildTagHierarchyTree(const TEArray<GameplayTag> &tags)
{
    GameplayTagTreeNode root;
    root.SegmentName = "Root";

    for (const auto &tag : tags)
    {
        const TEString &tagStr = tag.ToString();
        if (tagStr.IsEmpty())
            continue;

        GameplayTagTreeNode *curr = &root;
        TEArray<TEString> segments = tagStr.Split('.');
        TEString currentPath;

        for (const auto &segment : segments)
        {
            if (!currentPath.IsEmpty())
                currentPath += ".";
            currentPath += segment;

            if (!curr->Children.Contains(segment))
            {
                auto node = CreateRef<GameplayTagTreeNode>();
                node->SegmentName = segment;
                node->FullTagPath = currentPath;
                curr->Children[segment] = node;
            }
            curr = curr->Children[segment].get();
        }
        curr->IsRegisteredTag = true;
    }

    return root;
}

inline ButtonConfig MakeTagSemanticButton(const TEColor &tint, const TEVector2 &size = {0.0f, 0.0f})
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

// ===== Interactive Single GameplayTag Picker Widget =====

inline bool DrawGameplayTagWidget(const TEString &label, GameplayTag &tag)
{
    bool changed = false;
    TEString popupId = "GameplayTagPickerModal##" + label;

    TimeGUI::PushID(label);
    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text(label);

    TEString displayStr = tag.IsValid() ? tag.ToString() : "(None)";
    if (TimeGUI::Button(displayStr, TEVector2(200.0f, 0.0f)))
    {
        TimeGUI::OpenPopup(popupId);
    }

    if (tag.IsValid())
    {
        if (TimeGUI::Button("x##ClearTag", MakeTagSemanticButton(TimeGUI::GetTheme().Error)))
        {
            tag = GameplayTag();
            changed = true;
        }
    }
    TimeGUI::EndRow();

    if (TimeGUI::BeginPopup(popupId))
    {
        TimeGUI::Text("Select Gameplay Tag");
        TimeGUI::Separator();

        static TEString filterBuf;
        TimeGUI::InputText("Search##TagPicker", filterBuf);
        TEString filter = filterBuf.ToLower();

        TimeGUI::BeginPanel("TagPickerTree", TEVector2(320.0f, 220.0f), true);

        auto allTags = GameplayTagManager::Get().GetRegisteredTags();
        if (allTags.IsEmpty())
        {
            TimeGUI::TextMuted("No tags registered in manager.");
        }

        // Render matching tags or tree
        for (const auto &registeredTag : allTags)
        {
            const TEString &tagStr = registeredTag.ToString();
            TEString lowerStr = tagStr.ToLower();

            if (!filter.IsEmpty() && !lowerStr.Contains(filter))
                continue;

            bool isSelected = (tag == registeredTag);
            if (TimeGUI::Selectable(tagStr, isSelected))
            {
                tag = registeredTag;
                changed = true;
                TimeGUI::CloseCurrentPopup();
            }
        }

        TimeGUI::EndPanel();
        TimeGUI::Separator();

        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::Button("Clear Selection",
                            MakeTagSemanticButton(TimeGUI::GetTheme().Error, TEVector2(120.0f, 0.0f))))
        {
            tag = GameplayTag();
            changed = true;
            TimeGUI::CloseCurrentPopup();
        }
        if (TimeGUI::Button("Close", TEVector2(80.0f, 0.0f)))
        {
            TimeGUI::CloseCurrentPopup();
        }
        TimeGUI::EndRow();

        TimeGUI::EndPopup();
    }

    TimeGUI::PopID();
    return changed;
}

// Recursive helper to draw tag tree with checkboxes
inline void DrawTagTreeNodeCheckboxes(const GameplayTagTreeNode &node, GameplayTagContainer &container,
                                      const TEString &filter, bool &outChanged)
{
    node.Children.ForEach(
        [&](const TEString &key, const auto &childPtr)
        {
            if (!childPtr)
                return;
            const GameplayTagTreeNode &child = *childPtr;
            GameplayTag tag(child.FullTagPath);

            TEString lowerPath = child.FullTagPath.ToLower();
            (void)lowerPath;

            bool hasSubChildren = !child.Children.IsEmpty();

            TimeGUI::PushID(child.FullTagPath);
            TimeGUI::BeginRow(4.0f);

            bool isChecked = container.HasTagExact(tag);
            if (TimeGUI::Checkbox("##chk", &isChecked))
            {
                if (isChecked)
                {
                    container.AddTag(tag);
                }
                else
                {
                    container.RemoveTag(tag);
                }
                outChanged = true;
            }

            if (hasSubChildren)
            {
                bool isOpen = TimeGUI::TreeNode(child.SegmentName, true, false, false);
                TimeGUI::EndRow();
                if (isOpen)
                {
                    DrawTagTreeNodeCheckboxes(child, container, filter, outChanged);
                    TimeGUI::TreePop();
                }
            }
            else
            {
                TimeGUI::Text(child.SegmentName);
                TimeGUI::EndRow();
            }

            TimeGUI::PopID();
        });
}

// ===== Interactive GameplayTagContainer Multi-Select / Checkbox Tree Widget =====

inline bool DrawGameplayTagContainerWidget(const TEString &label, GameplayTagContainer &container)
{
    bool changed = false;
    TEString popupId = "GameplayTagContainerPickerModal##" + label;

    TimeGUI::PushID(label);
    TimeGUI::Text(TEString::Format("%s (%zu tags)", label.c_str(), container.Size()));

    // Render active tags as removable chips / badges
    auto currentTags = container.GetTags();
    if (currentTags.IsEmpty())
    {
        TimeGUI::TextMuted("  (No tags assigned)");
    }
    else
    {
        TimeGUI::BeginRow(4.0f);
        for (const auto &tag : currentTags)
        {
            TEString chipText = tag.ToString() + "  x##Remove_" + tag.ToString();
            if (TimeGUI::Button(chipText))
            {
                container.RemoveTag(tag);
                changed = true;
            }
        }
        TimeGUI::EndRow();
    }

    if (TimeGUI::Button("Edit Tags / Checkboxes...",
                        MakeTagSemanticButton(TimeGUI::GetTheme().Accent, TEVector2(180.0f, 0.0f))))
    {
        TimeGUI::OpenPopup(popupId);
    }

    if (TimeGUI::BeginPopup(popupId))
    {
        TimeGUI::Text("Gameplay Tag Container Editor");
        TimeGUI::Separator();

        static TEString filterBuf;
        TimeGUI::InputText("Search##ContainerFilter", filterBuf);
        TEString filter = filterBuf.ToLower();

        TimeGUI::BeginPanel("TagContainerTree", TEVector2(380.0f, 260.0f), true);

        auto allTags = GameplayTagManager::Get().GetRegisteredTags();
        if (allTags.IsEmpty())
        {
            TimeGUI::TextMuted("No tags registered in manager.");
        }
        else
        {
            GameplayTagTreeNode tree = BuildTagHierarchyTree(allTags);
            DrawTagTreeNodeCheckboxes(tree, container, filter, changed);
        }

        TimeGUI::EndPanel();
        TimeGUI::Separator();

        // Quick add new tag
        static TEString newTagBuf;
        TimeGUI::BeginRow(6.0f);
        TimeGUI::InputText("New Tag##QuickAdd", newTagBuf);
        if (TimeGUI::Button("Add & Assign##QuickBtn", MakeTagSemanticButton(TimeGUI::GetTheme().Success)))
        {
            if (!newTagBuf.IsEmpty())
            {
                GameplayTag registered = GameplayTagManager::Get().RegisterTag(newTagBuf);
                container.AddTag(registered);
                changed = true;
                newTagBuf.Clear();
            }
        }
        TimeGUI::EndRow();

        TimeGUI::Separator();

        TimeGUI::BeginRow(6.0f);
        if (TimeGUI::Button("Clear All", MakeTagSemanticButton(TimeGUI::GetTheme().Error, TEVector2(100.0f, 0.0f))))
        {
            container.Clear();
            changed = true;
        }
        if (TimeGUI::Button("Close", TEVector2(100.0f, 0.0f)))
        {
            TimeGUI::CloseCurrentPopup();
        }
        TimeGUI::EndRow();

        TimeGUI::EndPopup();
    }

    TimeGUI::PopID();
    return changed;
}

// ===== TEPropertyDrawer Specializations =====

template <> struct TEPropertyDrawer<GameplayTag>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        if (addr)
            return DrawGameplayTagWidget(displayName, *static_cast<GameplayTag *>(addr));
        return false;
    }

    static TEString Serialize(void *addr)
    {
        if (!addr)
            return "";
        return static_cast<GameplayTag *>(addr)->ToString();
    }

    static void Deserialize(void *addr, const TEString &data)
    {
        if (addr)
            *static_cast<GameplayTag *>(addr) = GameplayTag(data);
    }
};

template <> struct TEPropertyDrawer<GameplayTagContainer>
{
    static bool Draw(void *addr, const TEString &displayName)
    {
        if (addr)
            return DrawGameplayTagContainerWidget(displayName, *static_cast<GameplayTagContainer *>(addr));
        return false;
    }

    static TEString Serialize(void *addr)
    {
        if (!addr)
            return "";
        return static_cast<GameplayTagContainer *>(addr)->GetTagsAsString();
    }

    static void Deserialize(void *addr, const TEString &data)
    {
        if (addr)
        {
            auto *container = static_cast<GameplayTagContainer *>(addr);
            container->Clear();
            TEArray<TEString> tags = data.Split(',');
            for (const auto &tagStr : tags)
            {
                TEString trimmed = tagStr.Trim();
                if (!trimmed.IsEmpty())
                    container->AddTag(trimmed);
            }
        }
    }
};

TE_REGISTER_PROPERTY_DRAWER(GameplayTag, &TEPropertyDrawer<GameplayTag>::Draw)
TE_REGISTER_PROPERTY_DRAWER(GameplayTagContainer, &TEPropertyDrawer<GameplayTagContainer>::Draw)
