#include "PreRequisites.h"
#include "MaterialAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Framebuffer.hpp"
#include "MaterialLibrary.hpp"
#include "MaterialSerializer.hpp"
#include "Project/Project.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "RendererAPI.hpp"
#include "ShaderLibrary.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Texture.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"
#include "VertexArray.hpp"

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

static void DrawMaterialGPUPreview(const MaterialGPUPreviewParams &p)
{
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = (avail.y - 22.0f) > 64.0f ? (avail.y - 22.0f) : 180.0f;

    static TERef<Framebuffer> s_FB = nullptr;
    static TERef<Shader> s_UberShader = nullptr;
    static TERef<VertexArray> s_QuadVAO = nullptr;

    uint32 fbW = static_cast<uint32>(w);
    uint32 fbH = static_cast<uint32>(h);
    if (fbW < 64) fbW = 64;
    if (fbH < 64) fbH = 64;

    if (!s_FB)
    {
        FramebufferSpecification spec;
        spec.Width = fbW;
        spec.Height = fbH;
        spec.Attachments = {FramebufferTextureFormat::RGBA8};
        s_FB = Framebuffer::Create(spec);
    }
    else if (s_FB->GetSpecification().Width != fbW || s_FB->GetSpecification().Height != fbH)
    {
        s_FB->Resize(fbW, fbH);
    }

    if (!s_UberShader)
        s_UberShader = ShaderLibrary::CreateMaterial2DUberShader();

    if (!s_QuadVAO)
    {
        s_QuadVAO = VertexArray::Create();
        float32 verts[12] = {-0.5f, -0.5f, 0.0f, 0.5f, -0.5f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, 0.5f, 0.0f};
        auto vb = VertexBuffer::Create(verts, sizeof(verts));
        vb->SetLayout({{ShaderDataType::Float3, "a_Position"}});
        uint32 indices[6] = {0, 1, 2, 2, 3, 0};
        auto ib = IndexBuffer::Create(indices, 6);
        s_QuadVAO->Bind();
        vb->Bind();
        s_QuadVAO->AddVertexBuffer(vb);
        s_QuadVAO->SetIndexBuffer(ib);
        s_QuadVAO->Unbind();
    }

    if (s_FB && s_UberShader && s_QuadVAO)
    {
        s_FB->Bind();
        RenderCommand::SetViewport(0, 0, fbW, fbH);
        RenderCommand::SetClearColor(TEColor(0.08f, 0.09f, 0.11f, 1.0f));
        RenderCommand::Clear();
        RenderCommand::SetBlendMode(0);

        float32 aspect = static_cast<float32>(fbW) / static_cast<float32>(fbH);
        TEMatrix4 vp = ShaderLibrary::CreateOrthographicMatrix(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
        float32 quadSize = 1.45f * p.Zoom;
        TEMatrix4 xform = TEMatrix4::Scale(TEMatrix4(1.0f), TEVector(quadSize, quadSize, 1.0f));

        s_UberShader->Bind();
        s_UberShader->SetUniformMat4("u_Transform", xform);
        s_UberShader->SetUniformMat4("u_ViewProjection", vp);
        auto bc = p.BaseColor.GetValue();
        auto ec = p.EdgeColor.GetValue();
        s_UberShader->SetUniform4f("u_Color", TEVector4(bc.r, bc.g, bc.b, bc.a));
        s_UberShader->SetUniform4f("u_EdgeColor", TEVector4(ec.r, ec.g, ec.b, ec.a));
        s_UberShader->SetUniform1f("u_Time", p.Time);
        s_UberShader->SetUniform1f("u_Roughness", p.Roughness);
        s_UberShader->SetUniform1f("u_Metallic", p.Metallic);
        s_UberShader->SetUniform1f("u_EmissiveStrength", p.EmissiveStrength);
        s_UberShader->SetUniform1f("u_DissolveAmount", p.DissolveAmount);
        s_UberShader->SetUniform1f("u_EdgeWidth", p.EdgeWidth);
        s_UberShader->SetUniform1f("u_WaveSpeed", p.WaveSpeed);
        s_UberShader->SetUniform1f("u_LightAngle", p.LightAngle);
        s_UberShader->SetUniform1f("u_LightIntensity", p.LightIntensity);
        s_UberShader->SetUniform1i("u_ShapeType", p.ShapeType);
        s_UberShader->SetUniform1i("u_HasAlbedo", (p.AlbedoTex && p.AlbedoTex->GetRendererID() != 0) ? 1 : 0);
        s_UberShader->SetUniform1i("u_ProceduralMode", p.ProceduralMode);

        if (p.AlbedoTex && p.AlbedoTex->GetRendererID() != 0)
        {
            p.AlbedoTex->Bind(0);
            s_UberShader->SetUniform1i("u_AlbedoMap", 0);
        }

        s_QuadVAO->Bind();
        RenderCommand::DrawIndexed(s_QuadVAO->GetRendererID(), 6);
        s_QuadVAO->Unbind();
        s_UberShader->Unbind();
        s_FB->Unbind();

        uintptr_t texId = s_FB->GetColorAttachmentRendererID();
        if (texId != 0)
        {
            bool flipY =
                (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
            TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
            TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
            TimeGUI::Image(reinterpret_cast<TimeGUI::TimeGUITextureID>(texId), TEVector2(w, h), uv0, uv1);
            return;
        }
    }

    TimeGUI::Dummy(TEVector2(w, h));
}

static void DrawMaterialPreviewCanvas(const TEColor &baseColor, float32 roughness, const TERef<Texture> &tex,
                                      int32 shapeType, bool lightTester, float32 lightIntensity, float32 lightAngle,
                                      float32 zoom)
{
    MaterialGPUPreviewParams p;
    p.BaseColor = baseColor;
    p.AlbedoTex = tex;
    p.Roughness = roughness;
    p.ShapeType = shapeType;
    p.LightIntensity = lightTester ? lightIntensity : 0.65f;
    p.LightAngle = lightAngle;
    p.Zoom = zoom;
    DrawMaterialGPUPreview(p);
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
    inst->BindObject(m_ActiveMaterial.get(), "Material");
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
        CompileModuleScripts();
        CompilePreviewScript();
    }
}

void MaterialAssetEditor::CompileModuleScripts()
{
    m_ModuleScripts.Empty();
    if (!m_ActiveMaterial)
        return;

    m_ActiveMaterial->ClearModuleScripts();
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

        TScriptAsset asset(src);
        if (asset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->LoadFromAsset(asset);
            inst->BindObject(m_ActiveMaterial.get(), "Material");
            inst->SetPropertyValue("anim_speed", TScriptValue(1.5));
            inst->SetPropertyValue("intensity", TScriptValue(1.0));
            inst->SetPropertyValue("live_intensity", TScriptValue(1.0));
            inst->DispatchReady();
            m_ModuleScripts.Add(inst);
            m_ActiveMaterial->RegisterModuleScript(mods[i].GetStem(), inst);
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

void MaterialAssetEditor::OnRender(EditorTab &tab)
{
    (void)tab;
    if (!m_PreviewActive)
        return;

    uint32 vpW = 256;
    uint32 vpH = 220;
    MaterialGPUPreviewParams p;
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        vpW = m_PendingPreviewW < 64 ? 64 : m_PendingPreviewW;
        vpH = m_PendingPreviewH < 64 ? 64 : m_PendingPreviewH;
        p.BaseColor = m_CachedBaseColor;
        p.EdgeColor = m_CachedEdgeColor;
        p.AlbedoTex = m_CachedAlbedoTex;
        p.Time = m_CachedTime;
        p.Roughness = m_CachedRoughness;
        p.Metallic = m_CachedMetallic;
        p.EmissiveStrength = m_CachedEmissive;
        p.DissolveAmount = m_CachedDissolve;
        p.EdgeWidth = m_CachedEdgeWidth;
        p.WaveSpeed = m_CachedWaveSpeed;
        p.LightAngle = m_CachedLightAngle;
        p.LightIntensity = m_CachedLightIntensity;
        p.ShapeType = m_CachedShapeType;
        p.ProceduralMode = m_CachedProcMode;
        p.Zoom = m_CachedZoom;

        bool needsCreate = !m_PreviewFB;
        if (!needsCreate)
        {
            const auto &spec = m_PreviewFB->GetSpecification();
            if (spec.Width != vpW || spec.Height != vpH)
            {
                m_RetiredPreviewFB = m_PreviewFB;
                needsCreate = true;
            }
        }
        if (needsCreate)
        {
            FramebufferSpecification spec;
            spec.Width = vpW;
            spec.Height = vpH;
            spec.Attachments = {FramebufferTextureFormat::RGBA8};
            m_PreviewFB = Framebuffer::Create(spec);
        }
    }

    if (!m_PreviewShader)
        m_PreviewShader = ShaderLibrary::CreateMaterial2DUberShader();

    if (!m_PreviewQuadVAO)
    {
        m_PreviewQuadVAO = VertexArray::Create();
        float32 verts[12] = {-0.5f, -0.5f, 0.0f, 0.5f, -0.5f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, 0.5f, 0.0f};
        auto vb = VertexBuffer::Create(verts, sizeof(verts));
        vb->SetLayout({{ShaderDataType::Float3, "a_Position"}});
        uint32 indices[6] = {0, 1, 2, 2, 3, 0};
        auto ib = IndexBuffer::Create(indices, 6);
        m_PreviewQuadVAO->Bind();
        vb->Bind();
        m_PreviewQuadVAO->AddVertexBuffer(vb);
        m_PreviewQuadVAO->SetIndexBuffer(ib);
        m_PreviewQuadVAO->Unbind();
    }

    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        fb = m_PreviewFB;
    }
    if (!fb || !m_PreviewShader || !m_PreviewQuadVAO)
        return;

    fb->Bind();
    RenderCommand::SetViewport(0, 0, vpW, vpH);
    RenderCommand::SetClearColor(TEColor(0.08f, 0.09f, 0.11f, 1.0f));
    RenderCommand::Clear();
    RenderCommand::SetBlendMode(0);

    float32 aspect = static_cast<float32>(vpW) / static_cast<float32>(vpH);
    TEMatrix4 vp = ShaderLibrary::CreateOrthographicMatrix(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
    float32 quadSize = 1.45f * p.Zoom;
    TEMatrix4 xform = TEMatrix4::Scale(TEMatrix4(1.0f), TEVector(quadSize, quadSize, 1.0f));

    m_PreviewShader->Bind();
    m_PreviewShader->SetUniformMat4("u_Transform", xform);
    m_PreviewShader->SetUniformMat4("u_ViewProjection", vp);
    auto bc = p.BaseColor.GetValue();
    auto ec = p.EdgeColor.GetValue();
    m_PreviewShader->SetUniform4f("u_Color", TEVector4(bc.r, bc.g, bc.b, bc.a));
    m_PreviewShader->SetUniform4f("u_EdgeColor", TEVector4(ec.r, ec.g, ec.b, ec.a));
    m_PreviewShader->SetUniform1f("u_Time", p.Time);
    m_PreviewShader->SetUniform1f("u_Roughness", p.Roughness);
    m_PreviewShader->SetUniform1f("u_Metallic", p.Metallic);
    m_PreviewShader->SetUniform1f("u_EmissiveStrength", p.EmissiveStrength);
    m_PreviewShader->SetUniform1f("u_DissolveAmount", p.DissolveAmount);
    m_PreviewShader->SetUniform1f("u_EdgeWidth", p.EdgeWidth);
    m_PreviewShader->SetUniform1f("u_WaveSpeed", p.WaveSpeed);
    m_PreviewShader->SetUniform1f("u_LightAngle", p.LightAngle);
    m_PreviewShader->SetUniform1f("u_LightIntensity", p.LightIntensity);
    m_PreviewShader->SetUniform1i("u_ShapeType", p.ShapeType);
    m_PreviewShader->SetUniform1i("u_HasAlbedo", (p.AlbedoTex && p.AlbedoTex->GetRendererID() != 0) ? 1 : 0);
    m_PreviewShader->SetUniform1i("u_ProceduralMode", p.ProceduralMode);

    if (p.AlbedoTex && p.AlbedoTex->GetRendererID() != 0)
    {
        p.AlbedoTex->Bind(0);
        m_PreviewShader->SetUniform1i("u_AlbedoMap", 0);
    }

    m_PreviewQuadVAO->Bind();
    RenderCommand::DrawIndexed(m_PreviewQuadVAO->GetRendererID(), 6);
    m_PreviewQuadVAO->Unbind();
    m_PreviewShader->Unbind();
    fb->Unbind();
}

void MaterialAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureMaterialLoaded(tab);
    if (!m_ActiveMaterial)
        return;

    const float32 dt = 1.0f / 60.0f;
    m_PreviewTime += dt;
    m_ActiveMaterial->SetLiveTime(m_PreviewTime);
    if (m_PreviewScript)
    {
        m_PreviewScript->SetPropertyValue("time", TScriptValue(static_cast<double>(m_PreviewTime)));
        m_PreviewScript->DispatchUpdate(dt);
        TScriptValue liVal = m_PreviewScript->GetPropertyValue("live_intensity");
        if (liVal.type == EScriptValueType::Number)
            m_LiveIntensity = static_cast<float32>(liVal.numberVal);
    }

    // Tick attached MaterialModule TScripts and merge live outputs
    for (size_t i = 0; i < m_ModuleScripts.Num(); ++i)
    {
        if (!m_ModuleScripts[i])
            continue;
        m_ModuleScripts[i]->SetPropertyValue("time", TScriptValue(static_cast<double>(m_PreviewTime)));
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
    auto bc = m_ActiveMaterial->GetColor().GetValue();
    float32 mult = Clamp(m_LiveIntensity * collectionIntensityMult, 0.25f, 2.5f);

    MaterialGPUPreviewParams gp;
    gp.BaseColor = TEColor(Clamp(bc.r * mult, 0.0f, 1.0f), Clamp(bc.g * mult, 0.0f, 1.0f),
                           Clamp(bc.b * mult, 0.0f, 1.0f), bc.a);
    gp.EdgeColor = m_ActiveMaterial->GetColorParam("EdgeColor", TEColor(1.0f, 0.42f, 0.08f, 1.0f));
    gp.AlbedoTex = tex;
    gp.Time = m_PreviewTime;
    gp.Roughness = m_ActiveMaterial->GetFloat("Roughness", 0.35f);
    gp.Metallic = m_ActiveMaterial->GetFloat("Metallic", 0.0f);
    gp.EmissiveStrength = m_ActiveMaterial->GetFloat("EmissiveStrength", 1.0f) * mult;
    gp.DissolveAmount = m_ActiveMaterial->GetFloat("DissolveAmount", 0.0f);
    gp.EdgeWidth = m_ActiveMaterial->GetFloat("EdgeWidth", 0.08f);
    gp.WaveSpeed = m_ActiveMaterial->GetFloat("WaveSpeed",
                       m_ActiveMaterial->GetFloat("RippleSpeed",
                           m_ActiveMaterial->GetFloat("WindSpeed", 0.0f)));
    gp.LightAngle = m_LightAngle + sinf(m_PreviewTime * 0.8f) * 0.35f;
    gp.LightIntensity = m_LightTester ? (m_LightIntensity * mult) : 0.75f;
    gp.ShapeType = m_ShapeType;
    gp.Zoom = m_PreviewZoom;

    TEString matName = m_ActiveMaterial->GetName();
    if (matName.Contains("Proc_") || matName.Contains("Voronoi") || matName.Contains("Plasma"))
        gp.ProceduralMode = 1;
    else if (matName.Contains("Pixel"))
        gp.ProceduralMode = 2;
    else
        gp.ProceduralMode = 0;

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = (avail.y - 22.0f) > 64.0f ? (avail.y - 22.0f) : 180.0f;

    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_PreviewActive = true;
        m_PendingPreviewW = static_cast<uint32>(w);
        m_PendingPreviewH = static_cast<uint32>(h);
        m_CachedBaseColor = gp.BaseColor;
        m_CachedEdgeColor = gp.EdgeColor;
        m_CachedAlbedoTex = gp.AlbedoTex;
        m_CachedTime = gp.Time;
        m_CachedRoughness = gp.Roughness;
        m_CachedMetallic = gp.Metallic;
        m_CachedEmissive = gp.EmissiveStrength;
        m_CachedDissolve = gp.DissolveAmount;
        m_CachedEdgeWidth = gp.EdgeWidth;
        m_CachedWaveSpeed = gp.WaveSpeed;
        m_CachedLightAngle = gp.LightAngle;
        m_CachedLightIntensity = gp.LightIntensity;
        m_CachedShapeType = gp.ShapeType;
        m_CachedProcMode = gp.ProceduralMode;
        m_CachedZoom = gp.Zoom;
    }

    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        fb = m_PreviewFB;
    }
    uintptr_t texId = fb ? fb->GetColorAttachmentRendererID() : 0;
    if (texId != 0)
    {
        bool flipY =
            (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
        TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
        TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
        TimeGUI::Image(reinterpret_cast<TimeGUI::TimeGUITextureID>(texId), TEVector2(w, h), uv0, uv1);
    }
    else
    {
        TimeGUI::Dummy(TEVector2(w, h));
    }

    TimeGUI::Text("GPU UberShader | TScript: %s | Mods: %zu/%zu | MPCs: %d",
                  m_PreviewScript ? "LIVE" : "Idle",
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

bool MaterialInstanceAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min,
                                                const TEVector2 &max) const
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
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(min, max, true);

    auto c = inst->GetColor().GetValue();
    uint32 col = TimeGUI::ColorConvertFloat4ToU32(TEVector4(c.r, c.g, c.b, c.a));
    if (tex && tex->GetRendererID() != 0)
    {
        void *tid = reinterpret_cast<void *>(static_cast<uintptr_t>(tex->GetRendererID()));
        dl.AddImage(tid, min, max, TEVector2(0.0f, 0.0f), TEVector2(1.0f, 1.0f), col);
    }
    else
    {
        TEVector2 center((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        float32 r = ((max.x - min.x) < (max.y - min.y) ? (max.x - min.x) : (max.y - min.y)) * 0.38f;
        dl.AddCircleFilled(center, r, col, 32);
    }

    dl.PopClipRect();
    return true;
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
