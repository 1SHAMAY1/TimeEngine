#include "Editor/MaterialAssetEditor.hpp"
#include "EditorUtils.hpp"
#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TimeGUI.hpp"
#include "MathUtils.hpp"

MaterialAssetEditor::MaterialAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    auto &palette = m_Canvas.GetPalette();

    palette.RegisterNode("Base Color / Albedo", "Inputs", "MaterialColorNode", "Base color constant or texture sample",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Base Color";
            node->NodeType = "MaterialColorNode";
            node->Category = "Inputs";
            node->HeaderColor = TEColor(0.85f, 0.35f, 0.35f, 1.0f);
            GraphPinType colorType(GraphPinKind::Custom, "Color", TEColor(0.9f, 0.4f, 0.4f, 1.0f));
            node->OutputPins.Add(GraphPin(0, 0, "Color Out", colorType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Scalar Parameter", "Parameters", "MaterialScalarNode", "Single scalar float value (Roughness/Metallic)",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Scalar Parameter";
            node->NodeType = "MaterialScalarNode";
            node->Category = "Parameters";
            node->HeaderColor = TEColor(0.3f, 0.7f, 0.4f, 1.0f);
            GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
            node->OutputPins.Add(GraphPin(0, 0, "Value", floatType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("PBR Master Output", "Output", "MaterialOutputNode", "Standard PBR material output surface",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "PBR Material Output";
            node->NodeType = "MaterialOutputNode";
            node->Category = "Output";
            node->HeaderColor = TEColor(0.6f, 0.3f, 0.85f, 1.0f);
            GraphPinType colorType(GraphPinKind::Custom, "Color", TEColor(0.9f, 0.4f, 0.4f, 1.0f));
            GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "Base Color", colorType, PinDirection::Input));
            node->InputPins.Add(GraphPin(0, 0, "Roughness", floatType, PinDirection::Input));
            node->InputPins.Add(GraphPin(0, 0, "Metallic", floatType, PinDirection::Input));
            return node;
        });
}

TEString MaterialAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "// TimeEngine PBR Material Definition\n"
           "material " + name + " {\n"
           "    shader: \"DefaultPBR\";\n"
           "    base_color: rgba(1.0, 1.0, 1.0, 1.0);\n"
           "    roughness: 0.5;\n"
           "    metallic: 0.0;\n"
           "    normal_scale: 1.0;\n"
           "\n"
           "    textures {\n"
           "        albedo: \"\";\n"
           "        normal: \"\";\n"
           "    }\n"
           "}\n"
           "---EndTScript---\n";
}

void MaterialAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "MaterialSystemPlugin/MaterialIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Violet / Cyan Gradient Sphere icon
    dl.AddRectFilled(min, max, TIMEGUI_COL32(110, 45, 180, 230), 4.0f);

    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(22, 14, 34, 255), 2.0f);

    float cx = (cMin.x + cMax.x) * 0.5f;
    float cy = (cMin.y + cMax.y) * 0.5f;

    // Shaded material sphere
    dl.AddCircleFilled(TEVector2(cx, cy), 7.0f, TIMEGUI_COL32(160, 90, 240, 255));
    dl.AddCircleFilled(TEVector2(cx - 2.5f, cy - 2.5f), 2.5f, TIMEGUI_COL32(240, 200, 255, 255));
    */
}

void MaterialAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    TimeGUI::TextColored(TEColor(0.8f, 0.5f, 1.0f, 1.0f), "Live PBR Material Preview");
    TimeGUI::Separator();

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    TEVector2 cursor = TimeGUI::GetCursorScreenPos();
    float previewW = size.x;
    float previewH = Max(100.0f, size.y - 30.0f);

    dl.AddRectFilled(cursor, TEVector2(cursor.x + previewW, cursor.y + previewH), TIMEGUI_COL32(16, 16, 20, 255), 4.0f);

    // Render 3D shaded sphere representation
    float cx = cursor.x + previewW * 0.5f;
    float cy = cursor.y + previewH * 0.5f;
    float radius = Min(previewW, previewH) * 0.35f;

    dl.AddCircleFilled(TEVector2(cx, cy), radius, TIMEGUI_COL32(140, 70, 210, 255));
    dl.AddCircleFilled(TEVector2(cx - radius * 0.3f, cy - radius * 0.3f), radius * 0.35f, TIMEGUI_COL32(230, 190, 255, 230));
    TimeGUI::Dummy(TEVector2(previewW, previewH));
}

void MaterialAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    EditorUtils::DrawSectionHeader("PBR Parameters");

    bool changed = false;
    if (TimeGUI::ColorEdit4("Base Color##MatColor", (float *)&m_BaseColor))
        changed = true;
    if (TimeGUI::SliderFloat("Roughness##MatRough", &m_Roughness, 0.0f, 1.0f, "%.2f"))
        changed = true;
    if (TimeGUI::SliderFloat("Metallic##MatMetal", &m_Metallic, 0.0f, 1.0f, "%.2f"))
        changed = true;
    if (TimeGUI::SliderFloat("Normal Scale##MatNorm", &m_NormalScale, 0.0f, 2.0f, "%.2f"))
        changed = true;

    if (changed)
    {
        TEString updatedScript;
        OnGraphToScript(m_WorkingGraph, updatedScript);
        m_CodeEditor.SetText(updatedScript);
        m_TabScripts[tab.AssetPath] = updatedScript;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void MaterialAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    TEString matName = m_MaterialName.IsEmpty() ? "GeneratedMaterial" : m_MaterialName;
    outScript = "// TimeEngine PBR Material Definition\n"
                "material " + matName + " {\n"
                "    shader: \"DefaultPBR\";\n"
                "    base_color: rgba(" + TEString::FromFloat(m_BaseColor.r) + ", " +
                TEString::FromFloat(m_BaseColor.g) + ", " +
                TEString::FromFloat(m_BaseColor.b) + ", " +
                TEString::FromFloat(m_BaseColor.a) + ");\n"
                "    roughness: " + TEString::FromFloat(m_Roughness) + ";\n"
                "    metallic: " + TEString::FromFloat(m_Metallic) + ";\n"
                "    normal_scale: " + TEString::FromFloat(m_NormalScale) + ";\n"
                "\n"
                "    textures {\n"
                "        albedo: \"\";\n"
                "        normal: \"\";\n"
                "    }\n"
                "}\n";
}

bool MaterialAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    if (outGraph.GetNodes().IsEmpty())
    {
        GraphPinType vec2Type(GraphPinKind::Float2, "Float2", TEColor(0.95f, 0.85f, 0.25f, 1.0f));
        GraphPinType colorType(GraphPinKind::Float4, "Color", TEColor(0.85f, 0.45f, 0.95f, 1.0f));
        GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
        GraphPinType vec3Type(GraphPinKind::Float3, "Float3", TEColor(0.35f, 0.75f, 0.95f, 1.0f));

        auto texNode = CreateRef<GraphNode>();
        texNode->ID = 1;
        texNode->Title = "Texture Sample (Albedo)";
        texNode->NodeType = "TextureSampleNode";
        texNode->Position = TEVector2(80.0f, 100.0f);
        texNode->InputPins.Add(GraphPin(101, 1, "UV", vec2Type, PinDirection::Input));
        texNode->OutputPins.Add(GraphPin(102, 1, "RGBA", colorType, PinDirection::Output));

        auto mathNode = CreateRef<GraphNode>();
        mathNode->ID = 2;
        mathNode->Title = "Color Multiply Tint";
        mathNode->NodeType = "MultiplyNode";
        mathNode->Position = TEVector2(320.0f, 100.0f);
        mathNode->InputPins.Add(GraphPin(201, 2, "A", colorType, PinDirection::Input));
        mathNode->InputPins.Add(GraphPin(202, 2, "B", colorType, PinDirection::Input));
        mathNode->OutputPins.Add(GraphPin(203, 2, "Out", colorType, PinDirection::Output));

        auto outNode = CreateRef<GraphNode>();
        outNode->ID = 3;
        outNode->Title = "Material Output (PBR)";
        outNode->NodeType = "MaterialOutputNode";
        outNode->Position = TEVector2(560.0f, 100.0f);
        outNode->InputPins.Add(GraphPin(301, 3, "Base Color", colorType, PinDirection::Input));
        outNode->InputPins.Add(GraphPin(302, 3, "Roughness", floatType, PinDirection::Input));
        outNode->InputPins.Add(GraphPin(303, 3, "Metallic", floatType, PinDirection::Input));
        outNode->InputPins.Add(GraphPin(304, 3, "Normal", vec3Type, PinDirection::Input));

        outGraph.GetNodes().Add(texNode);
        outGraph.GetNodes().Add(mathNode);
        outGraph.GetNodes().Add(outNode);

        outGraph.GetConnections().Add(GraphConnection(1, 1, 102, 2, 201));
        outGraph.GetConnections().Add(GraphConnection(2, 2, 203, 3, 301));
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(MaterialAssetEditor);
