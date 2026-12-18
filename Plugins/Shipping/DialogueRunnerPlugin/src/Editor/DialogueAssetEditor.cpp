#include "Editor/DialogueAssetEditor.hpp"
#include "Log.h"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"

DialogueAssetEditor::DialogueAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    auto &palette = m_Canvas.GetPalette();

    palette.RegisterNode("Dialogue Line", "Dialogue", "DialogueLineNode", "Single line of spoken dialogue with speaker name",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Dialogue Line";
            node->NodeType = "DialogueLineNode";
            node->Category = "Dialogue";
            node->HeaderColor = TEColor(0.4f, 0.3f, 0.8f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->InputPins.Add(GraphPin(0, 0, "In", flowType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Next", flowType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Player Choice", "Choices", "DialogueChoiceNode", "Branching choices presented to the player",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Choice";
            node->NodeType = "DialogueChoiceNode";
            node->Category = "Choices";
            node->HeaderColor = TEColor(0.2f, 0.6f, 0.8f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->InputPins.Add(GraphPin(0, 0, "In", flowType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Choice 1", flowType, PinDirection::Output));
            node->OutputPins.Add(GraphPin(0, 0, "Choice 2", flowType, PinDirection::Output));
            return node;
        });
}

TEString DialogueAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "// TimeEngine Narrative Dialogue Tree\n"
           "dialogue \"Start\" {\n"
           "    speaker: \"Narrator\";\n"
           "    text: \"Welcome to TimeEngine! Where would you like to go?\";\n"
           "\n"
           "    choice \"Visit the Town\" -> \"Town\";\n"
           "    choice \"Explore the Ruins\" -> \"Ruins\";\n"
           "}\n"
           "\n"
           "dialogue \"Town\" {\n"
           "    speaker: \"Merchant\";\n"
           "    text: \"Safe travels, adventurer!\";\n"
           "}\n"
           "\n"
           "dialogue \"Ruins\" {\n"
           "    speaker: \"Narrator\";\n"
           "    text: \"An ancient clockwork mechanism hums softly.\";\n"
           "}\n"
           "---EndTScript---\n";
}

void DialogueAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "DialogueRunnerPlugin/PluginIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Indigo / Violet background
    dl.AddRectFilled(min, max, TIMEGUI_COL32(95, 60, 180, 230), 4.0f);

    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(20, 15, 35, 255), 2.0f);

    float cx = (cMin.x + cMax.x) * 0.5f;
    float cy = (cMin.y + cMax.y) * 0.5f;

    // Chat speech bubble icon
    dl.AddRectFilled(TEVector2(cx - 7.0f, cy - 5.0f), TEVector2(cx + 7.0f, cy + 3.0f), TIMEGUI_COL32(160, 130, 255, 255), 2.0f);
    dl.AddTriangleFilled(TEVector2(cx - 3.0f, cy + 3.0f), TEVector2(cx - 6.0f, cy + 7.0f), TEVector2(cx + 1.0f, cy + 3.0f), TIMEGUI_COL32(160, 130, 255, 255));
    */
}

void DialogueAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    TimeGUI::TextColored(TEColor(0.6f, 0.5f, 1.0f, 1.0f), "Dialogue Live Playback Simulator");
    TimeGUI::Separator();

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 cursor = TimeGUI::GetCursorScreenPos();
    float previewW = size.x;
    float previewH = Max(100.0f, size.y - 30.0f);

    dl.AddRectFilled(cursor, TEVector2(cursor.x + previewW, cursor.y + previewH), TIMEGUI_COL32(15, 12, 25, 255), 4.0f);

    // Render dialogue preview box
    TEVector2 boxMin(cursor.x + 10.0f, cursor.y + previewH * 0.55f);
    TEVector2 boxMax(cursor.x + previewW - 10.0f, cursor.y + previewH - 10.0f);
    dl.AddRectFilled(boxMin, boxMax, TIMEGUI_COL32(28, 22, 45, 240), 4.0f);
    dl.AddRect(boxMin, boxMax, TIMEGUI_COL32(110, 80, 200, 255), 4.0f, 1.5f);
}

void DialogueAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "Dialogue Node Properties");
    TimeGUI::Separator();

    static TEString speaker = "Narrator";
    TimeGUI::InputText("Speaker Name", speaker);

    static TEString text = "Welcome to the world!";
    TimeGUI::InputTextMultiline("Dialogue Line", text, TEVector2(-1.0f, 60.0f));

    TimeGUI::Spacing();
    TimeGUI::TextColored(TEColor(0.8f, 0.7f, 1.0f, 1.0f), "Choices & Branching");
    TimeGUI::Separator();
    if (TimeGUI::Button("+ Add Choice Option", TEVector2(-1.0f, 24.0f)))
    {
    }
}

void DialogueAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "// TimeEngine Narrative Dialogue Script\n"
                    "dialogue_node StartNode {\n"
                    "    speaker: \"Narrator\";\n"
                    "    text: \"Welcome to TimeEngine!\";\n"
                    "\n"
                    "    choice \"Continue Journey\" -> Node_Town;\n"
                    "    choice \"Explore Ruins\" -> Node_Ruins;\n"
                    "}\n";
    }
}

bool DialogueAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    if (outGraph.GetNodes().IsEmpty())
    {
        GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor(1.0f, 1.0f, 1.0f, 1.0f));

        auto startNode = CreateRef<GraphNode>();
        startNode->ID = 1;
        startNode->Title = "Start: Welcome";
        startNode->NodeType = "DialogueLineNode";
        startNode->Position = TEVector2(80.0f, 120.0f);
        startNode->InputPins.Add(GraphPin(101, 1, "Entry", flowType, PinDirection::Input));
        startNode->OutputPins.Add(GraphPin(102, 1, "Option A", flowType, PinDirection::Output));
        startNode->OutputPins.Add(GraphPin(103, 1, "Option B", flowType, PinDirection::Output));

        auto townNode = CreateRef<GraphNode>();
        townNode->ID = 2;
        townNode->Title = "Town Square";
        townNode->NodeType = "DialogueLineNode";
        townNode->Position = TEVector2(360.0f, 60.0f);
        townNode->InputPins.Add(GraphPin(201, 2, "Enter", flowType, PinDirection::Input));
        townNode->OutputPins.Add(GraphPin(202, 2, "Exit", flowType, PinDirection::Output));

        auto ruinsNode = CreateRef<GraphNode>();
        ruinsNode->ID = 3;
        ruinsNode->Title = "Ancient Ruins";
        ruinsNode->NodeType = "DialogueLineNode";
        ruinsNode->Position = TEVector2(360.0f, 200.0f);
        ruinsNode->InputPins.Add(GraphPin(301, 3, "Enter", flowType, PinDirection::Input));
        ruinsNode->OutputPins.Add(GraphPin(302, 3, "Exit", flowType, PinDirection::Output));

        outGraph.GetNodes().Add(startNode);
        outGraph.GetNodes().Add(townNode);
        outGraph.GetNodes().Add(ruinsNode);

        outGraph.GetConnections().Add(GraphConnection(1, 1, 102, 2, 201));
        outGraph.GetConnections().Add(GraphConnection(2, 1, 103, 3, 301));
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(DialogueAssetEditor);
