#include "Editor/ParticleAssetEditor.hpp"
#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"
#include "MathUtils.hpp"

ParticleAssetEditor::ParticleAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    auto &palette = m_Canvas.GetPalette();

    palette.RegisterNode("Spawn Emitter", "Emitter", "ParticleSpawnNode", "Controls particle spawn rate and burst count",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Particle Spawn";
            node->NodeType = "ParticleSpawnNode";
            node->Category = "Emitter";
            node->HeaderColor = TEColor(0.85f, 0.45f, 0.15f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "Rate", floatType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Particles", flowType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Apply Force (Gravity/Wind)", "Forces", "ParticleForceNode", "Accelerates particles by directional vector",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Apply Force";
            node->NodeType = "ParticleForceNode";
            node->Category = "Forces";
            node->HeaderColor = TEColor(0.3f, 0.6f, 0.9f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->InputPins.Add(GraphPin(0, 0, "In", flowType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Out", flowType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Color / Alpha Over Life", "Render", "ParticleColorNode", "Modulates gradient over normalized particle lifetime",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Color Over Life";
            node->NodeType = "ParticleColorNode";
            node->Category = "Render";
            node->HeaderColor = TEColor(0.8f, 0.2f, 0.5f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->InputPins.Add(GraphPin(0, 0, "In", flowType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Out", flowType, PinDirection::Output));
            return node;
        });
}

TEString ParticleAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "// TimeEngine Particle Effect Definition\n"
           "particle_system " + name + " {\n"
           "    spawn_rate: 60.0;\n"
           "    lifetime: 1.5;\n"
           "    initial_velocity: vec2(0.0, 120.0);\n"
           "    gravity: vec2(0.0, -98.0);\n"
           "    color_start: rgba(1.0, 0.6, 0.1, 1.0);\n"
           "    color_end: rgba(1.0, 0.1, 0.1, 0.0);\n"
           "    size_curve: linear(16.0, 2.0);\n"
           "}\n"
           "---EndTScript---\n";
}

void ParticleAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/PluginIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Amber / Orange background
    dl.AddRectFilled(min, max, TIMEGUI_COL32(230, 110, 25, 230), 4.0f);

    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(35, 18, 10, 255), 2.0f);

    float cx = (cMin.x + cMax.x) * 0.5f;
    float cy = (cMin.y + cMax.y) * 0.5f;

    // Particle spark / burst icon
    dl.AddCircleFilled(TEVector2(cx, cy), 3.0f, TIMEGUI_COL32(255, 200, 80, 255));
    dl.AddLine(TEVector2(cx - 5.0f, cy), TEVector2(cx + 5.0f, cy), TIMEGUI_COL32(255, 140, 40, 255), 1.5f);
    dl.AddLine(TEVector2(cx, cy - 5.0f), TEVector2(cx, cy + 5.0f), TIMEGUI_COL32(255, 140, 40, 255), 1.5f);
    */
}

void ParticleAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    TimeGUI::TextColored(TEColor(1.0f, 0.6f, 0.2f, 1.0f), "Live Particle Emitter Simulation");
    TimeGUI::Separator();

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 cursor = TimeGUI::GetCursorScreenPos();
    float previewW = size.x;
    float previewH = Max(100.0f, size.y - 30.0f);

    dl.AddRectFilled(cursor, TEVector2(cursor.x + previewW, cursor.y + previewH), TIMEGUI_COL32(18, 12, 12, 255), 4.0f);

    // Render animated particle stream
    float cx = cursor.x + previewW * 0.5f;
    float cy = cursor.y + previewH * 0.8f;
    for (int i = 0; i < 24; ++i)
    {
        float t = (float)i / 24.0f;
        float px = cx + Sin(t * 12.0f) * (t * 28.0f);
        float py = cy - t * (previewH * 0.7f);
        float radius = (1.0f - t) * 4.5f + 1.0f;
        dl.AddCircleFilled(TEVector2(px, py), radius, TIMEGUI_COL32(255, (int)(180 * (1.0f - t)), 30, (int)(255 * (1.0f - t))));
    }
}

void ParticleAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "Emitter Parameters");
    TimeGUI::Separator();

    static float spawnRate = 60.0f;
    TimeGUI::DragFloat("Spawn Rate (pts/sec)", &spawnRate, 1.0f, 1.0f, 500.0f);

    static float lifetime = 1.5f;
    TimeGUI::DragFloat("Particle Lifetime (s)", &lifetime, 0.05f, 0.1f, 10.0f);

    static TEVector2 initialVel(0.0f, 120.0f);
    TimeGUI::DragFloat2("Initial Velocity", (float *)&initialVel, 1.0f);

    static TEVector2 gravity(0.0f, -98.0f);
    TimeGUI::DragFloat2("Gravity Force", (float *)&gravity, 1.0f);
}

void ParticleAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "// TimeEngine Particle Effect Script\n"
                    "particle_system GeneratedParticles {\n"
                    "    spawn_rate: 60.0;\n"
                    "    lifetime: 1.5;\n"
                    "    initial_velocity: vec2(0.0, 120.0);\n"
                    "    gravity: vec2(0.0, -98.0);\n"
                    "    color_start: rgba(1.0, 0.6, 0.1, 1.0);\n"
                    "    color_end: rgba(1.0, 0.1, 0.1, 0.0);\n"
                    "    size_curve: linear(16.0, 2.0);\n"
                    "}\n";
    }
}

bool ParticleAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    if (outGraph.GetNodes().IsEmpty())
    {
        GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
        GraphPinType vec2Type(GraphPinKind::Float2, "Float2", TEColor(0.95f, 0.85f, 0.25f, 1.0f));
        GraphPinType particleDataType(GraphPinKind::Custom, "ParticleData", TEColor(1.0f, 0.6f, 0.2f, 1.0f));

        auto spawnNode = CreateRef<GraphNode>();
        spawnNode->ID = 1;
        spawnNode->Title = "Particle Spawn Rate";
        spawnNode->NodeType = "ParticleSpawnNode";
        spawnNode->Position = TEVector2(80.0f, 120.0f);
        spawnNode->OutputPins.Add(GraphPin(101, 1, "Rate", floatType, PinDirection::Output));

        auto simNode = CreateRef<GraphNode>();
        simNode->ID = 2;
        simNode->Title = "Particle Force Physics";
        simNode->NodeType = "ParticlePhysicsNode";
        simNode->Position = TEVector2(320.0f, 120.0f);
        simNode->InputPins.Add(GraphPin(201, 2, "Spawn In", floatType, PinDirection::Input));
        simNode->InputPins.Add(GraphPin(202, 2, "Gravity", vec2Type, PinDirection::Input));
        simNode->OutputPins.Add(GraphPin(203, 2, "Particles", particleDataType, PinDirection::Output));

        auto renderNode = CreateRef<GraphNode>();
        renderNode->ID = 3;
        renderNode->Title = "Sprite Particle Render";
        renderNode->NodeType = "ParticleRenderNode";
        renderNode->Position = TEVector2(560.0f, 120.0f);
        renderNode->InputPins.Add(GraphPin(301, 3, "Particles In", particleDataType, PinDirection::Input));

        outGraph.GetNodes().Add(spawnNode);
        outGraph.GetNodes().Add(simNode);
        outGraph.GetNodes().Add(renderNode);

        outGraph.GetConnections().Add(GraphConnection(1, 1, 101, 2, 201));
        outGraph.GetConnections().Add(GraphConnection(2, 2, 203, 3, 301));
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(ParticleAssetEditor);
