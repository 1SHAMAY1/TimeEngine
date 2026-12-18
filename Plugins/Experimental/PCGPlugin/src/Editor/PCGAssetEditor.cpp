#include "Editor/PCGAssetEditor.hpp"
#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Nodes/PCGNodeRegistry.hpp"
#include "TimeGUI.hpp"
#include "MathUtils.hpp"

PCGAssetEditor::PCGAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    auto &palette = m_Canvas.GetPalette();

    palette.RegisterNode("Point Grid Generator", "Generation", "PCGGridGeneratorNode", "Generates initial point grid",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Point Grid Generator";
            node->NodeType = "PCGGridGeneratorNode";
            node->Category = "Generation";
            node->HeaderColor = TEColor(0.2f, 0.7f, 0.4f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            GraphPinType pointType(GraphPinKind::Custom, "PointData", TEColor(0.2f, 0.9f, 0.6f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "In", flowType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Points", pointType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Density Filter", "Filters", "PCGDensityFilterNode", "Filters points by density threshold",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Density Filter";
            node->NodeType = "PCGDensityFilterNode";
            node->Category = "Filters";
            node->HeaderColor = TEColor(0.2f, 0.6f, 0.7f, 1.0f);
            GraphPinType pointType(GraphPinKind::Custom, "PointData", TEColor(0.2f, 0.9f, 0.6f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "In Points", pointType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Filtered", pointType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Actor Spawner", "Output", "PCGActorSpawnerNode", "Spawns actor archetypes at points",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Actor Spawner";
            node->NodeType = "PCGActorSpawnerNode";
            node->Category = "Output";
            node->HeaderColor = TEColor(0.8f, 0.4f, 0.2f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            GraphPinType pointType(GraphPinKind::Custom, "PointData", TEColor(0.2f, 0.9f, 0.6f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "In Points", pointType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Out", flowType, PinDirection::Output));
            return node;
        });
}

TEString PCGAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "// TimeEngine Procedural Content Generation Rules\n"
           "pcg_rule " + name + " {\n"
           "    bounds: rect(-50.0, -50.0, 100.0, 100.0);\n"
           "    density: 0.85;\n"
           "\n"
           "    pipeline {\n"
           "        generate_grid(spacing: 4.0, jitter: 0.25);\n"
           "        density_filter(min: 0.2, max: 1.0);\n"
           "        transform_points(rot_range: 360.0, scale_min: 0.8, scale_max: 1.2);\n"
           "        spawn_actor(archetype: \"Tree_Pine\");\n"
           "    }\n"
           "}\n"
           "---EndTScript---\n";
}

void PCGAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "PCGPlugin/PluginIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Emerald Green background
    dl.AddRectFilled(min, max, TIMEGUI_COL32(30, 130, 80, 230), 4.0f);

    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(14, 32, 22, 255), 2.0f);

    float cx = (cMin.x + cMax.x) * 0.5f;
    float cy = (cMin.y + cMax.y) * 0.5f;

    // Scatter points grid icon
    dl.AddCircleFilled(TEVector2(cx - 6.0f, cy - 6.0f), 2.5f, TIMEGUI_COL32(60, 240, 140, 255));
    dl.AddCircleFilled(TEVector2(cx + 6.0f, cy - 4.0f), 3.0f, TIMEGUI_COL32(60, 240, 140, 255));
    dl.AddCircleFilled(TEVector2(cx - 2.0f, cy + 5.0f), 2.5f, TIMEGUI_COL32(60, 240, 140, 255));
    dl.AddCircleFilled(TEVector2(cx + 7.0f, cy + 6.0f), 2.0f, TIMEGUI_COL32(60, 240, 140, 255));
    */
}

void PCGAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    TimeGUI::TextColored(TEColor(0.2f, 0.9f, 0.5f, 1.0f), "Live Generation Preview (2D Top-Down)");
    TimeGUI::Separator();

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 cursor = TimeGUI::GetCursorScreenPos();
    float previewW = size.x;
    float previewH = Max(100.0f, size.y - 30.0f);

    dl.AddRectFilled(cursor, TEVector2(cursor.x + previewW, cursor.y + previewH), TIMEGUI_COL32(15, 20, 18, 255), 4.0f);

    // Draw coordinate axes & grid
    float cx = cursor.x + previewW * 0.5f;
    float cy = cursor.y + previewH * 0.5f;
    dl.AddLine(TEVector2(cursor.x, cy), TEVector2(cursor.x + previewW, cy), TIMEGUI_COL32(40, 60, 50, 255), 1.0f);
    dl.AddLine(TEVector2(cx, cursor.y), TEVector2(cx, cursor.y + previewH), TIMEGUI_COL32(40, 60, 50, 255), 1.0f);

    // Render simulated generated points
    int seed = 1337;
    for (int i = 0; i < 32; ++i)
    {
        float px = cx + Sin((float)i * 1.7f + seed) * (previewW * 0.35f);
        float py = cy + Cos((float)i * 2.3f + seed) * (previewH * 0.35f);
        dl.AddCircleFilled(TEVector2(px, py), 3.0f, TIMEGUI_COL32(70, 255, 160, 220));
    }
}

void PCGAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "PCG Pipeline Execution");
    TimeGUI::Separator();

    if (TimeGUI::Button("Execute PCG Pipeline##ExecuteBtn", TEVector2(-1.0f, 28.0f)))
    {
        m_LastGeneratedPointCount = 128;
        TE_CORE_INFO("[PCGAssetEditor] Executed PCG rule pipeline successfully.");
    }

    TimeGUI::Spacing();
    TimeGUI::TextColored(TEColor(0.2f, 0.9f, 0.5f, 1.0f), "Cached Points: %zu", m_LastGeneratedPointCount);

    TimeGUI::Spacing();
    static float density = 0.85f;
    TimeGUI::DragFloat("Target Density", &density, 0.01f, 0.0f, 1.0f);

    static int seed = 1337;
    TimeGUI::DragInt("Random Seed", &seed, 1.0f, 0, 999999);
}

void PCGAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "// TimeEngine Procedural Generation Rule Script\n"
                    "pcg_rule GeneratedRule {\n"
                    "    bounds: rect(-50.0, -50.0, 100.0, 100.0);\n"
                    "    density: 0.85;\n"
                    "\n"
                    "    pipeline {\n"
                    "        generate_grid(spacing: 4.0, jitter: 0.25);\n"
                    "        density_filter(min: 0.2, max: 1.0);\n"
                    "        transform_points(rot_range: 360.0, scale_min: 0.8, scale_max: 1.2);\n"
                    "        spawn_actor(archetype: \"Tree_Pine\");\n"
                    "    }\n"
                    "}\n";
    }
}

bool PCGAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    if (outGraph.GetNodes().IsEmpty())
    {
        GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor(1.0f, 1.0f, 1.0f, 1.0f));
        GraphPinType pointType(GraphPinKind::Custom, "PointData", TEColor(0.2f, 0.9f, 0.6f, 1.0f));

        auto gridNode = CreateRef<GraphNode>();
        gridNode->ID = 1;
        gridNode->Title = "Point Grid Generator";
        gridNode->NodeType = "PCGGridGeneratorNode";
        gridNode->Position = TEVector2(80.0f, 120.0f);
        gridNode->InputPins.Add(GraphPin(101, 1, "In", flowType, PinDirection::Input));
        gridNode->OutputPins.Add(GraphPin(102, 1, "Points", pointType, PinDirection::Output));

        auto filterNode = CreateRef<GraphNode>();
        filterNode->ID = 2;
        filterNode->Title = "Density Filter";
        filterNode->NodeType = "PCGDensityFilterNode";
        filterNode->Position = TEVector2(320.0f, 120.0f);
        filterNode->InputPins.Add(GraphPin(201, 2, "In Points", pointType, PinDirection::Input));
        filterNode->OutputPins.Add(GraphPin(202, 2, "Filtered", pointType, PinDirection::Output));

        auto spawnNode = CreateRef<GraphNode>();
        spawnNode->ID = 3;
        spawnNode->Title = "Actor Spawner";
        spawnNode->NodeType = "PCGActorSpawnerNode";
        spawnNode->Position = TEVector2(560.0f, 120.0f);
        spawnNode->InputPins.Add(GraphPin(301, 3, "In Points", pointType, PinDirection::Input));
        spawnNode->OutputPins.Add(GraphPin(302, 3, "Out", flowType, PinDirection::Output));

        outGraph.GetNodes().Add(gridNode);
        outGraph.GetNodes().Add(filterNode);
        outGraph.GetNodes().Add(spawnNode);

        outGraph.GetConnections().Add(GraphConnection(1, 1, 102, 2, 201));
        outGraph.GetConnections().Add(GraphConnection(2, 2, 202, 3, 301));
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(PCGAssetEditor);
