#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Framebuffer.hpp"
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialLibrary.hpp"
#include "MaterialModule.hpp"
#include "MaterialSerializer.hpp"
#include "Project/Project.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "RendererAPI.hpp"
#include "Shader.hpp"
#include "ShaderLibrary.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"
#include "VertexArray.hpp"

struct MaterialTabState
{
    TERef<Material> ActiveMaterial;
    TERef<TScriptInstance> PreviewScript;
    TEArray<TERef<TScriptInstance>> ModuleScripts;
    TEString LoadedPath;

    int32 QualityTierIdx = 4; // 0=Low(Potato), 1=Medium, 2=High, 3=Ultra, 4=Auto
    int32 ShapeType = 1;      // 0=Quad, 1=Circle, 2=Rounded Box
    bool LightTester = true;
    float32 LightIntensity = 1.2f;
    float32 LightAngle = 0.7f;
    float32 PreviewZoom = 1.0f;
    float32 PreviewTime = 0.0f;
    float32 LiveIntensity = 1.0f;

    TEString NewParamName = "NewParam";
    int32 NewParamTypeIdx = 0;

    TEMutex PreviewMutex;
    TERef<Framebuffer> PreviewFB;
    TERef<Framebuffer> RetiredPreviewFB;
    TERef<Shader> PreviewShader;
    TERef<VertexArray> PreviewQuadVAO;
    uint32 PendingPreviewW = 256;
    uint32 PendingPreviewH = 220;
    bool PreviewActive = false;
    bool PreviewDrawnSinceRender = false;
    uint32 InactivePreviewTicks = 0;

    TEColor CachedBaseColor = TEColor::White();
    TEColor CachedEdgeColor = TEColor(1.0f, 0.42f, 0.08f, 1.0f);
    TERef<Texture> CachedAlbedoTex;
    float32 CachedTime = 0.0f;
    float32 CachedRoughness = 0.35f;
    float32 CachedMetallic = 0.0f;
    float32 CachedEmissive = 1.0f;
    float32 CachedDissolve = 0.0f;
    float32 CachedEdgeWidth = 0.08f;
    float32 CachedWaveSpeed = 0.0f;
    float32 CachedLightAngle = 0.7f;
    float32 CachedLightIntensity = 1.2f;
    int32 CachedShapeType = 1;
    int32 CachedProcMode = 0;
    float32 CachedZoom = 1.0f;
    int32 CachedActiveCollections = 0;
};

struct MaterialInstanceTabState
{
    TERef<MaterialInstance> ActiveInstance;
    TERef<Material> ParentMaterial;
    TEString LoadedPath;
    TEString LoadedParentPath;

    int32 ShapeType = 1;
    bool LightTester = true;
    float32 LightIntensity = 1.2f;
    float32 LightAngle = 0.7f;

    TEMutex PreviewMutex;
    TERef<Framebuffer> PreviewFB;
    TERef<Framebuffer> RetiredPreviewFB;
    TERef<Shader> PreviewShader;
    TERef<VertexArray> PreviewQuadVAO;
    uint32 PendingPreviewW = 256;
    uint32 PendingPreviewH = 220;
    bool PreviewActive = false;
    bool PreviewDrawnSinceRender = false;
    uint32 InactivePreviewTicks = 0;

    TEColor CachedBaseColor = TEColor::White();
    TERef<Texture> CachedAlbedoTex;
    float32 CachedRoughness = 0.35f;
    float32 CachedLightAngle = 0.7f;
    float32 CachedLightIntensity = 1.2f;
    int32 CachedShapeType = 1;
};

static TEMutex s_MaterialTabStatesMutex;
static TEMutex s_MaterialInstanceTabStatesMutex;

static TEMap<TEString, TERef<MaterialTabState>> &GetMaterialTabStates()
{
    static TEMap<TEString, TERef<MaterialTabState>> s_States;
    return s_States;
}

static TEMap<TEString, TERef<MaterialInstanceTabState>> &GetMaterialInstanceTabStates()
{
    static TEMap<TEString, TERef<MaterialInstanceTabState>> s_States;
    return s_States;
}

static TERef<MaterialTabState> FindMaterialTabState(const TEString &assetPath)
{
    TELockGuard<TEMutex> lock(s_MaterialTabStatesMutex);
    if (TERef<MaterialTabState> *found = GetMaterialTabStates().Find(assetPath))
        return *found;
    return nullptr;
}

static TERef<MaterialInstanceTabState> FindMaterialInstanceTabState(const TEString &assetPath)
{
    TELockGuard<TEMutex> lock(s_MaterialInstanceTabStatesMutex);
    if (TERef<MaterialInstanceTabState> *found = GetMaterialInstanceTabStates().Find(assetPath))
        return *found;
    return nullptr;
}

static TEMap<TEString, int32> &GetMaterialModuleCategories()
{
    static TEMap<TEString, int32> s_Categories;
    return s_Categories;
}

static MaterialTabState &GetOrCreateMaterialTabState(const TEString &assetPath)
{
    TELockGuard<TEMutex> lock(s_MaterialTabStatesMutex);
    TEMap<TEString, TERef<MaterialTabState>> &map = GetMaterialTabStates();
    if (TERef<MaterialTabState> *found = map.Find(assetPath); found && *found)
        return **found;
    TERef<MaterialTabState> st = CreateRef<MaterialTabState>();
    st->ActiveMaterial = CreateRef<Material>(nullptr);
    st->ActiveMaterial->SetName("NewMaterial");
    st->ActiveMaterial->SetColor(TEColor(0.35f, 0.72f, 1.0f, 1.0f));
    st->ActiveMaterial->SetFloat("Roughness", 0.35f);
    st->ActiveMaterial->SetFloat("Metallic", 0.25f);
    st->ActiveMaterial->SetFloat("NormalScale", 1.0f);
    map[assetPath] = st;
    return *st;
}

static MaterialInstanceTabState &GetOrCreateMaterialInstanceTabState(const TEString &assetPath)
{
    TELockGuard<TEMutex> lock(s_MaterialInstanceTabStatesMutex);
    TEMap<TEString, TERef<MaterialInstanceTabState>> &map = GetMaterialInstanceTabStates();
    if (TERef<MaterialInstanceTabState> *found = map.Find(assetPath); found && *found)
        return **found;
    TERef<MaterialInstanceTabState> st = CreateRef<MaterialInstanceTabState>();
    st->ActiveInstance = CreateRef<MaterialInstance>();
    map[assetPath] = st;
    return *st;
}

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

static TERef<Texture> FindPrimaryMaterialTexture(const TERef<Material> &mat,
                                                 const TERef<MaterialInstance> &inst = nullptr)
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

struct MaterialGPUPreviewParams
{
    TEColor BaseColor = TEColor::White();
    TEColor EdgeColor = TEColor(1.0f, 0.42f, 0.08f, 1.0f);
    TERef<Texture> AlbedoTex = nullptr;
    float32 Time = 0.0f;
    float32 Roughness = 0.35f;
    float32 Metallic = 0.0f;
    float32 EmissiveStrength = 1.0f;
    float32 DissolveAmount = 0.0f;
    float32 EdgeWidth = 0.08f;
    float32 WaveSpeed = 0.0f;
    float32 LightAngle = 0.7f;
    float32 LightIntensity = 1.2f;
    int32 ShapeType = 1;
    int32 ProceduralMode = 0; // 0=Standard, 1=Procedural, 2=Pixel
    float32 Zoom = 1.0f;
};

static void RenderMaterialGPUPreviewOffscreen(const MaterialGPUPreviewParams &p, uint32 vpW, uint32 vpH, TEMutex &mutex,
                                              bool &previewActive, TERef<Framebuffer> &previewFB,
                                              TERef<Framebuffer> &retiredFB, TERef<Shader> &shader,
                                              TERef<VertexArray> &quadVAO)
{
    vpW = vpW < 64 ? 64 : vpW;
    vpH = vpH < 64 ? 64 : vpH;

    TERef<Framebuffer> fb;
    TERef<Shader> localShader;
    TERef<VertexArray> localQuadVAO;
    {
        TELockGuard<TEMutex> lock(mutex);
        if (!previewActive)
            return;
        bool needsCreate = !previewFB;
        if (!needsCreate)
        {
            const auto &spec = previewFB->GetSpecification();
            if (spec.Width != vpW || spec.Height != vpH)
            {
                retiredFB = previewFB;
                needsCreate = true;
            }
        }
        if (needsCreate)
        {
            FramebufferSpecification spec;
            spec.Width = vpW;
            spec.Height = vpH;
            spec.Attachments = {FramebufferTextureFormat::RGBA8};
            TERef<Framebuffer> newFB = Framebuffer::Create(spec);
            newFB->Bind();
            newFB->Unbind();
            previewFB = newFB;
            TimeGUI::RequestRedraw();
        }
        if (!shader)
            shader = ShaderLibrary::CreateMaterial2DUberShader();
        if (!quadVAO)
        {
            TERef<VertexArray> newVAO = VertexArray::Create();
            float32 verts[12] = {-0.5f, -0.5f, 0.0f, 0.5f, -0.5f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, 0.5f, 0.0f};
            auto vb = VertexBuffer::Create(verts, sizeof(verts));
            vb->SetLayout({{ShaderDataType::Float3, "a_Position"}});
            uint32 indices[6] = {0, 1, 2, 2, 3, 0};
            auto ib = IndexBuffer::Create(indices, 6);
            newVAO->Bind();
            vb->Bind();
            newVAO->AddVertexBuffer(vb);
            newVAO->SetIndexBuffer(ib);
            newVAO->Unbind();
            quadVAO = newVAO;
        }
        fb = previewFB;
        localShader = shader;
        localQuadVAO = quadVAO;
    }
    if (!fb || !localShader || !localQuadVAO)
        return;

    fb->Bind();
    RenderCommand::SetViewport(0, 0, vpW, vpH);
    RenderCommand::SetClearColor(TEColor::Black());
    RenderCommand::Clear();
    RenderCommand::SetBlendMode(0);

    float32 aspect = static_cast<float32>(vpW) / static_cast<float32>(vpH);
    TEMatrix4 vp = ShaderLibrary::CreateOrthographicMatrix(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
    float32 quadSize = 1.45f * p.Zoom;
    TEMatrix4 xform = TEMatrix4::Scale(TEMatrix4(1.0f), TEVector(quadSize, quadSize, 1.0f));

    localShader->Bind();
    localShader->SetUniformMat4("u_Transform", xform);
    localShader->SetUniformMat4("u_ViewProjection", vp);
    auto bc = p.BaseColor.GetValue();
    auto ec = p.EdgeColor.GetValue();
    localShader->SetUniform4f("u_Color", TEVector4(bc.r, bc.g, bc.b, bc.a));
    localShader->SetUniform4f("u_EdgeColor", TEVector4(ec.r, ec.g, ec.b, ec.a));
    localShader->SetUniform1f("u_Time", p.Time);
    localShader->SetUniform1f("u_Roughness", p.Roughness);
    localShader->SetUniform1f("u_Metallic", p.Metallic);
    localShader->SetUniform1f("u_EmissiveStrength", p.EmissiveStrength);
    localShader->SetUniform1f("u_DissolveAmount", p.DissolveAmount);
    localShader->SetUniform1f("u_EdgeWidth", p.EdgeWidth);
    localShader->SetUniform1f("u_WaveSpeed", p.WaveSpeed);
    localShader->SetUniform1f("u_LightAngle", p.LightAngle);
    localShader->SetUniform1f("u_LightIntensity", p.LightIntensity);
    localShader->SetUniform1i("u_ShapeType", p.ShapeType);
    localShader->SetUniform1i("u_HasAlbedo", (p.AlbedoTex && p.AlbedoTex->GetRendererID() != 0) ? 1 : 0);
    localShader->SetUniform1i("u_ProceduralMode", p.ProceduralMode);

    if (p.AlbedoTex && p.AlbedoTex->GetRendererID() != 0)
    {
        p.AlbedoTex->Bind(0);
        localShader->SetUniform1i("u_AlbedoMap", 0);
    }

    localQuadVAO->Bind();
    RenderCommand::DrawIndexed(localQuadVAO->GetRendererID(), 6);
    localQuadVAO->Unbind();
    localShader->Unbind();
    fb->Unbind();
}

static TEString CreateMaterialDefaultTemplate(const TEString &name)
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

static bool DrawMaterialThumbnail(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min, const TEVector2 &max)
{
    auto probe = CreateRef<Material>(nullptr);
    if (!probe->LoadFromFile(assetPath))
        return false;

    dl.AddRectFilled(min, max, TEColor::FromRGBA8(18, 20, 26, 255), 5.0f);
    dl.PushClipRect(min, max);

    TEColor col = probe->GetColor();
    TERef<Texture> tex = FindPrimaryMaterialTexture(probe);
    if (tex && tex->GetRendererID() != 0)
    {
        TimeGUITextureID tid = TECast<TimeGUITextureID>(tex->GetRendererID());
        dl.AddImage(tid, min, max, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f), col);
    }
    else
    {
        TEVector2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        float32 r = ((max.x - min.x) < (max.y - min.y) ? (max.x - min.x) : (max.y - min.y)) * 0.36f;
        dl.AddCircleFilled(center, r, col);
    }

    dl.PopClipRect();
    return true;
}

static void MaterialCompilePreviewScript(MaterialTabState &ms)
{
    ms.PreviewScript.Reset();
    ms.PreviewTime = 0.0f;
    ms.LiveIntensity = 1.0f;
    if (!ms.ActiveMaterial || !ms.ActiveMaterial->HasActiveScript())
        return;

    TScriptAsset asset(ms.ActiveMaterial->GetTScriptSource());
    if (!asset.ASTValid)
        return;

    auto inst = CreateRef<TScriptInstance>();
    inst->LoadFromAsset(asset);
    inst->BindObject(ms.ActiveMaterial.get(), "Material");
    inst->SetPropertyValue("anim_speed", TScriptValue(1.5));
    inst->SetPropertyValue("intensity", TScriptValue(1.0));
    inst->SetPropertyValue("live_intensity", TScriptValue(1.0));
    inst->SetPropertyValue("t", TScriptValue(0.0));
    for (const auto &p : ms.ActiveMaterial->GetParams())
    {
        if (p.Type == EMaterialParamType::Float)
            inst->SetPropertyValue(p.Name, TScriptValue(static_cast<double>(p.FloatVal)));
    }
    inst->DispatchReady();
    ms.PreviewScript = inst;
}

static void MaterialCompileModuleScripts(MaterialTabState &ms)
{
    ms.ModuleScripts.Empty();
    if (!ms.ActiveMaterial)
        return;

    ms.ActiveMaterial->ClearModuleScripts();
    const auto &mods = ms.ActiveMaterial->GetModulePaths();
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

        TScriptAsset asset(src);
        if (asset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->LoadFromAsset(asset);
            inst->BindObject(ms.ActiveMaterial.get(), "Material");
            inst->SetPropertyValue("anim_speed", TScriptValue(1.5));
            inst->SetPropertyValue("intensity", TScriptValue(1.0));
            inst->SetPropertyValue("live_intensity", TScriptValue(1.0));
            inst->DispatchReady();
            ms.ModuleScripts.Add(inst);
            ms.ActiveMaterial->RegisterModuleScript(mods[i].GetStem(), inst);
        }
    }
}

static MaterialTabState &EnsureMaterialLoaded(AssetEditorTabComponent &tab)
{
    MaterialTabState &ms = GetOrCreateMaterialTabState(tab.AssetPath);
    if (!tab.AssetPath.IsEmpty() && ms.LoadedPath != tab.AssetPath)
    {
        ms.LoadedPath = tab.AssetPath;
        auto mat = CreateRef<Material>(nullptr);
        if (mat->LoadFromFile(tab.AssetPath))
            ms.ActiveMaterial = mat;
        MaterialCompileModuleScripts(ms);
        MaterialCompilePreviewScript(ms);
    }
    return ms;
}

static void MaterialOnDrawToolbar(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    MaterialTabState &ms = EnsureMaterialLoaded(tab);

    TimeGUI::BeginRow(6.0f);
    const TEArray<TEString> qualityItems = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    if (TimeGUI::Combo("##MatQuality", &ms.QualityTierIdx, qualityItems, UIDimension::Px(130.0f)))
    {
        MaterialLibrary::SetQualityLevel(static_cast<EMaterialQualityLevel>(ms.QualityTierIdx));
    }

    const TEArray<TEString> shapeItems = {"Quad", "Circle", "Rounded Box"};
    TimeGUI::Combo("##MatShape", &ms.ShapeType, shapeItems, UIDimension::Px(120.0f));

    TimeGUI::Checkbox("Light Tester", &ms.LightTester);
    TimeGUI::EndRow();
}

static void MaterialOnRender(AssetEditorTabComponent &tab)
{
    TERef<MaterialTabState> msRef = FindMaterialTabState(tab.AssetPath);
    if (!msRef)
        return;

    MaterialTabState &ms = *msRef;
    uint32 vpW = 256;
    uint32 vpH = 220;
    MaterialGPUPreviewParams p;
    {
        TELockGuard<TEMutex> lock(ms.PreviewMutex);
        if (!ms.PreviewActive)
            return;
        if (ms.PreviewDrawnSinceRender)
        {
            ms.PreviewDrawnSinceRender = false;
            ms.InactivePreviewTicks = 0;
        }
        else
        {
            if (++ms.InactivePreviewTicks >= 60u)
            {
                ms.PreviewFB.Reset();
                ms.RetiredPreviewFB.Reset();
                ms.PreviewActive = false;
                ms.InactivePreviewTicks = 0;
            }
            return;
        }
        vpW = ms.PendingPreviewW;
        vpH = ms.PendingPreviewH;
        p.BaseColor = ms.CachedBaseColor;
        p.EdgeColor = ms.CachedEdgeColor;
        p.AlbedoTex = ms.CachedAlbedoTex;
        p.Time = ms.CachedTime;
        p.Roughness = ms.CachedRoughness;
        p.Metallic = ms.CachedMetallic;
        p.EmissiveStrength = ms.CachedEmissive;
        p.DissolveAmount = ms.CachedDissolve;
        p.EdgeWidth = ms.CachedEdgeWidth;
        p.WaveSpeed = ms.CachedWaveSpeed;
        p.LightAngle = ms.CachedLightAngle;
        p.LightIntensity = ms.CachedLightIntensity;
        p.ShapeType = ms.CachedShapeType;
        p.ProceduralMode = ms.CachedProcMode;
        p.Zoom = ms.CachedZoom;
    }

    RenderMaterialGPUPreviewOffscreen(p, vpW, vpH, ms.PreviewMutex, ms.PreviewActive, ms.PreviewFB, ms.RetiredPreviewFB,
                                      ms.PreviewShader, ms.PreviewQuadVAO);
}

static void MaterialOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    MaterialTabState &ms = EnsureMaterialLoaded(tab);
    if (!ms.ActiveMaterial)
        return;

    const float32 dt = 1.0f / 60.0f;
    ms.PreviewTime += dt;
    ms.ActiveMaterial->SetLiveTime(ms.PreviewTime);
    if (ms.PreviewScript)
    {
        ms.PreviewScript->SetPropertyValue("time", TScriptValue(static_cast<double>(ms.PreviewTime)));
        ms.PreviewScript->DispatchUpdate(dt);
        TScriptValue liVal = ms.PreviewScript->GetPropertyValue("live_intensity");
        if (liVal.type == EScriptValueType::Number)
            ms.LiveIntensity = static_cast<float32>(liVal.numberVal);
    }

    for (size_t i = 0; i < ms.ModuleScripts.Num(); ++i)
    {
        if (!ms.ModuleScripts[i])
            continue;
        ms.ModuleScripts[i]->SetPropertyValue("time", TScriptValue(static_cast<double>(ms.PreviewTime)));
        ms.ModuleScripts[i]->DispatchUpdate(dt);
        TScriptValue modLi = ms.ModuleScripts[i]->GetPropertyValue("live_intensity");
        if (modLi.type == EScriptValueType::Number)
            ms.LiveIntensity = static_cast<float32>(modLi.numberVal);
    }

    int32 activeCollections = 0;
    float32 collectionIntensityMult = 1.0f;
    const auto &cols = ms.ActiveMaterial->GetCollectionPaths();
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

    ms.CachedActiveCollections = activeCollections;
    TERef<Texture> tex = FindPrimaryMaterialTexture(ms.ActiveMaterial);
    auto bc = ms.ActiveMaterial->GetColor().GetValue();
    float32 mult = Clamp(ms.LiveIntensity * collectionIntensityMult, 0.25f, 2.5f);

    MaterialGPUPreviewParams gp;
    gp.BaseColor =
        TEColor(Clamp(bc.r * mult, 0.0f, 1.0f), Clamp(bc.g * mult, 0.0f, 1.0f), Clamp(bc.b * mult, 0.0f, 1.0f), bc.a);
    gp.EdgeColor = ms.ActiveMaterial->GetColorParam("EdgeColor", TEColor(1.0f, 0.42f, 0.08f, 1.0f));
    gp.AlbedoTex = tex;
    gp.Time = ms.PreviewTime;
    gp.Roughness = ms.ActiveMaterial->GetFloat("Roughness", 0.35f);
    gp.Metallic = ms.ActiveMaterial->GetFloat("Metallic", 0.0f);
    gp.EmissiveStrength = ms.ActiveMaterial->GetFloat("EmissiveStrength", 1.0f) * mult;
    gp.DissolveAmount = ms.ActiveMaterial->GetFloat("DissolveAmount", 0.0f);
    gp.EdgeWidth = ms.ActiveMaterial->GetFloat("EdgeWidth", 0.08f);
    gp.WaveSpeed = ms.ActiveMaterial->GetFloat(
        "WaveSpeed", ms.ActiveMaterial->GetFloat("RippleSpeed", ms.ActiveMaterial->GetFloat("WindSpeed", 0.0f)));
    gp.LightAngle = ms.LightAngle + sinf(ms.PreviewTime * 0.8f) * 0.35f;
    gp.LightIntensity = ms.LightTester ? (ms.LightIntensity * mult) : 0.75f;
    gp.ShapeType = ms.ShapeType;
    gp.Zoom = ms.PreviewZoom;

    TEString matName = ms.ActiveMaterial->GetName();
    if (matName.Contains("Proc_") || matName.Contains("Voronoi") || matName.Contains("Plasma"))
        gp.ProceduralMode = 1;
    else if (matName.Contains("Pixel"))
        gp.ProceduralMode = 2;
    else
        gp.ProceduralMode = 0;

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = (avail.y - 22.0f) > 64.0f ? (avail.y - 22.0f) : 180.0f;

    {
        TELockGuard<TEMutex> lock(ms.PreviewMutex);
        ms.PreviewActive = true;
        ms.PreviewDrawnSinceRender = true;
        ms.PendingPreviewW = static_cast<uint32>(w);
        ms.PendingPreviewH = static_cast<uint32>(h);
        ms.CachedBaseColor = gp.BaseColor;
        ms.CachedEdgeColor = gp.EdgeColor;
        ms.CachedAlbedoTex = gp.AlbedoTex;
        ms.CachedTime = gp.Time;
        ms.CachedRoughness = gp.Roughness;
        ms.CachedMetallic = gp.Metallic;
        ms.CachedEmissive = gp.EmissiveStrength;
        ms.CachedDissolve = gp.DissolveAmount;
        ms.CachedEdgeWidth = gp.EdgeWidth;
        ms.CachedWaveSpeed = gp.WaveSpeed;
        ms.CachedLightAngle = gp.LightAngle;
        ms.CachedLightIntensity = gp.LightIntensity;
        ms.CachedShapeType = gp.ShapeType;
        ms.CachedProcMode = gp.ProceduralMode;
        ms.CachedZoom = gp.Zoom;
    }

    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(ms.PreviewMutex);
        fb = ms.PreviewFB;
    }
    uintptr_t texId = fb ? fb->GetColorAttachmentRendererID() : 0;
    if (texId != 0)
    {
        bool flipY = (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
        TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
        TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
        TimeGUI::Image(TECast<TimeGUITextureID>(texId), TEVector2(w, h), uv0, uv1);
    }
    else
    {
        TimeGUI::Spacer(TEVector2(w, h));
    }
}

static void MaterialOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    MaterialTabState &ms = EnsureMaterialLoaded(tab);
    if (!ms.ActiveMaterial)
        return;

    TimeGUI::Text("Material Properties");
    TimeGUI::Separator();

    const TEArray<TEString> domainItems = {"Surface2D", "Surface3D", "UI", "PostProcess", "Particle"};
    int32 domainIdx = static_cast<int32>(ms.ActiveMaterial->GetDomain());
    if (TimeGUI::Combo("Domain", &domainIdx, domainItems))
        ms.ActiveMaterial->SetDomain(static_cast<EMaterialDomain>(domainIdx));

    const TEArray<TEString> evalItems = {"Auto", "GPU", "CPU", "Hybrid"};
    int32 evalIdx = static_cast<int32>(ms.ActiveMaterial->GetEvalMode());
    if (TimeGUI::Combo("Eval Mode", &evalIdx, evalItems))
        ms.ActiveMaterial->SetEvalMode(static_cast<EMaterialEvalMode>(evalIdx));

    auto rs = ms.ActiveMaterial->GetRenderState();
    const TEArray<TEString> blendItems = {"Opaque", "AlphaBlend", "Additive", "Multiply", "PremultipliedAlpha"};
    int32 blendIdx = static_cast<int32>(rs.BlendMode);
    if (TimeGUI::Combo("Blend Mode", &blendIdx, blendItems))
    {
        rs.BlendMode = static_cast<EMaterialBlendMode>(blendIdx);
        ms.ActiveMaterial->SetRenderState(rs);
    }

    TEColor baseCol = ms.ActiveMaterial->GetColor();
    if (TimeGUI::ColorEdit4("Base Color", baseCol))
        ms.ActiveMaterial->SetColor(baseCol);

    if (ms.LightTester)
    {
        TimeGUI::SliderFloat("Light Intensity", &ms.LightIntensity, 0.1f, 3.0f);
        TimeGUI::SliderFloat("Light Angle", &ms.LightAngle, 0.0f, 6.28f);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Parameter Table");

    auto &params = ms.ActiveMaterial->GetParams();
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
            TimeGUI::ColorEdit4(p.Name.c_str(), p.ColorVal);
        }
        else if (p.Type == EMaterialParamType::Texture)
        {
            if (EditorUtils::DrawAssetPathPicker(p.Name, p.TexturePath, "Texture2D", nullptr))
                p.TexturePath = NormalizePortableMaterialPath(p.TexturePath);
        }
        TimeGUI::PopID();
    }

    TimeGUI::Separator();
    TimeGUI::BeginRow(6.0f);
    const TEArray<TEString> paramTypes = {"Float", "Int", "Bool", "Color", "Vec2", "Texture"};
    TimeGUI::Combo("##NewParamType", &ms.NewParamTypeIdx, paramTypes);
    if (TimeGUI::Button("+ Add Param"))
    {
        TEString pname = "Param_" + TEString::FromInt(static_cast<int32>(params.Num() + 1));
        if (ms.NewParamTypeIdx == 0)
            ms.ActiveMaterial->SetFloat(pname, 1.0f);
        else if (ms.NewParamTypeIdx == 1)
            ms.ActiveMaterial->SetInt(pname, 0);
        else if (ms.NewParamTypeIdx == 2)
            ms.ActiveMaterial->SetBool(pname, true);
        else if (ms.NewParamTypeIdx == 3)
            ms.ActiveMaterial->SetColorParam(pname, TEColor::White());
        else if (ms.NewParamTypeIdx == 4)
            ms.ActiveMaterial->SetVec2(pname, TEVector2(0.0f, 0.0f));
        else
            ms.ActiveMaterial->SetTexture(pname, "", static_cast<int32>(params.Num()));
    }
    TimeGUI::EndRow();
}

static bool MaterialSaveSource(AssetEditorTabComponent &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    MaterialTabState &ms = EnsureMaterialLoaded(tab);
    if (!ms.ActiveMaterial)
        return false;

    ms.ActiveMaterial->SetName(tab.AssetPath.GetStem());
    ms.ActiveMaterial->SetTScriptSource(source);
    MaterialCompilePreviewScript(ms);

    TEString existingVars;
    if (TEFileSystem::Exists(tab.AssetPath))
    {
        TEString diskText = TEFileSystem::ReadAllText(tab.AssetPath);
        int64 varPos = diskText.Find("---VARIABLES---");
        if (varPos != -1)
            existingVars = diskText.Substr(static_cast<size_t>(varPos));
    }

    MaterialSerializer serializer(ms.ActiveMaterial);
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

static void MaterialReloadParent(MaterialInstanceTabState &is)
{
    if (!is.ActiveInstance)
        return;
    TEString parentPath = is.ActiveInstance->GetParentPath();
    if (parentPath == is.LoadedParentPath)
        return;
    is.LoadedParentPath = parentPath;
    is.ParentMaterial = nullptr;
    is.ActiveInstance->SetBaseMaterial(nullptr);
    is.ActiveInstance->SetParentInstance(nullptr);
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
                    is.ActiveInstance->SetParentInstance(parentInst);
                    TEString rootPath = ResolveFullAssetPath(parentInst->GetParentPath());
                    if (!rootPath.IsEmpty() && TEFileSystem::Exists(rootPath))
                    {
                        auto rootMat = CreateRef<Material>(nullptr);
                        if (rootMat->LoadFromFile(rootPath))
                        {
                            parentInst->SetBaseMaterial(rootMat);
                            is.ParentMaterial = rootMat;
                        }
                    }
                }
            }
            else
            {
                auto mat = CreateRef<Material>(nullptr);
                if (mat->LoadFromFile(resolved))
                {
                    is.ParentMaterial = mat;
                    is.ActiveInstance->SetBaseMaterial(mat);
                }
            }
        }
    }
}

static MaterialInstanceTabState &EnsureMaterialInstanceLoaded(AssetEditorTabComponent &tab)
{
    MaterialInstanceTabState &is = GetOrCreateMaterialInstanceTabState(tab.AssetPath);
    if (!tab.AssetPath.IsEmpty() && is.LoadedPath != tab.AssetPath)
    {
        is.LoadedPath = tab.AssetPath;
        auto inst = CreateRef<MaterialInstance>();
        if (inst->LoadFromFile(tab.AssetPath))
            is.ActiveInstance = inst;
        is.LoadedParentPath = "";
        MaterialReloadParent(is);
    }
    return is;
}

static bool SaveMaterialInstanceTab(AssetEditorTabComponent &tab)
{
    TERef<MaterialInstanceTabState> isRef = FindMaterialInstanceTabState(tab.AssetPath);
    if (tab.AssetPath.IsEmpty() || !isRef || !isRef->ActiveInstance)
        return false;
    if (MaterialSerializer::SerializeInstance(tab.AssetPath, *isRef->ActiveInstance))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
        return true;
    }
    return false;
}

static void DrawMaterialInstanceEditor(AssetEditorTabComponent &tab)
{
    MaterialInstanceTabState &is = EnsureMaterialInstanceLoaded(tab);
    if (!is.ActiveInstance)
        return;

    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::SuccessIconButton("Save", "UI/SaveIcon"))
        SaveMaterialInstanceTab(tab);
    const TEArray<TEString> shapeItems = {"Quad", "Circle", "Rounded Box"};
    TimeGUI::Combo("##MIShape", &is.ShapeType, shapeItems, UIDimension::Px(120.0f));
    TimeGUI::Checkbox("Light Tester", &is.LightTester);
    TimeGUI::EndRow();
    TimeGUI::Separator();

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 leftWidth = avail.x * 0.56f;

    TimeGUI::BeginRow(6.0f);
    TimeGUI::BeginPanel("MI_LeftPane", TEVector2(leftWidth, avail.y), true);

    TEString parentPath = is.ActiveInstance->GetParentPath();
    if (EditorUtils::DrawAssetPathPicker("Parent Material", parentPath, "Material", nullptr))
    {
        parentPath = NormalizePortableMaterialPath(parentPath);
        is.ActiveInstance->SetParentPath(parentPath);
        MaterialReloadParent(is);
    }

    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(0.45f, 0.85f, 1.0f, 1.0f), "Available Overrides");

    if (is.ParentMaterial)
    {
        const auto &parentParams = is.ParentMaterial->GetParams();
        for (size_t i = 0; i < parentParams.Num(); ++i)
        {
            const auto &pp = parentParams[i];
            TimeGUI::PushID(static_cast<int32>(i));
            TimeGUI::BeginRow(4.0f);
            bool isOverridden = is.ActiveInstance->HasOverride(pp.Name);
            if (TimeGUI::Checkbox("##Ov", &isOverridden))
            {
                if (isOverridden)
                {
                    if (pp.Type == EMaterialParamType::Float)
                        is.ActiveInstance->SetFloat(pp.Name, pp.FloatVal);
                    else if (pp.Type == EMaterialParamType::Int)
                        is.ActiveInstance->SetInt(pp.Name, pp.IntVal);
                    else if (pp.Type == EMaterialParamType::Bool)
                        is.ActiveInstance->SetBool(pp.Name, pp.BoolVal);
                    else if (pp.Type == EMaterialParamType::Vec2)
                        is.ActiveInstance->SetVec2(pp.Name, pp.Vec2Val);
                    else if (pp.Type == EMaterialParamType::Vec3)
                        is.ActiveInstance->SetVec3(pp.Name, pp.Vec3Val);
                    else if (pp.Type == EMaterialParamType::Vec4)
                        is.ActiveInstance->SetVec4(pp.Name, pp.Vec4Val);
                    else if (pp.Type == EMaterialParamType::Color)
                        is.ActiveInstance->SetColorParam(pp.Name, pp.ColorVal);
                    else if (pp.Type == EMaterialParamType::Texture)
                        is.ActiveInstance->SetTexture(pp.Name, pp.TexturePath, pp.TextureSlot);
                }
                else
                {
                    is.ActiveInstance->ResetParam(pp.Name);
                }
            }

            if (pp.Type == EMaterialParamType::Float)
            {
                float32 v = is.ActiveInstance->GetFloat(pp.Name, pp.FloatVal);
                if (TimeGUI::DragFloat(pp.Name.c_str(), &v, 0.01f))
                    is.ActiveInstance->SetFloat(pp.Name, v);
            }
            else if (pp.Type == EMaterialParamType::Color)
            {
                TEColor c = is.ActiveInstance->GetColorParam(pp.Name, pp.ColorVal);
                if (TimeGUI::ColorEdit4(pp.Name.c_str(), c))
                    is.ActiveInstance->SetColorParam(pp.Name, c);
            }
            else if (pp.Type == EMaterialParamType::Texture)
            {
                TEString tp = pp.TexturePath;
                const auto &ovs = is.ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Texture)
                        tp = ovs[k].TexturePath;
                }
                if (EditorUtils::DrawAssetPathPicker(pp.Name, tp, "Texture2D", nullptr))
                    is.ActiveInstance->SetTexture(pp.Name, NormalizePortableMaterialPath(tp), pp.TextureSlot);
            }
            else if (pp.Type == EMaterialParamType::Int)
            {
                int32 iv = pp.IntVal;
                const auto &ovs = is.ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Int)
                        iv = ovs[k].IntVal;
                }
                if (TimeGUI::DragInt(pp.Name.c_str(), &iv))
                    is.ActiveInstance->SetInt(pp.Name, iv);
            }
            else if (pp.Type == EMaterialParamType::Bool)
            {
                bool bv = pp.BoolVal;
                const auto &ovs = is.ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Bool)
                        bv = ovs[k].BoolVal;
                }
                if (TimeGUI::Checkbox(pp.Name.c_str(), &bv))
                    is.ActiveInstance->SetBool(pp.Name, bv);
            }
            else if (pp.Type == EMaterialParamType::Vec2)
            {
                TEVector2 v2 = pp.Vec2Val;
                const auto &ovs = is.ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Vec2)
                        v2 = ovs[k].Vec2Val;
                }
                if (TimeGUI::DragFloat2(pp.Name.c_str(), &v2.x, 0.01f))
                    is.ActiveInstance->SetVec2(pp.Name, v2);
            }
            else if (pp.Type == EMaterialParamType::Vec3)
            {
                TEVector v3 = pp.Vec3Val;
                const auto &ovs = is.ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Vec3)
                        v3 = ovs[k].Vec3Val;
                }
                if (TimeGUI::DragFloat3(pp.Name.c_str(), &v3.x, 0.01f))
                    is.ActiveInstance->SetVec3(pp.Name, v3);
            }
            else if (pp.Type == EMaterialParamType::Vec4)
            {
                TEVector4 v4 = pp.Vec4Val;
                const auto &ovs = is.ActiveInstance->GetOverrides();
                for (size_t k = 0; k < ovs.Num(); ++k)
                {
                    if (ovs[k].Name == pp.Name && ovs[k].Type == EMaterialParamType::Vec4)
                        v4 = ovs[k].Vec4Val;
                }
                if (TimeGUI::DragFloat4(pp.Name.c_str(), &v4.x, 0.01f))
                    is.ActiveInstance->SetVec4(pp.Name, v4);
            }
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }
        if (parentParams.IsEmpty())
            TimeGUI::TextMuted("Parent material exposes no overridable parameters.");
    }
    else
    {
        TimeGUI::TextMuted("Select a Parent Material above to populate overridable parameters.");
    }

    if (TimeGUI::Button("Reset All Overrides"))
        is.ActiveInstance->ResetAll();

    TimeGUI::EndPanel();

    TimeGUI::BeginPanel("MI_RightPreview", TEVector2(0.0f, avail.y), true);
    TERef<Texture> tex = FindPrimaryMaterialTexture(is.ParentMaterial, is.ActiveInstance);
    float32 roughness = is.ActiveInstance->GetFloat(
        "Roughness", is.ParentMaterial ? is.ParentMaterial->GetFloat("Roughness", 0.35f) : 0.35f);
    TEVector2 pvAvail = TimeGUI::GetAvailableRegion();
    float32 pvW = pvAvail.x > 64.0f ? pvAvail.x : 256.0f;
    float32 pvH = (pvAvail.y - 22.0f) > 64.0f ? (pvAvail.y - 22.0f) : 180.0f;
    {
        TELockGuard<TEMutex> lock(is.PreviewMutex);
        is.PreviewActive = true;
        is.PreviewDrawnSinceRender = true;
        is.PendingPreviewW = static_cast<uint32>(pvW);
        is.PendingPreviewH = static_cast<uint32>(pvH);
        is.CachedBaseColor = is.ActiveInstance->GetColor();
        is.CachedAlbedoTex = tex;
        is.CachedRoughness = roughness;
        is.CachedShapeType = is.ShapeType;
        is.CachedLightAngle = is.LightAngle;
        is.CachedLightIntensity = is.LightTester ? is.LightIntensity : 0.65f;
    }
    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(is.PreviewMutex);
        fb = is.PreviewFB;
    }
    uintptr_t texId = fb ? fb->GetColorAttachmentRendererID() : 0;
    if (texId != 0)
    {
        bool flipY = (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
        TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
        TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
        TimeGUI::Image(TECast<TimeGUITextureID>(texId), TEVector2(pvW, pvH), uv0, uv1);
    }
    else
    {
        TimeGUI::Spacer(TEVector2(pvW, pvH));
    }
    TimeGUI::EndPanel();
    TimeGUI::EndRow();
}

static void MaterialInstanceOnRender(AssetEditorTabComponent &tab)
{
    TERef<MaterialInstanceTabState> isRef = FindMaterialInstanceTabState(tab.AssetPath);
    if (!isRef)
        return;

    MaterialInstanceTabState &is = *isRef;
    uint32 vpW = 256;
    uint32 vpH = 220;
    MaterialGPUPreviewParams p;
    {
        TELockGuard<TEMutex> lock(is.PreviewMutex);
        if (!is.PreviewActive)
            return;
        if (is.PreviewDrawnSinceRender)
        {
            is.PreviewDrawnSinceRender = false;
            is.InactivePreviewTicks = 0;
        }
        else
        {
            if (++is.InactivePreviewTicks >= 60u)
            {
                is.PreviewFB.Reset();
                is.RetiredPreviewFB.Reset();
                is.PreviewActive = false;
                is.InactivePreviewTicks = 0;
            }
            return;
        }
        vpW = is.PendingPreviewW;
        vpH = is.PendingPreviewH;
        p.BaseColor = is.CachedBaseColor;
        p.AlbedoTex = is.CachedAlbedoTex;
        p.Roughness = is.CachedRoughness;
        p.ShapeType = is.CachedShapeType;
        p.LightAngle = is.CachedLightAngle;
        p.LightIntensity = is.CachedLightIntensity;
    }

    RenderMaterialGPUPreviewOffscreen(p, vpW, vpH, is.PreviewMutex, is.PreviewActive, is.PreviewFB, is.RetiredPreviewFB,
                                      is.PreviewShader, is.PreviewQuadVAO);
}

static bool DrawMaterialInstanceThumbnail(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min,
                                          const TEVector2 &max)
{
    auto inst = CreateRef<MaterialInstance>();
    if (!inst->LoadFromFile(assetPath))
        return false;

    TERef<Material> parentMat = nullptr;
    if (!inst->GetParentPath().IsEmpty())
    {
        TEString resolved = ResolveFullAssetPath(inst->GetParentPath());
        if (TEFileSystem::Exists(resolved))
        {
            parentMat = CreateRef<Material>(nullptr);
            if (!parentMat->LoadFromFile(resolved))
                parentMat = nullptr;
        }
    }

    TERef<Texture> tex = FindPrimaryMaterialTexture(parentMat, inst);
    dl.PushClipRect(min, max);

    TEColor col = inst->GetColor();
    if (tex && tex->GetRendererID() != 0)
    {
        TimeGUITextureID tid = TECast<TimeGUITextureID>(tex->GetRendererID());
        dl.AddImage(tid, min, max, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f), col);
    }
    else
    {
        TEVector2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        float32 r = ((max.x - min.x) < (max.y - min.y) ? (max.x - min.x) : (max.y - min.y)) * 0.38f;
        dl.AddCircleFilled(center, r, col);
    }

    dl.PopClipRect();
    return true;
}

static AssetEditorDescriptorComponent BuildMaterialEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "Material";
    cfg.Category = "Rendering";
    cfg.Description = "Core TScript & reflection-driven material asset";
    cfg.IconKey = "Assets/Core/MaterialIcon";
    cfg.HasPreview = true;
    cfg.VariableTypeFilter.KindFlags = TETypeFilter_Primitive | TETypeFilter_Asset;
    cfg.VariableTypeFilter.ContainerMask = TEContainerMask_Single;
    cfg.VariableTypeFilter.AllowedTypes = {"Float",   "Int",   "Bool",      "Vector2",  "Vector3",
                                           "Vector4", "Color", "TEMatrix4", "Texture2D"};
    cfg.CreateDefaultTemplateFn = &CreateMaterialDefaultTemplate;
    cfg.OnDrawToolbarFn = &MaterialOnDrawToolbar;
    cfg.OnDrawPreviewFn = &MaterialOnDrawPreview;
    cfg.OnDrawInspectorFn = &MaterialOnDrawInspector;
    cfg.SaveSourceFn = &MaterialSaveSource;
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max); };
    cfg.DrawThumbnailFn = &DrawMaterialThumbnail;

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        MaterialTabState &ms = EnsureMaterialLoaded(tab);
        if (TimeGUI::BeginTabBar("MaterialInspectorTabs"))
        {
            if (TimeGUI::BeginTabItem("Variables"))
            {
                DualViewTrait::DrawVariableContainer(tab, state, varCfg);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Material"))
            {
                MaterialOnDrawInspector(tab, state);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Modules & Collections"))
            {
                if (ms.ActiveMaterial)
                {
                    const auto &mods = ms.ActiveMaterial->GetModulePaths();
                    TimeGUI::Text(TEString::Format("Modules (%zu)", mods.Num()));
                    int32 removeModIdx = -1;
                    for (size_t i = 0; i < mods.Num(); ++i)
                    {
                        TimeGUI::PushID(1000 + static_cast<int32>(i));
                        TimeGUI::BeginRow(4.0f);
                        TEString modPath = mods[i];
                        TEString modLabel = "Module " + TEString::FromInt(static_cast<int32>(i + 1));
                        if (EditorUtils::DrawAssetPathPicker(modLabel, modPath, "MaterialModule", nullptr))
                        {
                            modPath = NormalizePortableMaterialPath(modPath);
                            ms.ActiveMaterial->SetModulePath(i, modPath);
                            MaterialCompileModuleScripts(ms);
                            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                            TimeGUI::EndRow();
                            TimeGUI::PopID();
                            break;
                        }
                        if (EditorUtils::DangerButton("X##RemMod", TEVector2(26.0f, 22.0f)))
                            removeModIdx = static_cast<int32>(i);
                        TimeGUI::EndRow();
                        TimeGUI::PopID();
                    }
                    if (removeModIdx >= 0)
                    {
                        ms.ActiveMaterial->RemoveModule(static_cast<size_t>(removeModIdx));
                        MaterialCompileModuleScripts(ms);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                    if (EditorUtils::SuccessIconButton("+ Add Module", "UI/AddIcon", TEVector2(130.0f, 24.0f)))
                    {
                        ms.ActiveMaterial->AddEmptyModuleSlot();
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }

                    TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
                    TimeGUI::Separator();

                    const auto &cols = ms.ActiveMaterial->GetCollectionPaths();
                    TimeGUI::Text(TEString::Format("Parameter Collections (%zu)", cols.Num()));
                    int32 removeColIdx = -1;
                    for (size_t i = 0; i < cols.Num(); ++i)
                    {
                        TimeGUI::PushID(2000 + static_cast<int32>(i));
                        TimeGUI::BeginRow(4.0f);
                        TEString colPath = cols[i];
                        TEString colLabel = "Collection " + TEString::FromInt(static_cast<int32>(i + 1));
                        if (EditorUtils::DrawAssetPathPicker(colLabel, colPath, "MaterialParamCollection", nullptr))
                        {
                            colPath = NormalizePortableMaterialPath(colPath);
                            ms.ActiveMaterial->SetCollectionPath(i, colPath);
                            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                            TimeGUI::EndRow();
                            TimeGUI::PopID();
                            break;
                        }
                        if (EditorUtils::DangerButton("X##RemCol", TEVector2(26.0f, 22.0f)))
                            removeColIdx = static_cast<int32>(i);
                        TimeGUI::EndRow();
                        TimeGUI::PopID();
                    }
                    if (removeColIdx >= 0)
                    {
                        ms.ActiveMaterial->RemoveCollection(static_cast<size_t>(removeColIdx));
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                    if (EditorUtils::SuccessIconButton("+ Add Collection", "UI/AddIcon", TEVector2(150.0f, 24.0f)))
                    {
                        ms.ActiveMaterial->AddEmptyCollectionSlot();
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::EndTabItem();
            }
            TimeGUI::EndTabBar();
        }
    };
    cfg.EnumerateSubTabsFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> tabs;
        tabs.Add("Variables");
        tabs.Add("Material");
        tabs.Add("ModulesAndCollections");
        return tabs;
    };
    cfg.SetSubTabFn = [](const TEString &, const TEString &subTab) -> bool
    {
        if (subTab.Equals("Variables", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("MaterialInspectorTabs", 0);
            return true;
        }
        if (subTab.Equals("Material", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("MaterialInspectorTabs", 1);
            return true;
        }
        if (subTab.Equals("ModulesAndCollections", ESearchCase::IgnoreCase) ||
            subTab.Equals("Modules", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("MaterialInspectorTabs", 2);
            return true;
        }
        return false;
    };
    cfg.OnGetStatusMetricsFn = [](AssetEditorTabComponent &tab,
                                  DualViewTabState &) -> TEArray<TEPair<TEString, TEString>>
    {
        TEArray<TEPair<TEString, TEString>> out;
        if (TERef<MaterialTabState> msRef = FindMaterialTabState(tab.AssetPath))
        {
            const MaterialTabState &ms = *msRef;
            if (ms.ActiveMaterial)
            {
                out.Add(TEPair<TEString, TEString>("Shader", "Uber"));
                out.Add(TEPair<TEString, TEString>("TScript", ms.PreviewScript ? "LIVE" : "Idle"));
                out.Add(TEPair<TEString, TEString>(
                    "Modules", TEString::FromInt(static_cast<int32>(ms.ActiveMaterial->GetModulePaths().Num()))));
                out.Add(TEPair<TEString, TEString>("MPCs", TEString::FromInt(ms.CachedActiveCollections)));
                out.Add(TEPair<TEString, TEString>(
                    "Params", TEString::FromInt(static_cast<int32>(ms.ActiveMaterial->GetParams().Num()))));
            }
            TELockGuard<TEMutex> lock(const_cast<TEMutex &>(ms.PreviewMutex));
            if (ms.PreviewFB)
            {
                const uint64 fbBytes =
                    static_cast<uint64>(ms.PendingPreviewW) * static_cast<uint64>(ms.PendingPreviewH) * 4u;
                out.Add(TEPair<TEString, TEString>("Preview FB", EditorUtils::FormatFileSize(fbBytes)));
            }
        }
        return out;
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnRenderFn = &MaterialOnRender;
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        TERef<MaterialTabState> removed;
        {
            TELockGuard<TEMutex> lock(s_MaterialTabStatesMutex);
            TEMap<TEString, TERef<MaterialTabState>> &map = GetMaterialTabStates();
            if (TERef<MaterialTabState> *found = map.Find(assetPath))
            {
                removed = *found;
                map.Remove(assetPath);
            }
        }
        if (removed)
        {
            TELockGuard<TEMutex> lock(removed->PreviewMutex);
            removed->PreviewActive = false;
            removed->PreviewFB.Reset();
            removed->RetiredPreviewFB.Reset();
            removed->PreviewShader.Reset();
            removed->PreviewQuadVAO.Reset();
        }
    };
    desc.OnShutdownFn = []()
    {
        TEArray<TERef<MaterialTabState>> toClear;
        {
            TELockGuard<TEMutex> lock(s_MaterialTabStatesMutex);
            TEMap<TEString, TERef<MaterialTabState>> &map = GetMaterialTabStates();
            for (auto &[_, st] : map)
            {
                if (st)
                    toClear.Add(st);
            }
            map.Clear();
        }
        for (size_t i = 0; i < toClear.Num(); ++i)
        {
            TELockGuard<TEMutex> lock(toClear[i]->PreviewMutex);
            toClear[i]->PreviewActive = false;
            toClear[i]->PreviewFB.Reset();
            toClear[i]->RetiredPreviewFB.Reset();
            toClear[i]->PreviewShader.Reset();
            toClear[i]->PreviewQuadVAO.Reset();
            toClear[i]->CachedAlbedoTex.Reset();
        }
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildMaterialModuleEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "MaterialModule";
    cfg.Category = "Rendering";
    cfg.Description = "Reusable Material Module (.teasset)";
    cfg.IconKey = "Assets/Core/MaterialIcon";
    cfg.VariableTypeFilter.KindFlags = TETypeFilter_Primitive | TETypeFilter_Asset;
    cfg.VariableTypeFilter.ContainerMask = TEContainerMask_Single;
    cfg.VariableTypeFilter.AllowedTypes = {"Float",   "Int",   "Bool",      "Vector2",  "Vector3",
                                           "Vector4", "Color", "TEMatrix4", "Texture2D"};
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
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
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max); };

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        int32 &catIdx = GetMaterialModuleCategories()[tab.AssetPath];
        TimeGUI::TextColored(TEColor(0.35f, 0.85f, 1.0f, 1.0f), "Material Module");
        const TEArray<TEString> categories = {"Custom", "Color", "UV", "Lighting", "Noise", "PostProcess"};
        TimeGUI::Combo("Category", &catIdx, categories);
        TimeGUI::Separator();
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetMaterialModuleCategories().Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildMaterialInstanceEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "MaterialInstance";
    desc.Extension = ".teasset";
    desc.Category = "Rendering";
    desc.Description = "Material Instance override asset (.teasset)";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "MaterialInstance: " + name +
               "\n"
               "Property: "
               "ParentMaterial|Asset|Samples/SampleShowcase/TScript/Assets/Materials/_Shared/"
               "Mat_Sprite_Default.teasset\n"
               "Property: BaseColor|Color|1.000 1.000 1.000 1.000\n"
               "Property: Roughness|Float|0.350\n"
               "Property: Metallic|Float|0.250\n";
    };
    desc.DrawEditorFn = &DrawMaterialInstanceEditor;
    desc.OnRenderFn = &MaterialInstanceOnRender;
    desc.SaveFn = &SaveMaterialInstanceTab;
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        TERef<MaterialInstanceTabState> removed;
        {
            TELockGuard<TEMutex> lock(s_MaterialInstanceTabStatesMutex);
            TEMap<TEString, TERef<MaterialInstanceTabState>> &map = GetMaterialInstanceTabStates();
            if (TERef<MaterialInstanceTabState> *found = map.Find(assetPath))
            {
                removed = *found;
                map.Remove(assetPath);
            }
        }
        if (removed)
        {
            TELockGuard<TEMutex> lock(removed->PreviewMutex);
            removed->PreviewActive = false;
            removed->PreviewFB.Reset();
            removed->RetiredPreviewFB.Reset();
            removed->PreviewShader.Reset();
            removed->PreviewQuadVAO.Reset();
        }
    };
    desc.OnShutdownFn = []()
    {
        TEArray<TERef<MaterialInstanceTabState>> toClear;
        {
            TELockGuard<TEMutex> lock(s_MaterialInstanceTabStatesMutex);
            TEMap<TEString, TERef<MaterialInstanceTabState>> &map = GetMaterialInstanceTabStates();
            for (auto &[_, st] : map)
            {
                if (st)
                    toClear.Add(st);
            }
            map.Clear();
        }
        for (size_t i = 0; i < toClear.Num(); ++i)
        {
            TELockGuard<TEMutex> lock(toClear[i]->PreviewMutex);
            toClear[i]->PreviewActive = false;
            toClear[i]->PreviewFB.Reset();
            toClear[i]->RetiredPreviewFB.Reset();
            toClear[i]->PreviewShader.Reset();
            toClear[i]->PreviewQuadVAO.Reset();
            toClear[i]->CachedAlbedoTex.Reset();
        }
    };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max); };
    desc.DrawThumbnailFn = &DrawMaterialInstanceThumbnail;
    return desc;
}

static AssetEditorDescriptorComponent BuildMaterialParamCollectionEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "MaterialParamCollection";
    cfg.Category = "Rendering";
    cfg.Description = "Shared Material Parameter Collection (.teasset)";
    cfg.IconKey = "Assets/Core/MaterialIcon";
    cfg.TypeFilter.KindFlags = TETypeFilter_Primitive | TETypeFilter_Asset;
    cfg.TypeFilter.ContainerMask = TEContainerMask_Single;
    cfg.TypeFilter.AllowedTypes = {"Float",   "Int",   "Bool",      "Vector2",  "Vector3",
                                   "Vector4", "Color", "TEMatrix4", "Texture2D"};
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "MaterialParamCollection: " + name +
               "\n"
               "Property: GlobalIntensity|Float|1.000\n"
               "Property: GlobalTint|Color|1.000 1.000 1.000 1.000\n";
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Core/MaterialIcon", min, max); };
    return DataAssetTrait::BuildDescriptor(cfg);
}

TE_REGISTER_ASSET_EDITOR_EXT(Material, BuildMaterialEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(MaterialModule, BuildMaterialModuleEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(MaterialInstance, BuildMaterialInstanceEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(MaterialParamCollection, BuildMaterialParamCollectionEditorDesc)
