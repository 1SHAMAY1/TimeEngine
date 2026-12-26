#pragma once

#include "PreRequisites.h"
#include "AssetComponentContainer.hpp"
#include "ComponentRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

/**
 * Reusable UE5-style left-hand hierarchy & component panel for non-DataAsset editors.
 * Provides: "+ Add Component" popup, parent-child node tree with visibility & delete icons,
 * and a live Details section wired to ComponentRegistry::OnPropertyChanged.
 */
class TE_API AssetComponentHierarchyPanel
{
public:
    AssetComponentHierarchyPanel() = default;

    EntityID GetSelectedNodeID() const { return m_SelectedNodeID; }
    void SetSelectedNodeID(EntityID id) { m_SelectedNodeID = id; }

    /** Draws the panel and returns true if the asset was modified (caller should mark dirty). */
    bool Draw(AssetComponentContainer &container, const TEString &popupId = "AssetAddCompPopup",
              const TEArray<TEString> &allowedComponents = {})
    {
        bool dirty = false;
        container.EnsureInitialized("Root");
        if (m_SelectedNodeID == 0 || !container.FindNode(m_SelectedNodeID))
            m_SelectedNodeID = container.GetRootID();

        // Header Toolbar: + Add Component / + Child Node
        TimeGUI::PushButtonTint(TEVector4(0.18f, 0.62f, 0.42f, 1.0f));
        float fullW = TimeGUI::GetContentRegionAvail().x;
        float addBtnW = Max(90.0f, fullW * 0.62f);
        bool openAdd = TimeGUI::Button(("   Add##" + popupId).c_str(), TEVector2(addBtnW, 24.0f));
        TimeGUI::PopButtonTint();
        {
            TEVector2 bMin = TimeGUI::GetItemRectMin();
            TEVector2 bMax = TimeGUI::GetItemRectMax();
            TEVector2 c((bMin.x + bMax.x) * 0.5f - 20.0f, (bMin.y + bMax.y) * 0.5f);
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(c.x - 7.0f, c.y - 7.0f),
                                        TEVector2(c.x + 7.0f, c.y + 7.0f), TIMEGUI_COL32(255, 255, 255, 245));
        }
        if (openAdd)
            TimeGUI::OpenPopup(popupId.c_str());

        TimeGUI::SameLine();
        if (TimeGUI::Button(("+ Node##" + popupId).c_str(), TEVector2(-1.0f, 24.0f)))
        {
            TEString newName = "Node_" + TEString::FromInt(static_cast<int>(container.GetNodes().Num()));
            m_SelectedNodeID = container.CreateChildNode(newName, m_SelectedNodeID);
            dirty = true;
        }

        if (TimeGUI::BeginPopup(popupId.c_str()))
        {
            TimeGUI::InputTextWithHint("##CompSearch", "Search components...", m_SearchFilter);
            TimeGUI::Separator();
            for (const auto &[className, meta] : ComponentRegistry::Get().GetComponents())
            {
                if (meta.IsInternal)
                    continue;
                if (!allowedComponents.IsEmpty() && !allowedComponents.Contains(className))
                    continue;
                TEString disp = meta.DisplayName.IsEmpty() ? className : meta.DisplayName;
                if (!m_SearchFilter.IsEmpty() && !disp.Contains(m_SearchFilter, ESearchCase::IgnoreCase) &&
                    !className.Contains(m_SearchFilter, ESearchCase::IgnoreCase))
                    continue;

                if (TimeGUI::MenuItem((disp + "##" + className).c_str()))
                {
                    container.AddComponentByName(m_SelectedNodeID, className);
                    dirty = true;
                }
            }
            TimeGUI::EndPopup();
        }

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(0.65f, 0.82f, 1.0f, 1.0f), "Hierarchy");
        TimeGUI::Separator();

        // Compact node tree
        if (TimeGUI::BeginChild(("##AssetECSTree_" + popupId).c_str(), TEVector2(0.0f, 140.0f), true))
        {
            DrawNodeRecursive(container, container.GetRootID(), dirty);
        }
        TimeGUI::EndChild();

        TimeGUI::Spacing();
        TimeGUI::TextColored(TEColor(1.0f, 0.82f, 0.35f, 1.0f), "Component Details");
        TimeGUI::Separator();

        TEArray<ComponentID> compIDs = container.GetComponentIDs(m_SelectedNodeID);
        ComponentID pendingRemove = NullComponentID;
        auto &registry = ComponentRegistry::Get();
        for (size_t i = 0; i < compIDs.Num(); ++i)
        {
            const ComponentID cid = compIDs[i];
            void *comp = container.GetComponentRaw(m_SelectedNodeID, cid);
            if (!comp)
                continue;
            const ComponentMetadata *meta = registry.GetMetadataByID(cid);
            TEString cname = meta ? meta->ClassName : TEString(ComponentTypeRegistry::Get().GetName(cid));
            TEString dname = (meta && !meta->DisplayName.IsEmpty()) ? meta->DisplayName : cname;
            bool isProtected = (cname == "TagComponent" || cname == "TransformComponent");
            TEString headerId = dname + "###AssetComp_" + cname + "_" + TEString::FromInt(static_cast<int>(cid));

            bool open = TimeGUI::CollapsingHeader(headerId, TimeGUITreeNodeFlags_DefaultOpen);
            if (!isProtected)
            {
                TEVector2 hMin = TimeGUI::GetItemRectMin();
                TEVector2 hMax = TimeGUI::GetItemRectMax();
                float sz = Max(14.0f, (hMax.y - hMin.y) - 4.0f);
                float bx = hMax.x - sz - 4.0f;
                float by = hMin.y + (hMax.y - hMin.y - sz) * 0.5f;
                TEVector2 prev = TimeGUI::GetCursorScreenPos();
                TimeGUI::SetCursorScreenPos(TEVector2(bx, by));
                bool clicked = TimeGUI::InvisibleButton(("##DelAssetComp_" + headerId).c_str(), TEVector2(sz, sz));
                bool hov = TimeGUI::IsItemHovered();
                TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
                dl.AddRectFilled(TEVector2(bx, by), TEVector2(bx + sz, by + sz),
                                 hov ? TIMEGUI_COL32(72, 24, 24, 235) : TIMEGUI_COL32(20, 24, 34, 220), 3.0f);
                uint32_t tint = hov ? TIMEGUI_COL32(255, 96, 96, 255) : TIMEGUI_COL32(205, 130, 130, 210);
                if (!UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(bx + 2.0f, by + 2.0f),
                                                 TEVector2(bx + sz - 2.0f, by + sz - 2.0f), tint))
                    dl.AddText(TEVector2(bx + 2.0f, by + 1.0f), tint, "X");
                if (clicked)
                    pendingRemove = cid;
                TimeGUI::SetCursorScreenPos(prev);
                TimeGUI::Dummy(TEVector2(0.0f, 0.0f));
            }

            if (open && meta)
            {
                TimeGUI::PushID(headerId);
                for (size_t p = 0; p < meta->Properties.Num(); ++p)
                {
                    const auto &prop = meta->Properties[p];
                    if (prop.Condition && !prop.Condition(comp))
                        continue;
                    if (!prop.DrawFunc)
                        continue;
                    TimeGUI::PushID(prop.Name.c_str());
                    bool edited = prop.DrawFunc(comp, prop.DisplayName);
                    TimeGUI::PopID();
                    if (edited || TimeGUI::IsItemDeactivatedAfterEdit())
                    {
                        if (meta->OnPropertyChanged)
                            meta->OnPropertyChanged(container.GetEntityManager(), m_SelectedNodeID, comp, prop.Name);
                        dirty = true;
                    }
                }
                TimeGUI::PopID();
            }
        }
        if (pendingRemove != NullComponentID)
        {
            container.RemoveComponentByID(m_SelectedNodeID, pendingRemove);
            dirty = true;
        }
        return dirty;
    }

private:
    void DrawNodeRecursive(AssetComponentContainer &container, EntityID nodeId, bool &dirty)
    {
        AssetNodeEntry *node = container.FindNode(nodeId);
        if (!node)
            return;

        bool hasChildren = false;
        const auto &nodes = container.GetNodes();
        for (size_t i = 0; i < nodes.Num(); ++i)
        {
            if (nodes[i].ParentID == nodeId)
            {
                hasChildren = true;
                break;
            }
        }

        int flags =
            TimeGUITreeNodeFlags_OpenOnArrow | TimeGUITreeNodeFlags_DefaultOpen | TimeGUITreeNodeFlags_SpanAvailWidth;
        if (!hasChildren)
            flags |= TimeGUITreeNodeFlags_Leaf;
        if (m_SelectedNodeID == nodeId)
            flags |= TimeGUITreeNodeFlags_Selected;

        TEString displayText = node->Name;
        float rowAvail = TimeGUI::GetContentRegionAvail().x;
        const float deleteReserve = (nodeId != container.GetRootID()) ? 24.0f : 0.0f;
        float maxTextW = Max(24.0f, rowAvail - deleteReserve - 22.0f);
        if (TimeGUI::CalcTextSize(displayText.c_str()).x > maxTextW)
        {
            while (displayText.Length() > 4 && TimeGUI::CalcTextSize((displayText + "...").c_str()).x > maxTextW)
                displayText = displayText.Substr(0, displayText.Length() - 1);
            displayText += "...";
        }
        TEString label = displayText + "##AssetNode_" + TEString::FromInt64(static_cast<int64>(nodeId));
        bool open = TimeGUI::TreeNodeEx(label.c_str(), flags);
        if (TimeGUI::IsItemClicked())
            m_SelectedNodeID = nodeId;

        if (nodeId != container.GetRootID())
        {
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            float sz = Max(14.0f, (rMax.y - rMin.y) - 4.0f);
            float bx = rMax.x - sz - 2.0f;
            float by = rMin.y + (rMax.y - rMin.y - sz) * 0.5f;
            TEVector2 prev = TimeGUI::GetCursorScreenPos();
            TimeGUI::SetCursorScreenPos(TEVector2(bx, by));
            if (TimeGUI::InvisibleButton(("##DelNode_" + label).c_str(), TEVector2(sz, sz)))
            {
                EntityID parent = node->ParentID;
                container.DeleteNode(nodeId);
                if (m_SelectedNodeID == nodeId)
                    m_SelectedNodeID = parent != 0 ? parent : container.GetRootID();
                dirty = true;
                TimeGUI::SetCursorScreenPos(prev);
                TimeGUI::Dummy(TEVector2(0.0f, 0.0f));
                if (open)
                    TimeGUI::TreePop();
                return;
            }
            bool hov = TimeGUI::IsItemHovered();
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            dl.AddRectFilled(TEVector2(bx, by), TEVector2(bx + sz, by + sz),
                             hov ? TIMEGUI_COL32(72, 24, 24, 235) : TIMEGUI_COL32(20, 24, 34, 220), 3.0f);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(bx + 2.0f, by + 2.0f),
                                        TEVector2(bx + sz - 2.0f, by + sz - 2.0f),
                                        hov ? TIMEGUI_COL32(255, 96, 96, 255) : TIMEGUI_COL32(205, 130, 130, 210));
            TimeGUI::SetCursorScreenPos(prev);
            TimeGUI::Dummy(TEVector2(0.0f, 0.0f));
        }

        if (open)
        {
            TEArray<EntityID> children;
            for (size_t i = 0; i < nodes.Num(); ++i)
            {
                if (nodes[i].ParentID == nodeId)
                    children.Add(nodes[i].ID);
            }
            for (size_t i = 0; i < children.Num(); ++i)
                DrawNodeRecursive(container, children[i], dirty);
            TimeGUI::TreePop();
        }
    }

    EntityID m_SelectedNodeID = 0;
    TEString m_SearchFilter;
};
