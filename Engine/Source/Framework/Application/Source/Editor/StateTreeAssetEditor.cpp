#include "PreRequisites.h"
#include "StateTreeAssetEditor.hpp"
#include "AI/StateTreeGraph.hpp"
#include "StateTreeAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Editor/DualViewDSLParser.hpp"
#include "EditorUtils.hpp"
#include "TimeGUI.hpp"

StateTreeAssetEditor::StateTreeAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false) {}

void StateTreeAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "State Tree: %s", m_TreeName.c_str());
    TimeGUI::Separator();

    bool changed = false;

    EditorUtils::DrawSectionHeader("States");

    TimeGUI::InputTextWithHint("##NewStateName", "New state name...", m_NewStateName);
    TimeGUI::SameLine();
    if (TimeGUI::Button("+ Add##AddState") && !m_NewStateName.IsEmpty())
    {
        bool exists = false;
        for (const auto &s : m_ParsedStates)
        {
            if (s == m_NewStateName)
            {
                exists = true;
                break;
            }
        }
        if (!exists)
        {
            m_ParsedStates.Add(m_NewStateName);
            m_SelectedStateIndex = (int)m_ParsedStates.GetSize() - 1;
            m_NewStateName.Clear();
            changed = true;
        }
    }

    if (m_ParsedStates.IsEmpty())
    {
        TimeGUI::TextDisabled("No states parsed yet. Edit script or add a state.");
    }
    else
    {
        if (m_SelectedStateIndex < 0 || m_SelectedStateIndex >= (int)m_ParsedStates.GetSize())
            m_SelectedStateIndex = 0;

        if (TimeGUI::BeginCombo("Active State##StateCombo", m_ParsedStates[m_SelectedStateIndex].c_str()))
        {
            for (int i = 0; i < (int)m_ParsedStates.GetSize(); ++i)
            {
                bool isSel = (i == m_SelectedStateIndex);
                if (TimeGUI::Selectable(m_ParsedStates[i].c_str(), isSel))
                    m_SelectedStateIndex = i;
                if (isSel)
                    TimeGUI::SetItemDefaultFocus();
            }
            TimeGUI::EndCombo();
        }

        TEString editName = m_ParsedStates[m_SelectedStateIndex];
        if (TimeGUI::InputText("Rename##StateRename", editName) && !editName.IsEmpty())
        {
            m_ParsedStates[m_SelectedStateIndex] = editName;
            changed = true;
        }
        TimeGUI::SameLine();
        if (m_ParsedStates.GetSize() > 1 && TimeGUI::Button("X##RemoveState"))
        {
            m_ParsedStates.RemoveAt((size_t)m_SelectedStateIndex);
            if (m_SelectedStateIndex >= (int)m_ParsedStates.GetSize())
                m_SelectedStateIndex = (int)m_ParsedStates.GetSize() - 1;
            changed = true;
        }

        TimeGUI::Spacing();
        TimeGUI::TextDisabled("Total States: %zu", m_ParsedStates.GetSize());
    }

    if (changed)
    {
        TEString updatedScript;
        OnGraphToScript(m_WorkingGraph, updatedScript);
        m_CodeEditor.SetText(updatedScript);
        m_TabScripts[tab.AssetPath] = updatedScript;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void StateTreeAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    TEString treeName = m_TreeName.IsEmpty() ? (graph.GetName().IsEmpty() ? "StateTree" : graph.GetName()) : m_TreeName;
    outScript = "state_tree \"" + treeName + "\" {\n";
    if (!m_ParsedStates.IsEmpty())
    {
        for (const auto &stateName : m_ParsedStates)
        {
            outScript += "    state \"" + stateName + "\" {\n";
            outScript += "        on_enter() { Log(\"Entered " + stateName + "\"); }\n";
            outScript += "    }\n";
        }
    }
    else
    {
        for (const auto &node : graph.GetNodes())
        {
            outScript += "    state \"" + node->Title + "\" {\n";
            outScript += "        on_enter() {}\n";
            outScript += "        on_tick(float dt) {}\n";
            outScript += "    }\n";
        }
    }
    outScript += "}\n";
}

bool StateTreeAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    DSLBlock root;
    if (!DualViewDSLParser::ParseDSL(inScript, root, outError))
        return false;

    m_ParsedStates.Clear();
    for (const auto &block : root.Children)
    {
        if (block.Keyword == "state_tree")
        {
            if (!block.Label.IsEmpty())
                m_TreeName = DualViewDSLParser::Unquote(block.Label);
            for (const auto &sub : block.Children)
            {
                if (sub.Keyword == "state")
                {
                    TEString sName = !sub.Label.IsEmpty() ? DualViewDSLParser::Unquote(sub.Label) : sub.Name;
                    if (!sName.IsEmpty())
                        m_ParsedStates.Add(sName);
                }
            }
        }
        else if (block.Keyword == "state")
        {
            TEString sName = !block.Label.IsEmpty() ? DualViewDSLParser::Unquote(block.Label) : block.Name;
            if (!sName.IsEmpty())
                m_ParsedStates.Add(sName);
        }
    }

    if (outGraph.GetNodes().IsEmpty())
    {
        auto rootNode = CreateRef<GraphNode>();
        rootNode->ID = 1;
        rootNode->Title = "Root";
        rootNode->NodeType = "StateRootNode";
        rootNode->Position = TEVector2(60.0f, 120.0f);

        auto idleNode = CreateRef<GraphNode>();
        idleNode->ID = 2;
        idleNode->Title = m_ParsedStates.IsEmpty() ? "Idle" : m_ParsedStates[0];
        idleNode->NodeType = "StateNode";
        idleNode->Position = TEVector2(320.0f, 120.0f);

        outGraph.GetNodes().Add(rootNode);
        outGraph.GetNodes().Add(idleNode);
    }
    return true;
}

void StateTreeAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/StateTreeIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Purple / Magenta
    dl.AddRectFilled(min, max, TIMEGUI_COL32(140, 45, 185, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(28, 16, 38, 255), 2.0f);

    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    // Branching Tree icon
    dl.AddCircleFilled(TEVector2(cx, cy - 8.0f), 4.0f, TIMEGUI_COL32(220, 120, 255, 255));
    dl.AddCircleFilled(TEVector2(cx - 8.0f, cy + 6.0f), 3.5f, TIMEGUI_COL32(180, 80, 240, 255));
    dl.AddCircleFilled(TEVector2(cx + 8.0f, cy + 6.0f), 3.5f, TIMEGUI_COL32(180, 80, 240, 255));

    dl.AddLine(TEVector2(cx, cy - 4.0f), TEVector2(cx - 8.0f, cy + 3.0f), TIMEGUI_COL32(200, 100, 255, 255), 1.5f);
    dl.AddLine(TEVector2(cx, cy - 4.0f), TEVector2(cx + 8.0f, cy + 3.0f), TIMEGUI_COL32(200, 100, 255, 255), 1.5f);
    */
}

TE_REGISTER_ASSET_EDITOR(StateTreeAssetEditor);
