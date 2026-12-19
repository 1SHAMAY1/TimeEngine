#include "Editor/MaterialAssetEditor.hpp"
#include "EditorUtils.hpp"
#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Reflection/TEReflection.hpp"
#include "TimeGUI.hpp"
#include "MathUtils.hpp"

// Compile-time Shader / Material Intrinsics exposed via TE_FUNCTION (zero per-pixel CPU overhead)
static float Material_Lerp(float a, float b, float t) { return a + (b - a) * t; }
static float Material_Clamp(float x, float lo, float hi) { return Max(lo, Min(hi, x)); }
static float Material_Saturate(float x) { return Max(0.0f, Min(1.0f, x)); }
static float Material_Step(float edge, float x) { return x < edge ? 0.0f : 1.0f; }
static float Material_SmoothStep(float e0, float e1, float x)
{
    float t = Material_Saturate((x - e0) / Max(0.0001f, e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
static float Material_Fresnel(float ndotv, float power) { return Pow(Material_Saturate(1.0f - ndotv), Max(0.1f, power)); }
static float Material_SampleTexture(TEString tex, float u, float v) { (void)tex; (void)u; (void)v; return 1.0f; }
static float Material_SampleNormalMap(TEString tex, float u, float v, float strength) { (void)tex; (void)u; (void)v; return strength; }
static float Material_SampleSubUV(TEString tex, float u, float v, float cols, float rows, float frame) { (void)tex; (void)u; (void)v; (void)cols; (void)rows; return frame; }
static float Material_FBM(float u, float v, float octaves, float scale) { (void)u; (void)v; (void)octaves; return scale; }
static float Material_SpriteOutline(TEString tex, float u, float v, float thicknessPx) { (void)tex; (void)u; (void)v; return thicknessPx; }
static float Material_Dissolve(float noiseVal, float threshold, float edgeWidth) { return Material_Step(threshold - edgeWidth, noiseVal); }
static float Material_SurfaceSlab(float roughness, float metallic, float opacity) { (void)roughness; (void)metallic; return opacity; }

TE_FUNCTION("Material.Lerp", &Material_Lerp);
TE_FUNCTION("Material.Clamp", &Material_Clamp);
TE_FUNCTION("Material.Saturate", &Material_Saturate);
TE_FUNCTION("Material.Step", &Material_Step);
TE_FUNCTION("Material.SmoothStep", &Material_SmoothStep);
TE_FUNCTION("Material.Fresnel", &Material_Fresnel);
TE_FUNCTION("Material.SampleTexture", &Material_SampleTexture);
TE_FUNCTION("Material.SampleNormalMap", &Material_SampleNormalMap);
TE_FUNCTION("Material.SampleSubUV", &Material_SampleSubUV);
TE_FUNCTION("Material.FBM", &Material_FBM);
TE_FUNCTION("Material.SpriteOutline", &Material_SpriteOutline);
TE_FUNCTION("Material.Dissolve", &Material_Dissolve);
TE_FUNCTION("Material.SurfaceSlab", &Material_SurfaceSlab);

MaterialAssetEditor::MaterialAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    PopulateDefaultParams();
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
           "// TimeEngine AAA 2D & PBR Material Definition\n"
           "material " + name + " {\n"
           "    shader: \"DefaultPBR\";\n"
           "    base_color: rgba(0.35, 0.72, 1.00, 1.00);\n"
           "    roughness: 0.35;\n"
           "    metallic: 0.25;\n"
           "    normal_scale: 1.00;\n"
           "    emissive: rgba(0.00, 0.00, 0.00, 1.00);\n"
           "}\n"
           "---EndTScript---\n";
}

void MaterialAssetEditor::PopulateDefaultParams()
{
    // Base PBR parameters (base_color, roughness, metallic, normal_scale, emissive, textures)
    // are edited directly in TScript. m_Params holds only custom user-exported parameters.
    m_Params.Clear();
}

float MaterialAssetEditor::GetScalarParam(const TEString &name, float fallback) const
{
    for (const auto &p : m_Params)
        if (p.Name == name && p.Type == EMaterialParamType::Scalar) return p.ScalarValue;
    return fallback;
}

TEColor MaterialAssetEditor::GetColorParam(const TEString &name, const TEColor &fallback) const
{
    for (const auto &p : m_Params)
        if (p.Name == name && p.Type == EMaterialParamType::Color) return p.ColorValue;
    return fallback;
}

TEString MaterialAssetEditor::GetTextureParam(const TEString &name) const
{
    for (const auto &p : m_Params)
        if (p.Name == name && p.Type == EMaterialParamType::Texture) return p.TexturePath;
    return "";
}

void MaterialAssetEditor::SetScalarParam(const TEString &name, float val)
{
    for (auto &p : m_Params)
        if (p.Name == name && p.Type == EMaterialParamType::Scalar) { p.ScalarValue = val; return; }
    MaterialExportParam p; p.Name = name; p.Type = EMaterialParamType::Scalar; p.ScalarValue = val; m_Params.Add(p);
}

void MaterialAssetEditor::SetColorParam(const TEString &name, const TEColor &val)
{
    for (auto &p : m_Params)
        if (p.Name == name && p.Type == EMaterialParamType::Color) { p.ColorValue = val; return; }
    MaterialExportParam p; p.Name = name; p.Type = EMaterialParamType::Color; p.ColorValue = val; m_Params.Add(p);
}

void MaterialAssetEditor::SetTextureParam(const TEString &name, const TEString &path)
{
    for (auto &p : m_Params)
        if (p.Name == name && p.Type == EMaterialParamType::Texture) { p.TexturePath = path; return; }
    MaterialExportParam p; p.Name = name; p.Type = EMaterialParamType::Texture; p.TexturePath = path; m_Params.Add(p);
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
    (void)size;
    EditorUtils::DrawSectionHeader("Live PBR Material Preview");

    TimeGUI::Checkbox("Light##MatLight", &m_LightTester);
    TimeGUI::SameLine();
    TimeGUI::SetNextItemWidth(70.0f);
    const char *qualities[] = {"Low (Potato)", "Medium", "High"};
    if (TimeGUI::BeginCombo("##MatQual", qualities[m_QualityTier]))
    {
        for (int q = 0; q < 3; ++q)
            if (TimeGUI::Selectable(qualities[q], m_QualityTier == q)) m_QualityTier = q;
        TimeGUI::EndCombo();
    }
    if (m_LightTester)
    {
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(75.0f);
        TimeGUI::SliderFloat("##MatLightInt", &m_LightIntensity, 0.2f, 3.0f, "%.1fx");
    }

    TEVector2 canvasAvail = TimeGUI::GetContentRegionAvail();
    float previewW = Max(80.0f, canvasAvail.x);
    float previewH = Max(110.0f, canvasAvail.y - 4.0f);
    TEVector2 pMin = TimeGUI::GetCursorScreenPos();
    TEVector2 pMax(pMin.x + previewW, pMin.y + previewH);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    // Checkerboard background for alpha/emissive visibility
    dl.AddRectFilled(pMin, pMax, TIMEGUI_COL32(20, 22, 26, 255), 4.0f);
    float tile = 16.0f;
    for (float y = pMin.y; y < pMax.y; y += tile)
    {
        for (float x = pMin.x; x < pMax.x; x += tile)
        {
            int c = ((int)((x - pMin.x) / tile) + (int)((y - pMin.y) / tile)) % 2;
            if (c == 0)
            {
                dl.AddRectFilled(TEVector2(x, y), TEVector2(Min(x + tile, pMax.x), Min(y + tile, pMax.y)),
                                 TIMEGUI_COL32(30, 32, 38, 255));
            }
        }
    }

    // Parameter-driven PBR shaded sphere preview
    TEColor base = m_BaseColor;
    TEColor emissive = m_EmissiveColor;
    float roughness = Max(0.04f, Min(1.0f, m_Roughness));
    float metallic = Max(0.0f, Min(1.0f, m_Metallic));
    float lightMul = m_LightTester ? m_LightIntensity : 0.45f;

    float cx = pMin.x + previewW * 0.5f;
    float cy = pMin.y + previewH * 0.5f;
    float radius = Min(previewW, previewH) * 0.36f;

    // Ambient + diffuse base sphere
    float diffScale = (1.0f - metallic * 0.55f) * Min(1.4f, 0.45f + 0.55f * lightMul);
    TEVector4 litBase(
        Min(1.0f, base.r * diffScale + emissive.r),
        Min(1.0f, base.g * diffScale + emissive.g),
        Min(1.0f, base.b * diffScale + emissive.b),
        base.a);
    dl.AddCircleFilled(TEVector2(cx, cy), radius, TimeGUI::ColorConvertFloat4ToU32(litBase));

    // Specular / Fresnel highlight driven by Roughness + Metallic + Quality Tier
    float specRadius = radius * (0.12f + roughness * 0.45f);
    float specAlpha = (1.0f - roughness * 0.75f) * (0.4f + metallic * 0.6f) * Min(1.0f, lightMul);
    TEVector4 specCol(
        Material_Lerp(1.0f, base.r, metallic),
        Material_Lerp(1.0f, base.g, metallic),
        Material_Lerp(1.0f, base.b, metallic),
        Max(0.05f, Min(0.95f, specAlpha)));
    TEVector2 lightOffset(-radius * 0.32f * Cos(m_LightAngle), -radius * 0.32f * Sin(m_LightAngle));
    dl.AddCircleFilled(TEVector2(cx + lightOffset.x, cy + lightOffset.y), specRadius,
                       TimeGUI::ColorConvertFloat4ToU32(specCol));

    if (m_QualityTier >= 1)
    {
        float rimAlpha = (0.15f + metallic * 0.45f) * Min(1.0f, lightMul);
        dl.AddCircle(TEVector2(cx, cy), radius,
                     TimeGUI::ColorConvertFloat4ToU32(TEVector4(specCol.x, specCol.y, specCol.z, rimAlpha)),
                     0, 2.0f);
    }

    TimeGUI::Dummy(TEVector2(previewW, previewH));
}

void MaterialAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    EditorUtils::DrawSectionHeader("Material Parameters");
    TimeGUI::SameLine();
    EditorUtils::DrawHelpMarker("Export Scalar, Vector, Color, or Texture parameters and bind them in TScript.");

    bool changed = false;

    // Add parameter row
    TimeGUI::SetNextItemWidth(105.0f);
    TimeGUI::InputText("##NewMatParamName", m_NewParamName);
    TimeGUI::SameLine();
    const char *pTypes[] = {"Scalar", "Vector", "Color", "Texture"};
    TimeGUI::SetNextItemWidth(76.0f);
    if (TimeGUI::BeginCombo("##NewMatParamType", pTypes[m_NewParamTypeIdx]))
    {
        for (int t = 0; t < 4; ++t)
            if (TimeGUI::Selectable(pTypes[t], m_NewParamTypeIdx == t)) m_NewParamTypeIdx = t;
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::InvisibleButton("##AddMatParamBtn", TEVector2(22.0f, 22.0f)))
    {
        if (!m_NewParamName.IsEmpty())
        {
            MaterialExportParam np;
            np.Name = m_NewParamName;
            np.Type = (EMaterialParamType)m_NewParamTypeIdx;
            if (np.Type == EMaterialParamType::Scalar) np.ScalarValue = 1.0f;
            m_Params.Add(np);
            changed = true;
        }
    }
    {
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 rMin = TimeGUI::GetItemRectMin();
        TEVector2 rMax = TimeGUI::GetItemRectMax();
        TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                    TEVector2(center.x + 6.0f, center.y + 6.0f), TIMEGUI_COL32(90, 220, 140, 255));
    }

    TimeGUI::Separator();

    int removeIdx = -1;
    for (size_t i = 0; i < m_Params.Num(); ++i)
    {
        auto &p = m_Params[i];
        TimeGUI::PushID((int)i + 500);

        TimeGUI::SetNextItemWidth(92.0f);
        if (TimeGUI::InputText("##PName", p.Name))
            changed = true;
        TimeGUI::SameLine();

        if (p.Type == EMaterialParamType::Scalar)
        {
            TimeGUI::SetNextItemWidth(-32.0f);
            if (TimeGUI::DragFloat("##PScalar", &p.ScalarValue, 0.01f, 0.0f, 10.0f, "%.2f"))
                changed = true;
        }
        else if (p.Type == EMaterialParamType::Vector)
        {
            TimeGUI::SetNextItemWidth(-32.0f);
            if (TimeGUI::DragFloat4("##PVec", &p.VectorValue.x, 0.01f, -100.0f, 100.0f, "%.2f"))
                changed = true;
        }
        else if (p.Type == EMaterialParamType::Color)
        {
            TimeGUI::SetNextItemWidth(-32.0f);
            if (TimeGUI::ColorEdit4("##PCol", (float *)&p.ColorValue))
                changed = true;
        }
        else // Texture
        {
            TimeGUI::SetNextItemWidth(-86.0f);
            if (TimeGUI::InputText("##PTex", p.TexturePath))
                changed = true;
            TimeGUI::SameLine();
            if (TimeGUI::SmallButton("...##PBrowse"))
            {
                TEString assetPath = tab.AssetPath;
                TEString paramName = p.Name;
                EditorUtils::OpenFileBrowser("Select Texture", "Select", "", ".png", false,
                    [this, assetPath, paramName](const TEString &selectedPath)
                    {
                        SetTextureParam(paramName, selectedPath);
                        TEString updated;
                        OnGraphToScript(m_WorkingGraph, updated);
                        m_CodeEditor.SetText(updated);
                        m_TabScripts[assetPath] = updated;
                        AssetEditorRegistry::MarkAssetDirty(assetPath, true);
                    });
            }
        }

        TimeGUI::SameLine();
        if (TimeGUI::InvisibleButton("##PDel", TEVector2(20.0f, 20.0f)))
            removeIdx = (int)i;
        {
            TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                        TEVector2(center.x + 6.0f, center.y + 6.0f), TIMEGUI_COL32(235, 95, 95, 255));
        }

        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
    {
        m_Params.RemoveAt((size_t)removeIdx);
        changed = true;
    }

    EditorUtils::DrawFileBrowserModal();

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
    (void)graph;
    TEString matName = m_MaterialName.IsEmpty() ? "GeneratedMaterial" : m_MaterialName;

    outScript = "// TimeEngine AAA 2D & PBR Material Definition\n"
                "material " + matName + " {\n"
                "    shader: \"" + m_ShaderModel + "\";\n"
                "    base_color: rgba(" + TEString::FromFloat(m_BaseColor.r) + ", " +
                TEString::FromFloat(m_BaseColor.g) + ", " +
                TEString::FromFloat(m_BaseColor.b) + ", " +
                TEString::FromFloat(m_BaseColor.a) + ");\n"
                "    roughness: " + TEString::FromFloat(m_Roughness) + ";\n"
                "    metallic: " + TEString::FromFloat(m_Metallic) + ";\n"
                "    normal_scale: " + TEString::FromFloat(m_NormalScale) + ";\n"
                "    emissive: rgba(" + TEString::FromFloat(m_EmissiveColor.r) + ", " +
                TEString::FromFloat(m_EmissiveColor.g) + ", " +
                TEString::FromFloat(m_EmissiveColor.b) + ", " +
                TEString::FromFloat(m_EmissiveColor.a) + ");\n";

    if (!m_Params.IsEmpty())
    {
        outScript += "\n    params {\n";
        for (const auto &p : m_Params)
        {
            if (p.Type == EMaterialParamType::Scalar)
                outScript += "        scalar " + p.Name + ": " + TEString::FromFloat(p.ScalarValue) + ";\n";
            else if (p.Type == EMaterialParamType::Vector)
                outScript += "        vec4 " + p.Name + ": vec4(" + TEString::FromFloat(p.VectorValue.x) + ", " +
                             TEString::FromFloat(p.VectorValue.y) + ", " + TEString::FromFloat(p.VectorValue.z) + ", " +
                             TEString::FromFloat(p.VectorValue.w) + ");\n";
            else if (p.Type == EMaterialParamType::Color)
                outScript += "        color " + p.Name + ": rgba(" + TEString::FromFloat(p.ColorValue.r) + ", " +
                             TEString::FromFloat(p.ColorValue.g) + ", " + TEString::FromFloat(p.ColorValue.b) + ", " +
                             TEString::FromFloat(p.ColorValue.a) + ");\n";
            else if (p.Type == EMaterialParamType::Texture)
                outScript += "        texture " + p.Name + ": \"" + p.TexturePath + "\";\n";
        }
        outScript += "    }\n";
    }

    outScript += "}\n";
}

bool MaterialAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    (void)outGraph;
    // Validate brace balance and material block
    int braceDepth = 0;
    for (size_t i = 0; i < inScript.Length(); ++i)
    {
        if (inScript[i] == '{') ++braceDepth;
        else if (inScript[i] == '}') --braceDepth;
        if (braceDepth < 0)
        {
            outError = "Syntax error: unexpected closing '}'";
            return false;
        }
    }
    if (braceDepth != 0)
    {
        outError = "Syntax error: unclosed '{' block";
        return false;
    }
    if (!inScript.IsEmpty() && !inScript.Contains("material "))
    {
        outError = "Missing 'material <Name> { ... }' declaration";
        return false;
    }

    auto extractScalar = [&](const TEString &key, float fallback) -> float
    {
        int idx = inScript.Find(key);
        if (idx == -1) return fallback;
        int start = idx + (int)key.Length();
        int end = start;
        while (end < (int)inScript.Length() && inScript[(size_t)end] != ';' && inScript[(size_t)end] != '\n')
            ++end;
        TEString raw = inScript.Mid((size_t)start, (size_t)(end - start)).Trim();
        char *endPtr = nullptr;
        float val = strtof(raw.c_str(), &endPtr);
        return (endPtr && endPtr != raw.c_str()) ? val : fallback;
    };

    auto extractRgba = [&](const TEString &key, const TEColor &fallback) -> TEColor
    {
        int idx = inScript.Find(key);
        if (idx == -1) return fallback;
        int lp = inScript.Find("(", (size_t)idx);
        int rp = inScript.Find(")", (size_t)(lp != -1 ? lp : idx));
        if (lp == -1 || rp == -1 || rp <= lp) return fallback;
        TEArray<TEString> parts = inScript.Mid((size_t)lp + 1, (size_t)(rp - lp - 1)).Split(',');
        if (parts.Num() < 3) return fallback;
        float r = strtof(parts[0].Trim().c_str(), nullptr);
        float g = strtof(parts[1].Trim().c_str(), nullptr);
        float b = strtof(parts[2].Trim().c_str(), nullptr);
        float a = (parts.Num() >= 4) ? strtof(parts[3].Trim().c_str(), nullptr) : 1.0f;
        return TEColor(r, g, b, a);
    };

    auto extractQuoted = [&](const TEString &key, const TEString &fallback) -> TEString
    {
        int idx = inScript.Find(key);
        if (idx == -1) return fallback;
        int q1 = inScript.Find("\"", (size_t)idx);
        int q2 = (q1 != -1) ? inScript.Find("\"", (size_t)(q1 + 1)) : -1;
        if (q1 == -1 || q2 == -1 || q2 <= q1) return fallback;
        return inScript.Mid((size_t)q1 + 1, (size_t)(q2 - q1 - 1));
    };

    m_BaseColor = extractRgba("base_color:", TEColor(0.35f, 0.72f, 1.0f, 1.0f));
    m_EmissiveColor = extractRgba("emissive:", TEColor(0.0f, 0.0f, 0.0f, 1.0f));
    m_Roughness = extractScalar("roughness:", 0.35f);
    m_Metallic = extractScalar("metallic:", 0.25f);
    m_NormalScale = extractScalar("normal_scale:", 1.0f);
    m_ShaderModel = extractQuoted("shader:", "DefaultPBR");

    return true;
}

TE_REGISTER_ASSET_EDITOR(MaterialAssetEditor);
