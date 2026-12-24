#include "PreRequisites.h"
#include "MaterialAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "MaterialLibrary.hpp"
#include "MaterialSerializer.hpp"
#include "TimeGUI.hpp"

MaterialAssetEditor::MaterialAssetEditor()
{
    m_ActiveMaterial = CreateRef<Material>(nullptr);
    m_ActiveMaterial->SetName("NewMaterial");
    m_ActiveMaterial->SetColor(TEColor(0.35f, 0.72f, 1.0f, 1.0f));
    m_ActiveMaterial->SetFloat("Roughness", 0.35f);
    m_ActiveMaterial->SetFloat("Metallic", 0.25f);
    m_ActiveMaterial->SetFloat("NormalScale", 1.0f);
}

TEString MaterialAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "Material: " + name +
           "\n"
           "Domain: Surface2D\n"
           "EvalMode: Auto\n"
           "BlendMode: AlphaBlend\n"
           "CullMode: None\n"
           "DepthTest: false\n"
           "DepthWrite: false\n"
           "BaseColor: 0.35 0.72 1.00 1.00\n"
           "Param: Roughness|float|0.35\n"
           "Param: Metallic|float|0.25\n"
           "Param: NormalScale|float|1.00\n"
           "---TSCRIPT---\n"
           "// Optional reactive material script (zero overhead if omitted)\n"
           "on_ready() {\n"
           "}\n";
}

void MaterialAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max);
}

void MaterialAssetEditor::EnsureMaterialLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        m_LoadedPath = tab.AssetPath;
        auto mat = CreateRef<Material>(nullptr);
        if (mat->LoadFromFile(tab.AssetPath))
            m_ActiveMaterial = mat;
    }
}

void MaterialAssetEditor::OnDrawToolbar(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureMaterialLoaded(tab);

    const char *qualityItems[] = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    TimeGUI::SetNextItemWidth(120.0f);
    if (TimeGUI::Combo("##MatQuality", &m_QualityTierIdx, qualityItems, 5))
    {
        MaterialLibrary::SetQualityLevel(static_cast<EMaterialQualityLevel>(m_QualityTierIdx));
    }

    TimeGUI::SameLine();
    const char *shapeItems[] = {"Quad", "Circle", "Rounded Box"};
    TimeGUI::SetNextItemWidth(110.0f);
    TimeGUI::Combo("##MatShape", &m_ShapeType, shapeItems, 3);

    TimeGUI::SameLine();
    TimeGUI::Checkbox("Light Tester", &m_LightTester);
}

void MaterialAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureMaterialLoaded(tab);
    if (!m_ActiveMaterial)
        return;

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = avail.y > 64.0f ? avail.y : 220.0f;

    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    // Dark studio checkerboard background
    dl.AddRectFilled(pos, TEVector2(pos.x + w, pos.y + h),
                     TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.11f, 0.12f, 0.14f, 1.0f)), 4.0f);

    TEVector2 center(pos.x + w * 0.5f, pos.y + h * 0.5f);
    float32 radius = (w < h ? w : h) * 0.34f * m_PreviewZoom;

    auto base = m_ActiveMaterial->GetColor().GetValue();
    uint32 fillCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(base.r, base.g, base.b, base.a));
    uint32 borderCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.85f, 0.9f, 1.0f, 0.35f));

    if (m_ShapeType == 0)
    {
        dl.AddRectFilled(TEVector2(center.x - radius, center.y - radius),
                         TEVector2(center.x + radius, center.y + radius), fillCol, 0.0f);
        dl.AddRect(TEVector2(center.x - radius, center.y - radius), TEVector2(center.x + radius, center.y + radius),
                   borderCol, 0.0f, 1.5f);
    }
    else if (m_ShapeType == 1)
    {
        dl.AddCircleFilled(center, radius, fillCol, 48);
        dl.AddCircle(center, radius, borderCol, 48, 1.5f);
    }
    else
    {
        dl.AddRectFilled(TEVector2(center.x - radius, center.y - radius),
                         TEVector2(center.x + radius, center.y + radius), fillCol, 16.0f);
        dl.AddRect(TEVector2(center.x - radius, center.y - radius), TEVector2(center.x + radius, center.y + radius),
                   borderCol, 16.0f, 1.5f);
    }

    // Simulated Light Tester specular highlight
    if (m_LightTester)
    {
        float32 roughness = m_ActiveMaterial->GetFloat("Roughness", 0.35f);
        float32 specAlpha = (1.0f - roughness) * 0.55f * m_LightIntensity;
        if (specAlpha > 0.85f)
            specAlpha = 0.85f;
        if (specAlpha < 0.05f)
            specAlpha = 0.05f;
        TEVector2 lightOffset(cosf(m_LightAngle) * radius * 0.38f, -sinf(m_LightAngle) * radius * 0.38f);
        dl.AddCircleFilled(TEVector2(center.x + lightOffset.x, center.y + lightOffset.y),
                           radius * (0.18f + roughness * 0.25f),
                           TimeGUI::ColorConvertFloat4ToU32(TEVector4(1.0f, 1.0f, 1.0f, specAlpha)), 24);
    }

    TimeGUI::Dummy(TEVector2(w, h));
}

void MaterialAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    DrawVariableContainer(tab, state);
    TimeGUI::Separator();
    if (TimeGUI::CollapsingHeader("Material Properties"))
    {
        OnDrawInspector(tab, state);
    }
}

bool MaterialAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    EnsureMaterialLoaded(tab);
    TEString name = tab.AssetPath.GetStem();
    TEString content;
    content += "Material: " + name + "\n";
    content += "Domain: Surface2D\n";
    content += "EvalMode: Auto\n";
    content += "BlendMode: AlphaBlend\n";
    content += "CullMode: None\n";
    content += "DepthTest: false\n";
    content += "DepthWrite: false\n";
    if (m_ActiveMaterial)
    {
        auto c = m_ActiveMaterial->GetColor().GetValue();
        content += "BaseColor: " + TEString::FromFloat(c.r) + " " + TEString::FromFloat(c.g) + " " +
                   TEString::FromFloat(c.b) + " " + TEString::FromFloat(c.a) + "\n";
        for (const auto &p : m_ActiveMaterial->GetParams())
        {
            if (p.Type == EMaterialParamType::Float)
                content += "Param: " + p.Name + "|float|" + TEString::FromFloat(p.FloatVal) + "\n";
            else if (p.Type == EMaterialParamType::Int)
                content += "Param: " + p.Name + "|int|" + TEString::FromInt(p.IntVal) + "\n";
            else if (p.Type == EMaterialParamType::Bool)
                content += "Param: " + p.Name + "|bool|" + (p.BoolVal ? "true" : "false") + "\n";
            else if (p.Type == EMaterialParamType::Color)
            {
                auto pc = p.ColorVal.GetValue();
                content += "Param: " + p.Name + "|color|" + TEString::FromFloat(pc.r) + " " +
                           TEString::FromFloat(pc.g) + " " + TEString::FromFloat(pc.b) + " " +
                           TEString::FromFloat(pc.a) + "\n";
            }
        }
    }
    content += "---TSCRIPT---\n";
    content += source;
    return TEFileSystem::WriteAllText(tab.AssetPath, content);
}

void MaterialAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureMaterialLoaded(tab);
    if (!m_ActiveMaterial)
        return;

    TimeGUI::Text("Material Properties");
    TimeGUI::Separator();

    auto colVal = m_ActiveMaterial->GetColor().GetValue();
    float32 colArr[4] = {colVal.r, colVal.g, colVal.b, colVal.a};
    if (TimeGUI::ColorEdit4("Base Color", colArr))
    {
        m_ActiveMaterial->SetColor(TEColor(colArr[0], colArr[1], colArr[2], colArr[3]));
    }

    if (m_LightTester)
    {
        TimeGUI::SliderFloat("Light Intensity", &m_LightIntensity, 0.1f, 3.0f);
        TimeGUI::SliderFloat("Light Angle", &m_LightAngle, 0.0f, 6.28f);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Parameter Table");

    auto &params = m_ActiveMaterial->GetParams();
    for (size_t i = 0; i < params.Num(); ++i)
    {
        auto &p = params[i];
        TimeGUI::PushID(static_cast<int32>(i));
        if (p.Type == EMaterialParamType::Float)
        {
            TimeGUI::DragFloat(p.Name.c_str(), &p.FloatVal, 0.01f);
        }
        else if (p.Type == EMaterialParamType::Int)
        {
            TimeGUI::DragInt(p.Name.c_str(), &p.IntVal);
        }
        else if (p.Type == EMaterialParamType::Bool)
        {
            TimeGUI::Checkbox(p.Name.c_str(), &p.BoolVal);
        }
        else if (p.Type == EMaterialParamType::Color)
        {
            auto c = p.ColorVal.GetValue();
            float32 arr[4] = {c.r, c.g, c.b, c.a};
            if (TimeGUI::ColorEdit4(p.Name.c_str(), arr))
            {
                p.ColorVal = TEColor(arr[0], arr[1], arr[2], arr[3]);
            }
        }
        TimeGUI::PopID();
    }

    TimeGUI::Separator();
    const char *paramTypes[] = {"Float", "Int", "Bool", "Color"};
    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::Combo("##NewParamType", &m_NewParamTypeIdx, paramTypes, 4);
    TimeGUI::SameLine();
    if (TimeGUI::Button("+ Add Param"))
    {
        TEString pname = "Param_" + TEString::FromInt(static_cast<int32>(params.Num() + 1));
        if (m_NewParamTypeIdx == 0)
            m_ActiveMaterial->SetFloat(pname, 1.0f);
        else if (m_NewParamTypeIdx == 1)
            m_ActiveMaterial->SetInt(pname, 0);
        else if (m_NewParamTypeIdx == 2)
            m_ActiveMaterial->SetBool(pname, true);
        else
            m_ActiveMaterial->SetColorParam(pname, TEColor::White());
    }

    TimeGUI::Separator();
    TimeGUI::Text("Modules");
    const auto &mods = m_ActiveMaterial->GetModulePaths();
    for (size_t i = 0; i < mods.Num(); ++i)
    {
        TimeGUI::PushID(1000 + static_cast<int32>(i));
        TimeGUI::Text(mods[i].c_str());
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
        {
            m_ActiveMaterial->RemoveModule(i);
            TimeGUI::PopID();
            break;
        }
        TimeGUI::PopID();
    }

    TimeGUI::Separator();
    TimeGUI::Text("Parameter Collections");
    const auto &cols = m_ActiveMaterial->GetCollectionPaths();
    for (size_t i = 0; i < cols.Num(); ++i)
    {
        TimeGUI::Text(cols[i].c_str());
    }
}

TEString MaterialModuleAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "MaterialModule: " + name +
           "\n"
           "Category: Custom\n"
           "Param: Intensity|float|1.0\n"
           "---TSCRIPT---\n"
           "// Reusable MaterialModule TScript\n"
           "on_ready() {\n"
           "}\n";
}

void MaterialModuleAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Material Module");
    const char *categories[] = {"Custom", "Color", "UV", "Lighting", "Noise", "PostProcess"};
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::Combo("Category", &m_CategoryIdx, categories, 6);
    TimeGUI::Separator();
    DrawVariableContainer(tab, state);
}

void MaterialModuleAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max);
}

TEString MaterialInstanceAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "MaterialInstance: " + name +
           "\n"
           "Property: ParentMaterial|Asset|Resources/Assets/Materials/Mat_Sprite_Default.teasset\n"
           "Property: BaseColor|Color|1.000 1.000 1.000 1.000\n"
           "Property: Roughness|Float|0.350\n"
           "Property: Metallic|Float|0.250\n";
}

void MaterialInstanceAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max);
}

TEString MaterialParamCollectionAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "MaterialParamCollection: " + name +
           "\n"
           "Property: GlobalIntensity|Float|1.000\n"
           "Property: GlobalTint|Color|1.000 1.000 1.000 1.000\n";
}

void MaterialParamCollectionAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(MaterialAssetEditor);
TE_REGISTER_ASSET_EDITOR(MaterialModuleAssetEditor);
TE_REGISTER_ASSET_EDITOR(MaterialInstanceAssetEditor);
TE_REGISTER_ASSET_EDITOR(MaterialParamCollectionAssetEditor);
