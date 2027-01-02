#include "PreRequisites.h"
#include "UI/UIMaterialRenderer.hpp"
#include "AssetManager.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Framebuffer.hpp"
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialSerializer.hpp"
#include "Project/Project.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "RendererContext.hpp"
#include "Shader.hpp"
#include "ShaderLibrary.hpp"
#include "Texture.hpp"
#include "Utils/TEFileSystem.hpp"
#include "VertexArray.hpp"

struct CachedUIMaterialTarget
{
    TERef<Material> MaterialRef;
    TERef<Texture> AlbedoTex;
    TERef<Framebuffer> TargetFB;
    UITextureID CachedTextureID = 0;
    uint32_t BucketW = 0;
    uint32_t BucketH = 0;
    float LastRenderTime = -1.0f;
    bool IsAnimated = false;
    bool FailedLoad = false;
    bool GPUUnavailable = false;
    bool FlipY = false;
    TEColor FallbackColor = TEColor::White();
};

struct PendingUIMaterialRequest
{
    TEString MaterialPath;
    uint32_t BucketW = 64u;
    uint32_t BucketH = 64u;
    float ElapsedTime = 0.0f;
    float CornerRounding = 4.0f;
};

struct UIMaterialRendererState
{
    TEMutex Mutex;
    uint64_t Generation = 0;
    TEMap<TEString, CachedUIMaterialTarget> Cache;
    TEMap<TEString, PendingUIMaterialRequest> PendingRequests;
    TEArray<TERef<Framebuffer>> RetiredFBs;
    TEArray<TERef<Texture>> RetiredTextures;
    TEArray<TERef<VertexArray>> RetiredVAOs;
    TEArray<TERef<Shader>> RetiredShaders;
    TERef<Shader> UberShader;
    TERef<VertexArray> QuadVAO;
};

static UIMaterialRendererState &GetUIMatState()
{
    static UIMaterialRendererState s_State;
    return s_State;
}

static TEString ResolveUIAssetPath(const TEString &rawPath)
{
    if (rawPath.IsEmpty())
        return "";
    if (TEFileSystem::Exists(rawPath))
        return rawPath;
    if (auto proj = Project::GetActive())
    {
        const TEString projRel = proj->GetAssetDirectory() / rawPath;
        if (TEFileSystem::Exists(projRel))
            return projRel;
        const TEString rootRel = proj->GetProjectDirectory() / rawPath;
        if (TEFileSystem::Exists(rootRel))
            return rootRel;
    }
    const TEString resRel = TEString("Resources") / rawPath;
    if (TEFileSystem::Exists(resRel))
        return resRel;
    return rawPath;
}

static uint32_t QuantizeBucket(uint32_t px)
{
    if (px <= 64u)
        return 64u;
    if (px <= 128u)
        return 128u;
    if (px <= 256u)
        return 256u;
    if (px <= 512u)
        return 512u;
    return 1024u;
}

// RenderThread-only helper
static void EnsureQuadAndShader(TERef<Shader> &uberShader, TERef<VertexArray> &quadVAO)
{
    if (!uberShader)
        uberShader = ShaderLibrary::CreateMaterial2DUberShader();
    if (!quadVAO)
    {
        TERef<VertexArray> vao = VertexArray::Create();
        float32 verts[12] = {-0.5f, -0.5f, 0.0f, 0.5f, -0.5f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, 0.5f, 0.0f};
        auto vb = VertexBuffer::Create(verts, sizeof(verts));
        vb->SetLayout({{ShaderDataType::Float3, "a_Position"}});
        uint32 indices[6] = {0, 1, 2, 2, 3, 0};
        auto ib = IndexBuffer::Create(indices, 6);
        vao->Bind();
        vb->Bind();
        vao->AddVertexBuffer(vb);
        vao->SetIndexBuffer(ib);
        vao->Unbind();
        quadVAO = vao;
    }
}

// RenderThread-only helper
static TERef<Texture> LoadMaterialTexture(const TEString &texPath)
{
    if (texPath.IsEmpty())
        return nullptr;
    const TEString resolved = ResolveUIAssetPath(texPath);
    if (!TEFileSystem::Exists(resolved))
        return nullptr;
    if (AssetHandle h = AssetManager::LoadAsset(resolved); h != 0)
    {
        if (auto tex = AssetManager::GetAsset<Texture>(h))
            return tex;
    }
    return CreateRef<Texture>(resolved);
}

static bool LoadMaterialAssetFromDisk(const TEString &rawPath, TERef<Material> &outMat, TERef<Texture> &outAlbedo,
                                      TEColor &outFallbackColor, bool &outIsAnimated)
{
    outMat.reset();
    outAlbedo.reset();
    outFallbackColor = TEColor::White();
    outIsAnimated = false;

    const TEString resolved = ResolveUIAssetPath(rawPath);
    if (!TEFileSystem::Exists(resolved))
        return false;

    TERef<Material> mat = CreateRef<Material>();
    MaterialSerializer serializer(mat);
    if (!serializer.Deserialize(resolved))
    {
        // Try loading as MaterialInstance and promoting its parent + overrides
        MaterialInstance inst;
        if (MaterialSerializer::DeserializeInstance(resolved, inst) && !inst.GetParentPath().IsEmpty())
        {
            const TEString parentResolved = ResolveUIAssetPath(inst.GetParentPath());
            MaterialSerializer parentSer(mat);
            if (!parentSer.Deserialize(parentResolved))
                return false;

            const auto &overrides = inst.GetOverrides();
            for (size_t i = 0; i < overrides.Num(); ++i)
            {
                const auto &p = overrides[i];
                if (p.Type == EMaterialParamType::Float)
                    mat->SetFloat(p.Name, p.FloatVal);
                else if (p.Type == EMaterialParamType::Int)
                    mat->SetInt(p.Name, p.IntVal);
                else if (p.Type == EMaterialParamType::Bool)
                    mat->SetBool(p.Name, p.BoolVal);
                else if (p.Type == EMaterialParamType::Color)
                    mat->SetColorParam(p.Name, TEColor(p.Vec4Val.x, p.Vec4Val.y, p.Vec4Val.z, p.Vec4Val.w));
                else if (p.Type == EMaterialParamType::Texture)
                    mat->SetTexture(p.Name, p.TexturePath, p.TextureSlot);
            }
        }
        else
        {
            return false;
        }
    }

    outMat = mat;
    outFallbackColor = mat->GetColor();
    outIsAnimated = (mat->GetEvalMode() == EMaterialEvalMode::Hybrid || mat->HasActiveScript() ||
                     mat->HasParam("ScanlineSpeed") || mat->HasParam("WaveSpeed"));

    if (RendererAPI::GetAPI() != GraphicsAPI::None && RendererContext::GetNativeWindow() != nullptr)
    {
        const TEString albedoPath = mat->GetTexturePath("AlbedoMap");
        if (!albedoPath.IsEmpty())
            outAlbedo = LoadMaterialTexture(albedoPath);
    }
    return true;
}

UIMaterialRenderResult UIMaterialRenderer::Render(const TEString &materialPath, uint32_t targetW, uint32_t targetH,
                                                  float elapsedTimeSeconds, const TEColor &tint, float cornerRounding)
{
    UIMaterialRenderResult result;
    result.FallbackColor = tint;
    if (materialPath.IsEmpty())
        return result;

    const uint32_t bw = QuantizeBucket(targetW);
    const uint32_t bh = QuantizeBucket(targetH);

    auto &state = GetUIMatState();
    TELockGuard<TEMutex> lock(state.Mutex);

    const CachedUIMaterialTarget *entry = state.Cache.Find(materialPath);
    if (!entry)
    {
        PendingUIMaterialRequest &req = state.PendingRequests[materialPath];
        req.MaterialPath = materialPath;
        req.BucketW = bw;
        req.BucketH = bh;
        req.ElapsedTime = elapsedTimeSeconds;
        req.CornerRounding = cornerRounding;
        return result;
    }

    if (entry->FailedLoad || !entry->MaterialRef)
        return result;

    const TEColor bc = entry->FallbackColor;
    result.FallbackColor = TEColor(bc.r * tint.r, bc.g * tint.g, bc.b * tint.b, bc.a * tint.a);

    if (entry->CachedTextureID != 0)
    {
        result.Texture = entry->CachedTextureID;
        result.FlipY = entry->FlipY;
        result.UVMin = result.FlipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
        result.UVMax = result.FlipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
    }

    if (RendererAPI::GetAPI() != GraphicsAPI::None && !entry->GPUUnavailable)
    {
        const bool needsAlloc = (entry->CachedTextureID == 0 || entry->BucketW != bw || entry->BucketH != bh);
        const bool needsAnim = (entry->IsAnimated && Abs(elapsedTimeSeconds - entry->LastRenderTime) > 0.015f);
        if (needsAlloc || needsAnim)
        {
            PendingUIMaterialRequest &req = state.PendingRequests[materialPath];
            req.MaterialPath = materialPath;
            req.BucketW = bw;
            req.BucketH = bh;
            req.ElapsedTime = elapsedTimeSeconds;
            req.CornerRounding = cornerRounding;
        }
    }

    return result;
}

bool UIMaterialRenderer::FlushPendingRenders()
{
    auto &state = GetUIMatState();
    TEArray<TERef<Framebuffer>> retiredFBs;
    TEArray<TERef<Texture>> retiredTextures;
    TEArray<TERef<VertexArray>> retiredVAOs;
    TEArray<TERef<Shader>> retiredShaders;
    TEArray<PendingUIMaterialRequest> requests;
    TERef<Shader> uberShader;
    TERef<VertexArray> quadVAO;
    uint64_t snapGeneration = 0;

    {
        TELockGuard<TEMutex> lock(state.Mutex);
        retiredFBs = TEMove(state.RetiredFBs);
        retiredTextures = TEMove(state.RetiredTextures);
        retiredVAOs = TEMove(state.RetiredVAOs);
        retiredShaders = TEMove(state.RetiredShaders);
        snapGeneration = state.Generation;
        uberShader = state.UberShader;
        quadVAO = state.QuadVAO;

        state.PendingRequests.ForEach([&requests](const TEString &, const PendingUIMaterialRequest &req)
                                      { requests.Add(req); });
        state.PendingRequests.Clear();
    }

    // Destroy retired GPU resources strictly on RenderThread outside mutex.
    retiredFBs.Clear();
    retiredTextures.Clear();
    retiredVAOs.Clear();
    retiredShaders.Clear();

    if (requests.IsEmpty())
        return false;

    const GraphicsAPI api = RendererAPI::GetAPI();
    const bool hasGPU = (api != GraphicsAPI::None && RendererContext::GetNativeWindow() != nullptr);
    const bool flipY = (api == GraphicsAPI::OpenGL || api == GraphicsAPI::OpenGLES);
    bool anyUpdated = false;
    bool createdSharedResources = false;

    for (size_t i = 0; i < requests.Num(); ++i)
    {
        const PendingUIMaterialRequest &req = requests[i];
        TERef<Material> mat;
        TERef<Texture> albedoTex;
        TERef<Framebuffer> targetFB;
        uint32_t curBucketW = 0;
        uint32_t curBucketH = 0;
        bool isAnimated = false;
        bool failedLoad = false;
        bool loadedNow = false;
        TEColor fallbackColor = TEColor::White();

        {
            TELockGuard<TEMutex> lock(state.Mutex);
            if (state.Generation != snapGeneration)
                break;
            if (const CachedUIMaterialTarget *existing = state.Cache.Find(req.MaterialPath))
            {
                mat = existing->MaterialRef;
                albedoTex = existing->AlbedoTex;
                targetFB = existing->TargetFB;
                curBucketW = existing->BucketW;
                curBucketH = existing->BucketH;
                isAnimated = existing->IsAnimated;
                failedLoad = existing->FailedLoad;
                fallbackColor = existing->FallbackColor;
            }
        }

        if (failedLoad)
            continue;

        if (!mat)
        {
            if (!LoadMaterialAssetFromDisk(req.MaterialPath, mat, albedoTex, fallbackColor, isAnimated))
            {
                TELockGuard<TEMutex> lock(state.Mutex);
                if (state.Generation == snapGeneration)
                {
                    CachedUIMaterialTarget &dst = state.Cache[req.MaterialPath];
                    dst.FailedLoad = true;
                }
                continue;
            }
            loadedNow = true;
        }

        if (!hasGPU)
        {
            TELockGuard<TEMutex> lock(state.Mutex);
            if (state.Generation == snapGeneration)
            {
                CachedUIMaterialTarget &dst = state.Cache[req.MaterialPath];
                dst.MaterialRef = mat;
                dst.FallbackColor = fallbackColor;
                dst.IsAnimated = isAnimated;
                dst.FailedLoad = false;
                dst.GPUUnavailable = (RendererContext::GetNativeWindow() == nullptr);
            }
            if (loadedNow)
                anyUpdated = true;
            continue;
        }

        const bool hadShared = (uberShader != nullptr && quadVAO != nullptr);
        EnsureQuadAndShader(uberShader, quadVAO);
        if (!hadShared && (uberShader || quadVAO))
            createdSharedResources = true;
        if (!uberShader || !quadVAO)
            continue;

        const bool needsAlloc = (!targetFB || curBucketW != req.BucketW || curBucketH != req.BucketH);
        if (needsAlloc)
        {
            FramebufferSpecification spec;
            spec.Width = req.BucketW;
            spec.Height = req.BucketH;
            spec.Attachments = {FramebufferTextureFormat::RGBA8};
            targetFB = Framebuffer::Create(spec);
            curBucketW = req.BucketW;
            curBucketH = req.BucketH;
        }

        if (!targetFB || targetFB->GetColorAttachmentRendererID() == 0)
        {
            TELockGuard<TEMutex> lock(state.Mutex);
            if (state.Generation == snapGeneration)
            {
                CachedUIMaterialTarget &dst = state.Cache[req.MaterialPath];
                dst.MaterialRef = mat;
                dst.FallbackColor = fallbackColor;
                dst.IsAnimated = isAnimated;
                dst.FailedLoad = false;
                dst.GPUUnavailable = (RendererContext::GetNativeWindow() == nullptr);
            }
            if (loadedNow)
                anyUpdated = true;
            continue;
        }

        targetFB->Bind();
        RenderCommand::SetViewport(0, 0, curBucketW, curBucketH);
        RenderCommand::SetClearColor(TEColor(0.0f, 0.0f, 0.0f, 0.0f));
        RenderCommand::Clear();
        RenderCommand::SetBlendMode(1);

        const float32 aspect = static_cast<float32>(curBucketW) / static_cast<float32>(curBucketH);
        const TEMatrix4 vp = ShaderLibrary::CreateOrthographicMatrix(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
        const TEMatrix4 xform = TEMatrix4::Scale(TEMatrix4(1.0f), TEVector(2.0f * aspect, 2.0f, 1.0f));

        const TEColor baseCol = mat->GetColor();
        const TEColor edgeCol = mat->GetColorParam("EdgeColor", TEColor(baseCol.r, baseCol.g, baseCol.b, 1.0f));
        const float32 roughness = mat->GetFloat("Roughness", 0.35f);
        const float32 metallic = mat->GetFloat("Metallic", 0.0f);
        const float32 emissive = mat->GetFloat("EmissiveStrength", mat->GetFloat("BorderHighlight", 1.0f));
        const float32 dissolve = mat->GetFloat("DissolveAmount", 0.0f);
        const float32 edgeWidth = mat->GetFloat("EdgeWidth", 0.08f);
        const float32 waveSpeed = mat->GetFloat("WaveSpeed", mat->GetFloat("ScanlineSpeed", 0.0f));

        uberShader->Bind();
        uberShader->SetUniformMat4("u_Transform", xform);
        uberShader->SetUniformMat4("u_ViewProjection", vp);
        uberShader->SetUniform4f("u_Color", TEVector4(baseCol.r, baseCol.g, baseCol.b, baseCol.a));
        uberShader->SetUniform4f("u_EdgeColor", TEVector4(edgeCol.r, edgeCol.g, edgeCol.b, edgeCol.a));
        uberShader->SetUniform1f("u_Time", req.ElapsedTime);
        uberShader->SetUniform1f("u_Roughness", roughness);
        uberShader->SetUniform1f("u_Metallic", metallic);
        uberShader->SetUniform1f("u_EmissiveStrength", emissive);
        uberShader->SetUniform1f("u_DissolveAmount", dissolve);
        uberShader->SetUniform1f("u_EdgeWidth", edgeWidth);
        uberShader->SetUniform1f("u_WaveSpeed", waveSpeed);
        uberShader->SetUniform1f("u_LightAngle", 0.7f);
        uberShader->SetUniform1f("u_LightIntensity", 1.15f);
        uberShader->SetUniform1i("u_ShapeType", (req.CornerRounding > 1.0f) ? 2 : 0);
        const bool hasAlbedo = (albedoTex && albedoTex->GetRendererID() != 0);
        uberShader->SetUniform1i("u_HasAlbedo", hasAlbedo ? 1 : 0);
        uberShader->SetUniform1i("u_ProceduralMode", mat->HasParam("ScanlineSpeed") ? 1 : 0);

        if (hasAlbedo)
        {
            albedoTex->Bind(0);
            uberShader->SetUniform1i("u_AlbedoMap", 0);
        }

        quadVAO->Bind();
        RenderCommand::DrawIndexed(quadVAO->GetRendererID(), 6);
        quadVAO->Unbind();
        uberShader->Unbind();
        targetFB->Unbind();

        const UITextureID texID = static_cast<UITextureID>(targetFB->GetColorAttachmentRendererID());

        TELockGuard<TEMutex> lock(state.Mutex);
        if (state.Generation != snapGeneration)
            break;

        CachedUIMaterialTarget &dst = state.Cache[req.MaterialPath];
        dst.MaterialRef = mat;
        dst.AlbedoTex = albedoTex;
        dst.TargetFB = targetFB;
        dst.CachedTextureID = texID;
        dst.BucketW = curBucketW;
        dst.BucketH = curBucketH;
        dst.LastRenderTime = req.ElapsedTime;
        dst.IsAnimated = isAnimated;
        dst.FailedLoad = false;
        dst.FlipY = flipY;
        dst.FallbackColor = fallbackColor;
        anyUpdated = true;
    }

    if (createdSharedResources)
    {
        TELockGuard<TEMutex> lock(state.Mutex);
        if (state.Generation == snapGeneration)
        {
            if (!state.UberShader)
                state.UberShader = uberShader;
            if (!state.QuadVAO)
                state.QuadVAO = quadVAO;
        }
    }

    return anyUpdated;
}

void UIMaterialRenderer::ClearCaches()
{
    auto &state = GetUIMatState();
    TELockGuard<TEMutex> lock(state.Mutex);
    ++state.Generation;

    state.Cache.ForEach(
        [&state](const TEString &, CachedUIMaterialTarget &entry)
        {
            if (entry.TargetFB)
                state.RetiredFBs.Add(TEMove(entry.TargetFB));
            if (entry.AlbedoTex)
                state.RetiredTextures.Add(TEMove(entry.AlbedoTex));
        });
    state.Cache.Clear();
    state.PendingRequests.Clear();

    if (state.QuadVAO)
        state.RetiredVAOs.Add(TEMove(state.QuadVAO));
    if (state.UberShader)
        state.RetiredShaders.Add(TEMove(state.UberShader));
}
