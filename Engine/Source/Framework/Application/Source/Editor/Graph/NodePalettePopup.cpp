#include "PreRequisites.h"
#include "Editor/Graph/NodePalettePopup.hpp"
#include "TimeGUI.hpp"

void NodePalettePopup::Clear() { m_Entries.Empty(); }

void NodePalettePopup::RegisterNode(const NodePaletteEntry &entry) { m_Entries.Add(entry); }

void NodePalettePopup::RegisterNode(const TEString &name, const TEString &category, const TEString &nodeType,
                                    const TEString &desc, TEFunction<TERef<GraphNode>()> factory)
{
    NodePaletteEntry entry;
    entry.Name = name;
    entry.Category = category;
    entry.NodeType = nodeType;
    entry.Description = desc;
    entry.Factory = factory;
    m_Entries.Add(entry);
}

void NodePalettePopup::Open(const TEVector2 &spawnGraphPos)
{
    m_IsOpen = true;
    m_JustOpened = true;
    m_SpawnGraphPos = spawnGraphPos;
    m_SearchBuffer = "";
}

TERef<GraphNode> NodePalettePopup::Draw()
{
    if (!m_IsOpen)
        return nullptr;

    TERef<GraphNode> spawnedNode = nullptr;

    if (m_JustOpened)
    {
        TimeGUI::OpenPopup("NodePaletteSearchPopup");
        m_JustOpened = false;
    }

    TimeGUI::SetNextWindowSize(TEVector2(320.0f, 380.0f), TimeGUI::TimeGUICond_Appearing);
    if (TimeGUI::BeginPopup("NodePaletteSearchPopup"))
    {
        TimeGUI::Text("Add Node");
        TimeGUI::Separator();

        TimeGUI::SetNextItemWidth(-1.0f);
        TimeGUI::InputTextWithHint("##NodeSearch", "Search nodes...", m_SearchBuffer, sizeof(m_SearchBuffer));

        TEString searchLower = m_SearchBuffer.ToLower();

        TimeGUI::Separator();
        TimeGUI::BeginChild("NodePaletteList", TEVector2(0, 0), false);

        // Group entries by category
        TEMap<TEString, TEArray<NodePaletteEntry>> categories;
        for (const auto &entry : m_Entries)
        {
            if (!searchLower.IsEmpty())
            {
                TEString nameLower = entry.Name.ToLower();
                TEString catLower = entry.Category.ToLower();
                if (!nameLower.Contains(searchLower) && !catLower.Contains(searchLower))
                    continue;
            }
            categories[entry.Category].Add(entry);
        }

        // Iterate using ForEach — avoids std::pair, uses engine types only
        categories.ForEach([&](const TEString &cat, const TEArray<NodePaletteEntry> &entries)
        {
            if (spawnedNode)
                return;

            bool showCat = searchLower.IsEmpty() ? TimeGUI::TreeNodeEx(cat) : true;
            if (showCat)
            {
                for (const auto &entry : entries)
                {
                    if (TimeGUI::Selectable(entry.Name))
                    {
                        if (entry.Factory)
                        {
                            spawnedNode = entry.Factory();
                            if (spawnedNode)
                                spawnedNode->Position = m_SpawnGraphPos;
                        }
                        m_IsOpen = false;
                        TimeGUI::CloseCurrentPopup();
                        break;
                    }
                    if (spawnedNode)
                        break;
                    if (!entry.Description.IsEmpty() && TimeGUI::IsItemHovered())
                        TimeGUI::SetTooltip(entry.Description.c_str());
                }
                if (searchLower.IsEmpty())
                    TimeGUI::TreePop();
            }
        });

        TimeGUI::EndChild();
        TimeGUI::EndPopup();
    }
    else
    {
        m_IsOpen = false;
    }

    return spawnedNode;
}
