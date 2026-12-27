#include "PreRequisites.h"
#include "MaterialAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "MaterialLibrary.hpp"
#include "MaterialSerializer.hpp"
#include "Project/Project.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
static TEString NormalizePortableMaterialPath(const TEString &rawPath)
{
    if (rawPath.IsEmpty())
        return "";
    TEString clean = rawPath.Replace("\\", "/");
    TEString assetDir = Project::GetAssetDirectory();
    if (!assetDir.IsEmpty())
    {
        assetDir = assetDir.Replace("\\", "/");
        while (assetDir.EndsWith("/"))
            assetDir = assetDir.Left(assetDir.Length() - 1);
        TEString prefix = assetDir + "/";
        if (clean.StartsWith(prefix, ESearchCase::IgnoreCase))
            clean = clean.Substr(prefix.Length());
    }
    if (clean.StartsWith("Assets/", ESearchCase::IgnoreCase))
        clean = clean.Substr(7);
    return clean;
}

static TEString ResolveFullAssetPath(const TEString &relOrAbs)
{
    if (relOrAbs.IsEmpty())
        return "";
    if (TEFileSystem::Exists(relOrAbs))
        return relOrAbs;
    TEString assetDir = Project::GetAssetDirectory();
    if (!assetDir.IsEmpty())
    {
        TEString candidate = assetDir / relOrAbs;
        if (TEFileSystem::Exists(candidate))
            return candidate;
    }
    return relOrAbs;
}

static TERef<Texture> FindPrimaryMaterialTexture(const TERef<Material> &mat, const TERef<MaterialInstance> &inst = nullptr)
{
    auto tryPath = [](const TEString &p) -> TERef<Texture>
    {
        if (p.IsEmpty())
            return nullptr;
        TEString resolved = ResolveFullAssetPath(p);
        AssetHandle h = AssetManager::LoadAsset(resolved);
        return (h != 0) ? AssetManager::GetAsset<Texture>(h) : nullptr;
    };

    if (inst)
    {
        const auto &ov = inst->GetOverrides();
        for (size_t i = 0; i < ov.Num(); ++i)
        {
            if (ov[i].Type == EMaterialParamType::Texture && !ov[i].TexturePath.IsEmpty())
            {
                if (auto tex = tryPath(ov[i].TexturePath))
                    return tex;
            }
        }
    }
    if (mat)
    {
        const auto &params = mat->GetParams();
        for (size_t i = 0; i < params.Num(); ++i)
        {
            if (params[i].Type == EMaterialParamType::Texture && !params[i].TexturePath.IsEmpty())
            {
                if (auto tex = tryPath(params[i].TexturePath))
                    return tex;
            }
        }
    }
    return nullptr;
}

static void DrawMaterialPreviewCanvas(const TEColor &baseColor, float32 roughness, const TERef<Texture> &tex,
                                      int32 shapeType, bool lightTester, float32 lightIntensity, float32 lightAngle,
                                      float32 zoom)
{
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = avail.y > 64.0f ? avail.y : 220.0f;

    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    dl.AddRectFilled(pos, TEVector2(pos.x + w, pos.y + h),
                     TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.11f, 0.12f, 0.14f, 1.0f)), 4.0f);

    TEVector2 center(pos.x + w * 0.5f, pos.y + h * 0.5f);
    float32 radius = (w < h ? w : h) * 0.36f * zoom;

    auto base = baseColor.GetValue();
    uint32 fillCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(base.r, base.g, base.b, base.a));
    uint32 borderCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.85f, 0.9f, 1.0f, 0.35f));

    TEVector2 pMin(center.x - radius, center.y - radius);
    TEVector2 pMax(center.x + radius, center.y + radius);

    if (tex && tex->GetRendererID() != 0)
    {
        void *tid = reinterpret_cast<void *>(static_cast<uintptr_t>(tex->GetRendererID()));
        dl.AddImage(tid, pMin, pMax, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f), fillCol);
        dl.AddRect(pMin, pMax, borderCol, shapeType == 2 ? 12.0f : 0.0f, 1.5f);
    }
    else if (shapeType == 0)
    {
        dl.AddRectFilled(pMin, pMax, fillCol, 0.0f);
        dl.AddRect(pMin, pMax, borderCol, 0.0f, 1.5f);
    }
    else if (shapeType == 1)
    {
        dl.AddCircleFilled(center, radius, fillCol, 48);
        dl.AddCircle(center, radius, borderCol, 48, 1.5f);
    }
    else
    {
        dl.AddRectFilled(pMin, pMax, fillCol, 16.0f);
        dl.AddRect(pMin, pMax, borderCol, 16.0f, 1.5f);
    }

    if (lightTester)
    {
        float32 specAlpha = (1.0f - roughness) * 0.55f * lightIntensity;
        if (specAlpha > 0.85f)
            specAlpha = 0.85f;
        if (specAlpha < 0.05f)
            specAlpha = 0.05f;
        TEVector2 lightOffset(cosf(lightAngle) * radius * 0.38f, -sinf(lightAngle) * radius * 0.38f);
        dl.AddCircleFilled(TEVector2(center.x + lightOffset.x, center.y + lightOffset.y),
                           radius * (0.18f + roughness * 0.25f),
                           TimeGUI::ColorConvertFloat4ToU32(TEVector4(1.0f, 1.0f, 1.0f, specAlpha)), 24);
    }

    TimeGUI::Dummy(TEVector2(w, h));
}
} // namespace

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
           "// Optional reactive material script\n"
           "on_ready() {\n"
           "}\n"
           "---VARIABLES---\n"
           "Var: intensity|float|1.00\n";
}

void MaterialAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max);
}

bool MaterialAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
{
    auto probe = CreateRef<Material>(nullptr);
    if (!probe->LoadFromFile(assetPath))
        return false;

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, TIMEGUI_COL32(18, 20, 26, 255), 5.0f);
    dl.PushClipRect(min, max, true);

    auto base = probe->GetColor().GetValue();
    uint32 col = TimeGUI::ColorConvertFloat4ToU32(TEVector4(base.r, base.g, base.b, base.a));
    TERef<Texture> tex = FindPrimaryMaterialTexture(probe);
    if (tex && tex->GetRendererID() != 0)
    {
        void *tid = reinterpret_cast<void *>(static_cast<uintptr_t>(tex->GetRendererID()));
        dl.AddImage(tid, min, max, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f), col);
    }
    else
    {
        TEVector2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        float32 r = ((max.x - min.x) < (max.y - min.y) ? (max.x - min.x) : (max.y - min.y)) * 0.36f;
        dl.AddCircleFilled(center, r, col, 32);
    }

    dl.PopClipRect();
    return true;
}

void MaterialAssetEditor::CompilePreviewScript()
{
    m_PreviewScript.Reset();
    m_PreviewTime = 0.0f;
    m_LiveIntensity = 1.0f;
    if (!m_ActiveMaterial || !m_ActiveMaterial->HasActiveScript())
        return;

    TScriptAsset asset(m_ActiveMaterial->GetTScriptSource());
    if (!asset.ASTValid)
        return;

    auto inst = CreateRef<TScriptInstance>();
    inst->LoadFromAsset(asset);
    inst->SetPropertyValue("anim_speed", TScriptValue(1.5));
    inst->SetPropertyValue("intensity", TScriptValue(1.0));
    inst->SetPropertyValue("live_intensity", TScriptValue(1.0));
    inst->SetPropertyValue("t", TScriptValue(0.0));
    for (const auto &p : m_ActiveMaterial->GetParams())
    {
        if (p.Type == EMaterialParamType::Float)
            inst->SetPropertyValue(p.Name, TScriptValue(static_cast<double>(p.FloatVal)));
    }
    inst->DispatchReady();
    m_PreviewScript = inst;
}

void MaterialAssetEditor::EnsureMaterialLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        m_LoadedPath = tab.AssetPath;
        auto mat = CreateRef<Material>(nullptr);
        if (mat->LoadFromFile(tab.AssetPath))
            m_ActiveMaterial = mat;
        CompilePreviewScript();
        CompileModuleScripts();
    }
}

void MaterialAssetEditor::CompileModuleScripts()
{
    m_ModuleScripts.Empty();
    if (!m_ActiveMaterial)
        return;

    const auto &mods = m_ActiveMaterial->GetModulePaths();
    for (size_t i = 0; i < mods.Num(); ++i)
    {
        if (mods[i].IsEmpty())
            continue;
        TEString fullPath = ResolveFullAssetPath(mods[i]);
        if (!TEFileSystem::Exists(fullPath))
            continue;
        TEString text = TEFileSystem::ReadAllText(fullPath);
        int64 tsPos = text.Find("---TSCRIPT---");
        if (tsPos == -1)
            continue;
        TEString src = text.Substr(static_cast<size_t>(tsPos + 13));
        int64 varPos = src.Find("---VARIABLES---");
        if (varPos != -1)
            src = src.Left(static_cast<size_t>(varPos));
        src = src.Trim();
        if (src.IsEmpty())
            continue;

        auto asset = CreateRef<TScriptAsset>();
        asset->SetSource(src);
        if (asset->Compile())
        {
            auto inst = CreateRef<TScriptInstance>(asset);
            inst->DispatchReady();
            m_ModuleScripts.Add(inst);
        }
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

    const float32 dt = 1.0f / 60.0f;
    m_PreviewTime += dt;
    if (m_PreviewScript)
    {
        m_PreviewScript->DispatchUpdate(dt);
        TScriptValue liVal = m_PreviewScript->GetPropertyValue("live_intensity");
        if (liVal.type == EScriptValueType::Number)
            m_LiveIntensity = static_cast<float32>(liVal.numberVal);
        TScriptValue tVal = m_PreviewScript->GetPropertyValue("t");
        if (tVal.type == EScriptValueType::Number)
            m_PreviewTime = static_cast<float32>(tVal.numberVal);
    }

    // Tick attached MaterialModule TScripts and merge live outputs
    for (size_t i = 0; i < m_ModuleScripts.Num(); ++i)
    {
        if (!m_ModuleScripts[i])
            continue;
        m_ModuleScripts[i]->DispatchUpdate(dt);
        TScriptValue modLi = m_ModuleScripts[i]->GetPropertyValue("live_intensity");
        if (modLi.type == EScriptValueType::Number)
            m_LiveIntensity = static_cast<float32>(modLi.numberVal);
    }

    // Evaluate attached MaterialParamCollections (MPC_*)
    int32 activeCollections = 0;
    float32 collectionIntensityMult = 1.0f;
    const auto &cols = m_ActiveMaterial->GetCollectionPaths();
    for (size_t i = 0; i < cols.Num(); ++i)
    {
        if (cols[i].IsEmpty())
            continue;
        auto col = MaterialLibrary::GetCollection(ResolveFullAssetPath(cols[i]));
        if (col)
        {
            activeCollections++;
            float32 gInt = col->GetFloat("GlobalIntensity", 1.0f);
            if (gInt > 0.0f)
                collectionIntensityMult *= gInt;
        }
    }

    TERef<Texture> tex = FindPrimaryMaterialTexture(m_ActiveMaterial);
    float32 roughness = m_ActiveMaterial->GetFloat("Roughness", 0.35f);
    auto bc = m_ActiveMaterial->GetColor().GetValue();
    float32 mult = Clamp(m_LiveIntensity * collectionIntensityMult, 0.25f, 2.0f);
    TEColor animatedColor(Clamp(bc.r * mult, 0.0f, 1.0f), Clamp(bc.g * mult, 0.0f, 1.0f),
                          Clamp(bc.b * mult, 0.0f, 1.0f), bc.a);
    float32 animatedAngle = m_LightAngle + sinf(m_PreviewTime * 0.8f) * 0.35f;

    DrawMaterialPreviewCanvas(animatedColor, roughness, tex, m_ShapeType, m_LightTester,
                              m_LightIntensity * mult, animatedAngle, m_PreviewZoom);

    TimeGUI::Text("TScript: %s  |  t: %.2fs  |  Intensity: %.2f  |  Mods: %zu/%zu  |  MPCs: %d",
                  m_PreviewScript ? "LIVE" : "Idle", m_PreviewTime, m_LiveIntensity,
                  m_ModuleScripts.Num(), m_ActiveMaterial->GetModulePaths().Num(), activeCollections);
}

void MaterialAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    EnsureMaterialLoaded(tab);
    if (TimeGUI::BeginTabBar("MaterialInspectorTabs"))
    {
        if (TimeGUI::BeginTabItem("Variables"))
        {
            DrawVariableContainer(tab, state);
            TimeGUI::EndTabItem();
        }
        if (TimeGUI::BeginTabItem("Material"))
        {
            OnDrawInspector(tab, state);
            TimeGUI::EndTabItem();
        }
        if (TimeGUI::BeginTabItem("Modules & Collections"))
        {
            if (m_ActiveMaterial)
            {
                const auto &mods = m_ActiveMaterial->GetModulePaths();
                TimeGUI::Text("Modules (%zu)", mods.Num());
                int32 removeModIdx = -1;
                for (size_t i = 0; i < mods.Num(); ++i)
                {
                    TimeGUI::PushID(1000 + static_cast<int32>(i));
                    TEString modPath = mods[i];
                    TEString modLabel = "Module " + TEString::FromInt(static_cast<int32>(i + 1));
                    if (EditorUtils::DrawAssetPathPicker(modLabel, modPath, "MaterialModule", nullptr))
                    {
                        modPath = NormalizePortableMaterialPath(modPath);
                        m_ActiveMaterial->SetModulePath(i, modPath);
                        CompileModuleScripts();
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                        TimeGUI::PopID();
                        break;
                    }
                    TimeGUI::SameLine();
                    if (EditorUtils::DangerButton("X##RemMod", TEVector2(26.0f, 22.0f)))
                        removeModIdx = static_cast<int32>(i);
                    TimeGUI::PopID();
                }
                if (removeModIdx >= 0)
                {
                    m_ActiveMaterial->RemoveModule(static_cast<size_t>(removeModIdx));
                    CompileModuleScripts();
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
                if (EditorUtils::SuccessIconButton("+ Add Module", "UI/AddIcon", TEVector2(130.0f, 24.0f)))
                {
                    m_ActiveMaterial->AddEmptyModuleSlot();
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }

                TimeGUI::Spacing();
                TimeGUI::Separator();

                const auto &cols = m_ActiveMaterial->GetCollectionPaths();
                TimeGUI::Text("Parameter Collections (%zu)", cols.Num());
                int32 removeColIdx = -1;
                for (size_t i = 0; i < cols.Num(); ++i)
                {
                    TimeGUI::PushID(2000 + static_cast<int32>(i));
                    TEString colPath = cols[i];
                    TEString colLabel = "Collection " + TEString::FromInt(static_cast<int32>(i + 1));
                    if (EditorUtils::DrawAssetPathPicker(colLabel, colPath, "MaterialParamCollection", nullptr))
                    {
                        colPath = NormalizePortableMaterialPath(colPath);
                        m_ActiveMaterial->SetCollectionPath(i, colPath);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                        TimeGUI::PopID();
                        break;
                    }
                    TimeGUI::SameLine();
                    if (EditorUtils::DangerButton("X##RemCol", TEVector2(26.0f, 22.0f)))
                        removeColIdx = static_cast<int32>(i);
                    TimeGUI::PopID();
                }
                if (removeColIdx >= 0)
                {
                    m_ActiveMaterial->RemoveCollection(static_cast<size_t>(removeColIdx));
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
                if (EditorUtils::SuccessIconButton("+ Add Collection", "UI/AddIcon", TEVector2(150.0f, 24.0f)))
                {
                    m_ActiveMaterial->AddEmptyCollectionSlot();
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
            TimeGUI::EndTabItem();
        }
        TimeGUI::EndTabBar();
    }
}

bool MaterialAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    EnsureMaterialLoaded(tab);
    if (!m_ActiveMaterial)
        return false;

    m_ActiveMaterial->SetName(tab.AssetPath.GetStem());
    m_ActiveMaterial->SetTScriptSource(source);
    CompilePreviewScript();

    // Preserve existing ---VARIABLES--- block if present on disk
    TEString existingVars;
    if (TEFileSystem::Exists(tab.AssetPath))
    {
        TEString diskText = TEFileSystem::ReadAllText(tab.AssetPath);
        int64 varPos = diskText.Find("---VARIABLES---");
        if (varPos != -1)
            existingVars = diskText.Substr(static_cast<size_t>(varPos));
    }

    MaterialSerializer serializer(m_ActiveMaterial);
    if (!serializer.Serialize(tab.AssetPath))
        return false;

    if (!existingVars.IsEmpty())
    {
        TEString saved = TEFileSystem::ReadAllText(tab.AssetPath);
        if (saved.Find("---VARIABLES---") == -1)
        {
            saved = saved.TrimEnd() + "\n" + existingVars;
            TEFileSystem::WriteAllText(tab.AssetPath, saved);
        }
    }
    return true;
}

void MaterialAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureMaterialLoaded(tab);
    if (!m_ActiveMaterial)
        return;

    TimeGUI::Text("Material Properties");
    TimeGUI::Separator();

    const char *domainItems[] = {"Surface2D", "Surface3D", "UI", "PostProcess", "Particle"};
    int32 domainIdx = static_cast<int32>(m_ActiveMaterial->GetDomain());
    if (TimeGUI::Combo("Domain", &domainIdx, domainItems, 5))
        m_ActiveMaterial->SetDomain(static_cast<EMaterialDomain>(domainIdx));

    const char *evalItems[] = {"Auto", "GPU", "CPU", "Hybrid"};
    int32 evalIdx = static_cast<int32>(m_ActiveMaterial->GetEvalMode());
    if (TimeGUI::Combo("Eval Mode", &evalIdx, evalItems, 4))
        m_ActiveMaterial->SetEvalMode(static_cast<EMaterialEvalMode>(evalIdx));

    auto rs = m_ActiveMaterial->GetRenderState();
    const char *blendItems[] = {"Opaque", "AlphaBlend", "Additive", "Multiply", "PremultipliedAlpha"};
    int32 blendIdx = static_cast<int32>(rs.BlendMode);
    if (TimeGUI::Combo("Blend Mode", &blendIdx, blendItems, 5))
    {
        rs.BlendMode = static_cast<EMaterialBlendMode>(blendIdx);
        m_ActiveMaterial->SetRenderState(rs);
    }

    auto colVal = m_ActiveMaterial->GetColor().GetValue();
    float32 colArr[4] = {colVal.r, colVal.g, colVal.b, colVal.a};
    if (TimeGUI::ColorEdit4("Base Color", colArr))
        m_ActiveMaterial->SetColor(TEColor(colArr[0], colArr[1], colArr[2], colArr[3]));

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
            TimeGUI::DragFloat(p.Name.c_str(), &p.FloatVal, 0.01f);
        else if (p.Type == EMaterialParamType::Int)
            TimeGUI::DragInt(p.Name.c_str(), &p.IntVal);
        else if (p.Type == EMaterialParamType::Bool)
            TimeGUI::Checkbox(p.Name.c_str(), &p.BoolVal);
        else if (p.Type == EMaterialParamType::Vec2)
        {
            float32 v[2] = {p.Vec2Val.x, p.Vec2Val.y};
            if (TimeGUI::DragFloat2(p.Name.c_str(), v, 0.01f))
                p.Vec2Val = TEVector2(v[0], v[1]);
        }
        else if (p.Type == EMaterialParamType::Vec3)
        {
            float32 v[3] = {p.Vec3Val.x, p.Vec3Val.y, p.Vec3Val.z};
            if (TimeGUI::DragFloat3(p.Name.c_str(), v, 0.01f))
                p.Vec3Val = TEVector(v[0], v[1], v[2]);
        }
        else if (p.Type == EMaterialParamType::Color)
        {
            auto c = p.ColorVal.GetValue();
            float32 arr[4] = {c.r, c.g, c.b, c.a};
            if (TimeGUI::ColorEdit4(p.Name.c_str(), arr))
                p.ColorVal = TEColor(arr[0], arr[1], arr[2], arr[3]);
        }
        else if (p.Type == EMaterialParamType::Texture)
        {
            if (EditorUtils::DrawAssetPathPicker(p.Name, p.TexturePath, "Texture2D", nullptr))
                p.TexturePath = NormalizePortableMaterialPath(p.TexturePath);
        }
        TimeGUI::PopID();
    }

    TimeGUI::Separator();
    const char *paramTypes[] = {"Float", "Int", "Bool", "Color", "Vec2", "Texture"};
    TimeGUI::SetNextItemWidth(100.0f);
    TimeGUI::Combo("##NewParamType", &m_NewParamTypeIdx, paramTypes, 6);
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
        else if (m_NewParamTypeIdx == 3)
            m_ActiveMaterial->SetColorParam(pname, TEColor::White());
        else if (m_NewParamTypeIdx == 4)
            m_ActiveMaterial->SetVec2(pname, TEVector2(0.0f, 0.0f));
        else
            m_ActiveMaterial->SetTexture(pname, "", static_cast<int32>(params.Num()));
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
           "}\n"
           "---VARIABLES---\n"
           "Var: intensity|float|1.00\n";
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

// ============================================================================
// MaterialInstanceAssetEditor — Parent Picker, Auto-Populated Overrides & Live Preview
// ============================================================================

MaterialInstanceAssetEditor::MaterialInstanceAssetEditor()
{
    m_ActiveInstance = CreateRef<MaterialInstance>();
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

void MaterialInstanceAssetEditor::EnsureInstanceLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        m_LoadedPath = tab.AssetPath;
        auto inst = CreateRef<MaterialInstance>();
        if (inst->LoadFromFile(tab.AssetPath))
            m_ActiveInstance = inst;
        m_LoadedParentPath = "";
        ReloadParentMaterial();
    }
}

void MaterialInstanceAssetEditor::ReloadParentMaterial()
{
    if (!m_ActiveInstance)
        return;
    TEString parentPath = m_ActiveInstance->GetParentPath();
    if (parentPath == m_LoadedParentPath)
        return;
    m_LoadedParentPath = parentPath;
    m_ParentMaterial = nullptr;
    m_ActiveInstance->SetBaseMaterial(nullptr);
    m_ActiveInstance->SetParentInstance(nullptr);
    if (!parentPath.IsEmpty())
    {
        TEString resolved = ResolveFullAssetPath(parentPath);
        if (TEFileSystem::Exists(resolved))
        {
            TEString header = TEFileSystem::ReadAllText(resolved);
            if (header.StartsWith("MaterialInstance:"))
            {
                auto parentInst = CreateRef<MaterialInstance>();
                if (parentInst->LoadFromFile(resolved))
                {
                    m_ActiveInstance->SetParentInstance(parentInst);
                    TEString rootPath = ResolveFullAssetPath(parentInst->GetParentPath());
                    if (!rootPath.IsEmpty() && TEFileSystem::Exists(rootPath))
                    {
                        auto rootMat = CreateRef<Material>(nullptr);
                        if (rootMat->LoadFromFile(rootPath))
                        {
                            parentInst->SetBaseMaterial(rootMat);
                            m_ParentMaterial = rootMat;
                        }
                    }
                }
            }
            else
            {
                auto mat = CreateRef<Material>(nullptr);
                if (mat->LoadFromFile(resolved))
                {
                    m_ParentMaterial = mat;
                    m_ActiveInstance->SetBaseMaterial(mat);
                }
            }
        }
    }
}

void MaterialInstanceAssetEditor::DrawEditor(EditorTab &tab)
{
    EnsureInstanceLoaded(tab);
    if (!m_ActiveInstance)
        return;

    // Toolbar
    if (TimeGUI::Button("Save"))
        SaveTab(tab);
    TimeGUI::SameLine();
    const char *shapeItems[] = {"Quad", "Circle", "Rounded Box"};
    TimeGUI::SetNextItemWidth(110.0f);
    TimeGUI::Combo("##MIShape", &m_ShapeType, shapeItems, 3);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Light Tester", &m_LightTester);
    TimeGUI::Separator();

    // Split layout: Left = Parent Picker + Available Overrides, Right = Live Preview
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 leftWidth = avail.x * 0.56f;

    TimeGUI::BeginChild("MI_LeftPane", TEVector2(leftWidth, avail.y), true);

    // 1. Parent Material Picker
    TEString parentPath = m_ActiveInstance->GetParentPath();
    if (EditorUtils::DrawAssetPathPicker("Parent Material", parentPath, "Material", nullptr))
    {
        parentPath = NormalizePortableMaterialPath(parentPath);
        m_ActiveInstance->SetParentPath(parentPath);
        ReloadParentMaterial();
    }

    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(0.45f, 0.85f, 1.0f, 1.0f), "Available Overrides");

    // 2. BaseColor Override
    auto curCol = m_ActiveInstance->GetColor().GetValue();
    float32 colArr[4] = {curCol.r, curCol.g, curCol.b, curCol.a};
    if (TimeGUI::ColorEdit4("BaseColor", colArr))
        m_ActiveInstance->SetColor(TEColor(colArr[0], colArr[1], colArr[2], colArr[3]));

    // 3. Auto-populated parameter overrides from picked Parent Material
    if (m_ParentMaterial)
    {
        const auto &parentParams = m_ParentMaterial->GetParams();
        for (size_t i = 0; i < parentParams.Num(); ++i)
        {
            const auto &pp = parentParams[i];
            TimeGUI::PushID(static_cast<int32>(i));
            bool isOverridden = m_ActiveInstance->HasOverride(pp.Name);
            if (TimeGUI::Checkbox("##Ov", &isOverridden))
            {
                if (isOverridden)
                {
                    if (pp.Type == EMaterialParamType::Float)
                        m_ActiveInstance->SetFloat(pp.Name, pp.FloatVal);
                    else if (pp.Type == EMaterialParamType::Int)
                        m_ActiveInstance->SetInt(pp.Name, pp.IntVal);
                    else if (pp.Type == EMaterialParamType::Bool)
                        m_ActiveInstance->SetBool(pp.Name, pp.BoolVal);
                    else if (pp.Type == EMaterialParamType::Vec2)
                        m_ActiveInstance->SetVec2(pp.Name, pp.Vec2Val);
                    else if (pp.Type == EMaterialParamType::Vec3)
                        m_ActiveInstance->SetVec3(pp.Name, pp.Vec3Val);
                    else if (pp.Type == EMaterialParamType::Color)
                        m_ActiveInstance->SetColorParam(pp.Name, pp.ColorVal);
                    else if (pp.Type == EMaterialParamType::Texture)
                        m_ActiveInstance->SetTexture(pp.Name, pp.TexturePath, pp.TextureSlot);
                }
                else
                {
                    m_ActiveInstance->ResetParam(pp.Name);
                }
            }
            TimeGUI::SameLine();

            if (pp.Type == EMaterialParamType::Float)
            {
                float32 v = m_ActiveInstance->GetFloat(pp.Name, pp.FloatVal);
                if (TimeGUI::DragFloat(pp.Name.c_str(), &v, 0.01f))
                    m_ActiveInstance->SetFloat(pp.Name, v);
            }
            else if (pp.Type == EMaterialParamType::Color)
            {
                auto c = m_ActiveInstance->GetColorParam(pp.Name, pp.ColorVal).GetValue();
                float32 arr[4] = {c.r, c.g, c.b, c.a};
                if (TimeGUI::ColorEdit4(pp.Name.c_str(), arr))
                    m_ActiveInstance->SetColorParam(pp.Name, TEColor(arr[0], arr[1], arr[2], arr[3]));
            }
            else if (pp.Type == EMaterialParamType::Texture)
            {
                TEString tp = pp.TexturePath;
                const auto &ovs = m_ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Texture)
                        tp = ovs[k].TexturePath;
                }
                if (EditorUtils::DrawAssetPathPicker(pp.Name, tp, "Texture2D", nullptr))
                    m_ActiveInstance->SetTexture(pp.Name, NormalizePortableMaterialPath(tp), pp.TextureSlot);
            }
            else if (pp.Type == EMaterialParamType::Int)
            {
                int32 iv = pp.IntVal;
                if (TimeGUI::DragInt(pp.Name.c_str(), &iv))
                    m_ActiveInstance->SetInt(pp.Name, iv);
            }
            else if (pp.Type == EMaterialParamType::Bool)
            {
                bool bv = pp.BoolVal;
                if (TimeGUI::Checkbox(pp.Name.c_str(), &bv))
                    m_ActiveInstance->SetBool(pp.Name, bv);
            }
            TimeGUI::PopID();
        }
    }
    else
    {
        TimeGUI::Text("Pick a Parent Material above to populate available overrides.");
    }

    if (TimeGUI::Button("Reset All Overrides"))
        m_ActiveInstance->ResetAll();

    TimeGUI::EndChild();

    TimeGUI::SameLine();
    TimeGUI::BeginChild("MI_RightPreview", TEVector2(0.0f, avail.y), true);
    TERef<Texture> tex = FindPrimaryMaterialTexture(m_ParentMaterial, m_ActiveInstance);
    float32 roughness = m_ActiveInstance->GetFloat("Roughness", m_ParentMaterial ? m_ParentMaterial->GetFloat("Roughness", 0.35f) : 0.35f);
    DrawMaterialPreviewCanvas(m_ActiveInstance->GetColor(), roughness, tex, m_ShapeType, m_LightTester,
                              m_LightIntensity, m_LightAngle, 1.0f);
    TimeGUI::EndChild();
}

bool MaterialInstanceAssetEditor::SaveTab(EditorTab &tab)
{
    if (tab.AssetPath.IsEmpty() || !m_ActiveInstance)
        return false;

    return MaterialSerializer::SerializeInstance(tab.AssetPath, *m_ActiveInstance);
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
