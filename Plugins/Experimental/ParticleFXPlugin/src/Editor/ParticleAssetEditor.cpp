#include "Editor/ParticleAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"

namespace
{
    static float ParseFirstFloat(const TEString &val, float fallback)
    {
        if (val.IsEmpty())
            return fallback;
        return TECast<float>(val.ToDouble());
    }

    static TEVector2 ParseVec2Call(const TEString &val, const TEVector2 &fallback)
    {
        int p0 = val.Find("(");
        int p1 = val.Find(")");
        if (p0 < 0 || p1 <= p0)
            return fallback;
        TEArray<TEString> parts = val.Mid(p0 + 1, p1 - p0 - 1).Split(',');
        if (parts.Size() < 2)
            return fallback;
        return TEVector2(TECast<float>(parts[0].Trim().ToDouble()),
                         TECast<float>(parts[1].Trim().ToDouble()));
    }

    static TEColor ParseRgbaCall(const TEString &val, const TEColor &fallback)
    {
        int p0 = val.Find("(");
        int p1 = val.Find(")");
        if (p0 < 0 || p1 <= p0)
            return fallback;
        TEArray<TEString> parts = val.Mid(p0 + 1, p1 - p0 - 1).Split(',');
        if (parts.Size() < 4)
            return fallback;
        return TEColor(TECast<float>(parts[0].Trim().ToDouble()),
                       TECast<float>(parts[1].Trim().ToDouble()),
                       TECast<float>(parts[2].Trim().ToDouble()),
                       TECast<float>(parts[3].Trim().ToDouble()));
    }
} // namespace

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
           "    size_curve: linear(12.0, 2.0);\n"
           "}\n"
           "---EndTScript---\n";
}

void ParticleAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/PluginIcon", min, max);
}

void ParticleAssetEditor::SyncFromScript(const TEString &script)
{
    if (script == m_LastSyncedScript)
        return;
    m_LastSyncedScript = script;

    TEArray<TEString> lines = script.Split('\n');
    for (const auto &raw : lines)
    {
        TEString line = raw.Trim();
        int colon = line.Find(":");
        if (colon <= 0)
            continue;
        TEString key = line.Mid(0, colon).Trim();
        TEString val = line.Mid(colon + 1).Trim();
        if (val.EndsWith(";"))
            val = val.Mid(0, val.Length() - 1).Trim();

        if (key == "spawn_rate")
            m_SpawnRate = Clamp(ParseFirstFloat(val, m_SpawnRate), 1.0f, 500.0f);
        else if (key == "lifetime")
            m_Lifetime = Clamp(ParseFirstFloat(val, m_Lifetime), 0.1f, 10.0f);
        else if (key == "initial_velocity")
            m_InitialVelocity = ParseVec2Call(val, m_InitialVelocity);
        else if (key == "gravity")
            m_Gravity = ParseVec2Call(val, m_Gravity);
        else if (key == "color_start")
            m_ColorStart = ParseRgbaCall(val, m_ColorStart);
        else if (key == "color_end")
            m_ColorEnd = ParseRgbaCall(val, m_ColorEnd);
        else if (key == "size_curve")
        {
            TEVector2 sz = ParseVec2Call(val, TEVector2(m_SizeStart, m_SizeEnd));
            m_SizeStart = Clamp(sz.x, 1.0f, 64.0f);
            m_SizeEnd = Clamp(sz.y, 0.5f, 64.0f);
        }
    }
}

void ParticleAssetEditor::WriteParamsToScript(EditorTab &tab)
{
    TEString name = tab.AssetPath.GetStem().IsEmpty() ? "ParticleSystem" : tab.AssetPath.GetStem();
    TEString newScript = TEString::Format(
        "// TimeEngine Particle Effect Definition\n"
        "particle_system %s {\n"
        "    spawn_rate: %.1f;\n"
        "    lifetime: %.2f;\n"
        "    initial_velocity: vec2(%.1f, %.1f);\n"
        "    gravity: vec2(%.1f, %.1f);\n"
        "    color_start: rgba(%.2f, %.2f, %.2f, %.2f);\n"
        "    color_end: rgba(%.2f, %.2f, %.2f, %.2f);\n"
        "    size_curve: linear(%.1f, %.1f);\n"
        "}\n",
        name.c_str(), m_SpawnRate, m_Lifetime, m_InitialVelocity.x, m_InitialVelocity.y, m_Gravity.x, m_Gravity.y,
        m_ColorStart.r, m_ColorStart.g, m_ColorStart.b, m_ColorStart.a, m_ColorEnd.r, m_ColorEnd.g, m_ColorEnd.b,
        m_ColorEnd.a, m_SizeStart, m_SizeEnd);

    m_LastSyncedScript = newScript;
    m_CodeEditor.SetText(newScript);
    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

void ParticleAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    SyncFromScript(m_CodeEditor.GetText());

    // Simulation Toolbar
    float toolbarAvailW = TimeGUI::GetContentRegionAvail().x;
    if (m_SimPlaying ? EditorUtils::WarningButton("Pause", TEVector2(54.0f, 22.0f))
                     : EditorUtils::SuccessButton("Play", TEVector2(54.0f, 22.0f)))
    {
        m_SimPlaying = !m_SimPlaying;
    }
    TimeGUI::SameLine();
    if (EditorUtils::PrimaryButton("Burst +20", TEVector2(74.0f, 22.0f)))
    {
        for (int b = 0; b < 20; ++b)
        {
            m_RngState = m_RngState * 1664525u + 1013904223u;
            float rx = TECast<float>((m_RngState & 0xFFFFu)) / 65535.0f - 0.5f;
            m_RngState = m_RngState * 1664525u + 1013904223u;
            float ry = TECast<float>((m_RngState & 0xFFFFu)) / 65535.0f - 0.5f;
            ParticleSimDot p;
            p.Pos = TEVector2(0.0f, 0.0f);
            p.Vel = TEVector2(m_InitialVelocity.x + rx * 90.0f, m_InitialVelocity.y + ry * 60.0f);
            p.Age = 0.0f;
            p.MaxAge = m_Lifetime;
            m_Particles.Add(p);
        }
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Reset", TEVector2(48.0f, 22.0f)))
        m_Particles.Clear();
    if (toolbarAvailW >= 275.0f)
        TimeGUI::SameLine();
    TimeGUI::TextDisabled("Active: %zu", m_Particles.Size());

    // Step simulation
    float dt = Clamp(TimeGUI::GetIO().DeltaTime, 0.001f, 0.05f);
    if (m_SimPlaying)
    {
        m_SpawnAccum += m_SpawnRate * dt;
        int toSpawn = TECast<int>(m_SpawnAccum);
        if (toSpawn > 0)
            m_SpawnAccum -= TECast<float>(toSpawn);
        toSpawn = Min(toSpawn, 16);
        for (int s = 0; s < toSpawn && m_Particles.Size() < 400; ++s)
        {
            m_RngState = m_RngState * 1664525u + 1013904223u;
            float rx = TECast<float>((m_RngState & 0xFFFFu)) / 65535.0f - 0.5f;
            m_RngState = m_RngState * 1664525u + 1013904223u;
            float ry = TECast<float>((m_RngState & 0xFFFFu)) / 65535.0f - 0.5f;
            ParticleSimDot p;
            p.Pos = TEVector2(rx * 12.0f, 0.0f);
            p.Vel = TEVector2(m_InitialVelocity.x + rx * 55.0f, m_InitialVelocity.y + ry * 35.0f);
            p.Age = 0.0f;
            p.MaxAge = m_Lifetime;
            m_Particles.Add(p);
        }

        for (size_t i = 0; i < m_Particles.Size();)
        {
            auto &p = m_Particles[i];
            p.Age += dt;
            if (p.Age >= p.MaxAge)
            {
                m_Particles.RemoveAt(i);
                continue;
            }
            p.Vel.x += m_Gravity.x * dt;
            p.Vel.y += m_Gravity.y * dt;
            p.Pos.x += p.Vel.x * dt;
            p.Pos.y += p.Vel.y * dt;
            ++i;
        }
    }

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float previewW = Max(120.0f, avail.x);
    float previewH = Max(120.0f, Max(size.y - 38.0f, avail.y));
    TEVector2 cursor = TimeGUI::GetCursorScreenPos();
    TEVector2 boxMax(cursor.x + previewW, cursor.y + previewH);

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(cursor, boxMax, TIMEGUI_COL32(14, 16, 22, 255), 4.0f);
    dl.AddRect(cursor, boxMax, TIMEGUI_COL32(55, 65, 85, 255), 4.0f);
    dl.PushClipRect(cursor, boxMax, true);

    TEVector2 emitterOrigin(cursor.x + previewW * 0.5f, cursor.y + previewH * 0.80f);
    dl.AddCircle(emitterOrigin, 5.0f, TIMEGUI_COL32(255, 180, 60, 180), 12, 1.5f);

    for (const auto &p : m_Particles)
    {
        float t = Clamp(p.Age / Max(0.01f, p.MaxAge), 0.0f, 1.0f);
        float r = m_ColorStart.r + (m_ColorEnd.r - m_ColorStart.r) * t;
        float g = m_ColorStart.g + (m_ColorEnd.g - m_ColorStart.g) * t;
        float b = m_ColorStart.b + (m_ColorEnd.b - m_ColorStart.b) * t;
        float a = m_ColorStart.a + (m_ColorEnd.a - m_ColorStart.a) * t;
        float rad = Max(1.0f, (m_SizeStart + (m_SizeEnd - m_SizeStart) * t) * 0.5f);

        // Y-up simulation mapped onto Y-down screen space
        TEVector2 sp(emitterOrigin.x + p.Pos.x, emitterOrigin.y - p.Pos.y);
        unsigned int col = TIMEGUI_COL32(static_cast<uint8_t>(Clamp(r, 0.0f, 1.0f) * 255.0f),
                                         static_cast<uint8_t>(Clamp(g, 0.0f, 1.0f) * 255.0f),
                                         static_cast<uint8_t>(Clamp(b, 0.0f, 1.0f) * 255.0f),
                                         static_cast<uint8_t>(Clamp(a, 0.0f, 1.0f) * 255.0f));
        dl.AddCircleFilled(sp, rad, col);
    }

    dl.PopClipRect();
    TimeGUI::Dummy(TEVector2(previewW, previewH));
}

void ParticleAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    SyncFromScript(m_CodeEditor.GetText());

    EditorUtils::DrawSectionHeader("Emitter Parameters");
    const float labelW = Clamp(TimeGUI::GetContentRegionAvail().x * 0.36f, 84.0f, 110.0f);
    const float fieldX = TimeGUI::GetCursorPosX() + labelW;
    const float fieldW = Max(100.0f, TimeGUI::GetContentRegionAvail().x - labelW - 10.0f);
    bool changed = false;

    TimeGUI::Text("Spawn Rate");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat("##SpawnRate", &m_SpawnRate, 1.0f, 1.0f, 500.0f, "%.1f /s"))
        changed = true;

    TimeGUI::Text("Lifetime");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat("##Lifetime", &m_Lifetime, 0.05f, 0.1f, 10.0f, "%.2f s"))
        changed = true;

    TimeGUI::Text("Initial Velocity");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat2("##InitialVel", &m_InitialVelocity.x, 1.0f))
        changed = true;

    TimeGUI::Text("Gravity");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat2("##Gravity", &m_Gravity.x, 1.0f))
        changed = true;

    EditorUtils::DrawSectionHeader("Color & Size Over Life");

    TimeGUI::Text("Color Start");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    TEVector4 cs(m_ColorStart.r, m_ColorStart.g, m_ColorStart.b, m_ColorStart.a);
    if (TimeGUI::ColorEdit4("##ColorStart", &cs.x))
    {
        m_ColorStart = TEColor(cs.x, cs.y, cs.z, cs.w);
        changed = true;
    }

    TimeGUI::Text("Color End");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    TEVector4 ce(m_ColorEnd.r, m_ColorEnd.g, m_ColorEnd.b, m_ColorEnd.a);
    if (TimeGUI::ColorEdit4("##ColorEnd", &ce.x))
    {
        m_ColorEnd = TEColor(ce.x, ce.y, ce.z, ce.w);
        changed = true;
    }

    TimeGUI::Text("Size Start");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat("##SizeStart", &m_SizeStart, 0.5f, 1.0f, 64.0f, "%.1f px"))
        changed = true;

    TimeGUI::Text("Size End");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::DragFloat("##SizeEnd", &m_SizeEnd, 0.5f, 0.5f, 64.0f, "%.1f px"))
        changed = true;

    if (changed)
        WriteParamsToScript(tab);
}

void ParticleAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    (void)graph;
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
                    "    size_curve: linear(12.0, 2.0);\n"
                    "}\n";
    }
}

bool ParticleAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    (void)outError;
    SyncFromScript(inScript);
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
