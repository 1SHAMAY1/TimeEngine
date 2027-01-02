#include "PreRequisites.h"
#include "Widgets/UITreeView.hpp"
#include "TimeGUIScopes.hpp"

UITreeView::UITreeView(const TEString &id) : m_ID(id) {}

void UITreeView::DrawSelf()
{
    for (const auto &root : m_Roots)
    {
        RenderNodeRecursive(root);
    }
}

void UITreeView::RenderNodeRecursive(const UITreeNode &node)
{
    ScopedID idScope(node.ID);

    const bool isLeaf = node.IsLeaf || node.Children.IsEmpty();
    TEString displayLabel = (node.IconGlyph.empty() ? "" : (node.IconGlyph + " ")) + node.Label + "##" + node.ID;
    const bool open = TimeGUI::TreeNodeEx(displayLabel, false, isLeaf);

    if (TimeGUI::IsItemClicked(0))
    {
        m_SelectedNodeID = node.ID;
        if (OnNodeSelected)
            OnNodeSelected(node);
    }

    if (TimeGUI::IsItemHovered() && TimeGUI::IsMouseDoubleClicked(0))
    {
        if (OnNodeDoubleClicked)
            OnNodeDoubleClicked(node);
    }

    if (TimeGUI::IsItemHovered() && TimeGUI::IsMouseClicked(1))
    {
        if (OnNodeContextMenu)
            OnNodeContextMenu(node);
    }

    if (open)
    {
        if (!node.IsLeaf)
        {
            for (const auto &child : node.Children)
            {
                RenderNodeRecursive(child);
            }
        }
        TimeGUI::TreePop();
    }
}
