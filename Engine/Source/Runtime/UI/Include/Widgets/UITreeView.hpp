#pragma once
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "MathUtils.hpp"

struct UITreeNode
{
    TEString ID;
    TEString Label;
    TEString IconGlyph;
    bool IsLeaf = false;
    void *UserData = nullptr;
    TEArray<UITreeNode> Children;
};

class TE_API UITreeView
{
public:
    UITreeView(const TEString &id = "##UITreeView");

    const TEString &GetID() const { return m_ID; }
    void SetSize(const TEVector2 &size) { m_Size = size; }
    const TEVector2 &GetSize() const { return m_Size; }
    void SetVisible(bool visible) { m_Visible = visible; }
    bool IsVisible() const { return m_Visible; }

    void SetRootNodes(const TEArray<UITreeNode> &roots) { m_Roots = roots; }
    const TEArray<UITreeNode> &GetRootNodes() const { return m_Roots; }

    void SetSelectedNode(const TEString &nodeID) { m_SelectedNodeID = nodeID; }
    const TEString &GetSelectedNode() const { return m_SelectedNodeID; }

    void Draw()
    {
        if (m_Visible)
            DrawSelf();
    }
    void DrawSelf();

    TEFunction<void(const UITreeNode &)> OnNodeSelected;
    TEFunction<void(const UITreeNode &)> OnNodeDoubleClicked;
    TEFunction<void(const UITreeNode &)> OnNodeContextMenu;

private:
    void RenderNodeRecursive(const UITreeNode &node);

    TEString m_ID;
    TEVector2 m_Size = {0.0f, 0.0f};
    bool m_Visible = true;
    TEArray<UITreeNode> m_Roots;
    TEString m_SelectedNodeID;
};
