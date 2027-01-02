#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Framebuffer.hpp"
#include "ParticleEmitterComponent.hpp"
#include "ParticleFXAsset.hpp"
#include "ParticleModuleAsset.hpp"
#include "ParticleParamCollectionAsset.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "Threading/Threading.hpp"
#include "TimeGUI.hpp"

struct PfxCachedThumbnail
{
    bool Valid = false;
    EParticleRenderMode RenderMode = EParticleRenderMode::GlowCircle;
    EParticleBlendMode BlendMode = EParticleBlendMode::Additive;
    TEColor ColorStart = TEColor(1.0f, 0.6f, 0.1f, 1.0f);
    TEColor ColorEnd = TEColor(1.0f, 0.1f, 0.1f, 0.0f);
    float32 VortexStrength = 0.0f;
    float32 FunnelSlope = 0.0f;
    int32 FlipBookCols = 1;
    int32 FlipBookRows = 1;
    TEString TexturePath;
    TEString SourceDir;
};

struct ParticleFXTabState
{
    ParticleEmitter Emitter;
    TEString LoadedPath;
    bool SimPlaying = true;
    bool AutoBurstPreview = true;
    float32 AutoBurstTimer = 0.0f;
    int32 QualityIdx = 4; // Auto
    int32 SimModeIdx = 0; // Auto
    float32 PreviewZoom = 1.0f;
    TEMutex PreviewMutex;
    TERef<Framebuffer> PreviewFB;
    TERef<Framebuffer> RetiredPreviewFB;
    TERef<Renderer2D> PreviewRenderer;
    uint32 PendingPreviewW = 0;
    uint32 PendingPreviewH = 0;
    bool PreviewActive = false;
    bool PreviewDrawnSinceRender = false;
    uint32 InactivePreviewTicks = 0;
    uint32 CachedChainedCount = 0;
    uint32 CachedPhysCount = 0;
};

static TEMap<TEString, TERef<ParticleFXTabState>> &GetParticleFXTabStates()
{
    static TEMap<TEString, TERef<ParticleFXTabState>> s_States;
    return s_States;
}

static TEMap<TEString, PfxCachedThumbnail> &GetParticleFXThumbCache()
{
    static TEMap<TEString, PfxCachedThumbnail> s_Cache;
    return s_Cache;
}

static uint64 s_ParticleFXThumbRegGen = 0;

static TEMap<TEString, int32> &GetParticleModuleStages()
{
    static TEMap<TEString, int32> s_Stages;
    return s_Stages;
}

static ParticleFXTabState &GetOrCreateParticleFXTabState(const TEString &assetPath)
{
    TEMap<TEString, TERef<ParticleFXTabState>> &map = GetParticleFXTabStates();
    if (TERef<ParticleFXTabState> *found = map.Find(assetPath); found && *found)
        return **found;
    TERef<ParticleFXTabState> st = CreateRef<ParticleFXTabState>();
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_SampleSparks";
    cfg.SpawnRate = 60.0f;
    cfg.LifetimeMin = 0.8f;
    cfg.LifetimeMax = 1.6f;
    cfg.InitialVelocity = TEVector2(0.0f, 120.0f);
    cfg.VelocitySpread = 45.0f;
    cfg.Gravity = TEVector2(0.0f, -98.0f);
    cfg.SizeStart = 12.0f;
    cfg.SizeEnd = 2.0f;
    cfg.ColorStart = TEColor(1.0f, 0.6f, 0.1f, 1.0f);
    cfg.ColorEnd = TEColor(1.0f, 0.1f, 0.1f, 0.0f);
    st->Emitter.Configure(cfg);
    map[assetPath] = st;
    return *st;
}

static TEString NormalizePortableAssetPath(const TEString &rawPath)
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
    return ParticleEmitter::StripLeadingAssetsPrefix(clean);
}

static bool DrawPortableAssetPicker(const TEString &label, TEString &assetPath, const char *expectedType)
{
    if (EditorUtils::DrawAssetPathPicker(label, assetPath, expectedType, nullptr))
    {
        assetPath = NormalizePortableAssetPath(assetPath);
        return true;
    }
    return false;
}

static uint32 CountParticlesRecursive(const ParticleEmitter &emitter)
{
    uint32 total = emitter.GetParticles().GetCount();
    const auto &sp = emitter.GetSpawnSubEmitters();
    for (size_t i = 0; i < sp.Num(); ++i)
        if (sp[i])
            total += CountParticlesRecursive(*sp[i]);
    const auto &de = emitter.GetDeathSubEmitters();
    for (size_t i = 0; i < de.Num(); ++i)
        if (de[i])
            total += CountParticlesRecursive(*de[i]);
    const auto &co = emitter.GetCollisionSubEmitters();
    for (size_t i = 0; i < co.Num(); ++i)
        if (co[i])
            total += CountParticlesRecursive(*co[i]);
    const auto &ev = emitter.GetCustomEventSubEmitters();
    for (size_t i = 0; i < ev.Num(); ++i)
        if (ev[i])
            total += CountParticlesRecursive(*ev[i]);
    return total;
}

static TEString FindMissingTextureRecursive(const ParticleEmitter &emitter, const TEString &fallbackSourceDir)
{
    const auto &cfg = emitter.GetConfig();
    const TEString &srcDir = emitter.GetSourceDir().IsEmpty() ? fallbackSourceDir : emitter.GetSourceDir();
    if (cfg.RenderMode == EParticleRenderMode::TexturedQuad)
    {
        if (cfg.TexturePath.IsEmpty())
            return cfg.Name + " (no TexturePath set)";
        if (!ParticleFXSystem::ResolveTexture(cfg.TexturePath, srcDir))
            return cfg.Name + ": " + cfg.TexturePath;
    }
    const auto &sp = emitter.GetSpawnSubEmitters();
    for (size_t i = 0; i < sp.Num(); ++i)
        if (sp[i])
        {
            TEString m = FindMissingTextureRecursive(*sp[i], srcDir);
            if (!m.IsEmpty())
                return m;
        }
    const auto &de = emitter.GetDeathSubEmitters();
    for (size_t i = 0; i < de.Num(); ++i)
        if (de[i])
        {
            TEString m = FindMissingTextureRecursive(*de[i], srcDir);
            if (!m.IsEmpty())
                return m;
        }
    const auto &co = emitter.GetCollisionSubEmitters();
    for (size_t i = 0; i < co.Num(); ++i)
        if (co[i])
        {
            TEString m = FindMissingTextureRecursive(*co[i], srcDir);
            if (!m.IsEmpty())
                return m;
        }
    const auto &ev = emitter.GetCustomEventSubEmitters();
    for (size_t i = 0; i < ev.Num(); ++i)
        if (ev[i])
        {
            TEString m = FindMissingTextureRecursive(*ev[i], srcDir);
            if (!m.IsEmpty())
                return m;
        }
    return "";
}

static TEString CreateParticleFXDefaultTemplate(const TEString &name)
{
    return "ParticleFX: " + name +
           "\n"
           "MaxParticles: 512\n"
           "SpawnRate: 60.0\n"
           "LifetimeMin: 0.8\n"
           "LifetimeMax: 1.6\n"
           "SizeStart: 12.0\n"
           "SizeEnd: 2.0\n"
           "Gravity: 0.0 -98.0\n"
           "InitialVelocity: 0.0 120.0\n"
           "VelocitySpread: 45.0\n"
           "---TSCRIPT---\n"
           "// ParticleFX TScript\n"
           "on_ready() {\n"
           "}\n";
}

static bool DrawParticleFXThumbnail(UIDrawList &dl, const TEString &assetPath, const TEVector2 &min,
                                    const TEVector2 &max)
{
    TEMap<TEString, PfxCachedThumbnail> &cache = GetParticleFXThumbCache();
    uint64 regGen = AssetRegistry::GetGeneration();
    if (regGen != s_ParticleFXThumbRegGen)
    {
        s_ParticleFXThumbRegGen = regGen;
        TEArray<TEString> stale;
        for (const auto &kv : cache)
        {
            if (!kv.second.Valid)
                stale.Add(kv.first);
        }
        for (size_t i = 0; i < stale.Num(); ++i)
            cache.Remove(stale[i]);
    }

    PfxCachedThumbnail info;
    if (PfxCachedThumbnail *found = cache.Find(assetPath))
    {
        info = *found;
    }
    else
    {
        ParticleFXAsset probe;
        if (ParticleFXAsset::LoadFromFile(probe, assetPath))
        {
            info.Valid = true;
            info.RenderMode = probe.Config.RenderMode;
            info.BlendMode = probe.Config.BlendMode;
            info.ColorStart = probe.Config.ColorStart;
            info.ColorEnd = probe.Config.ColorEnd;
            info.VortexStrength = probe.Config.VortexStrength;
            info.FunnelSlope = probe.Config.FunnelSlope;
            info.FlipBookCols = static_cast<int32>(probe.Config.FlipBookGrid.x);
            info.FlipBookRows = static_cast<int32>(probe.Config.FlipBookGrid.y);
            info.TexturePath = probe.Config.TexturePath;
            info.SourceDir = assetPath.GetParentPath();
        }
        cache[assetPath] = info;
    }

    if (!info.Valid)
        return false;

    dl.AddRectFilled(min, max, TEColor::FromRGBA8(18, 16, 22, 255), 5.0f);
    dl.PushClipRect(min, max);

    const float32 w = max.x - min.x;
    const float32 h = max.y - min.y;
    const float32 cx = min.x + w * 0.5f;
    const float32 by = max.y - h * 0.16f;
    auto cs = info.ColorStart.GetValue();
    auto ce = info.ColorEnd.GetValue();

    auto mixCol = [&](float32 t, float32 alphaScale) -> TEColor
    {
        float32 r = Clamp(cs.r + (ce.r - cs.r) * t, 0.0f, 1.0f);
        float32 g = Clamp(cs.g + (ce.g - cs.g) * t, 0.0f, 1.0f);
        float32 b = Clamp(cs.b + (ce.b - cs.b) * t, 0.0f, 1.0f);
        float32 a = Clamp((cs.a + (ce.a - cs.a) * t) * alphaScale, 0.0f, 1.0f);
        return TEColor(r, g, b, a);
    };

    if (info.RenderMode == EParticleRenderMode::TexturedQuad && !info.TexturePath.IsEmpty())
    {
        TERef<Texture> tex = ParticleFXSystem::ResolveTexture(info.TexturePath, info.SourceDir);
        if (tex && tex->GetRendererID() != 0)
        {
            const float32 uvMaxX = (info.FlipBookCols > 1) ? (1.0f / static_cast<float32>(info.FlipBookCols)) : 1.0f;
            const float32 uvMaxY = (info.FlipBookRows > 1) ? (1.0f / static_cast<float32>(info.FlipBookRows)) : 1.0f;
            // Draw 3 soft layered sprites representing rising emission
            for (int i = 2; i >= 0; --i)
            {
                float32 t = static_cast<float32>(i) * 0.35f;
                float32 r = w * (0.30f + t * 0.14f);
                float32 cy = by - h * (0.18f + t * 0.42f);
                float32 ox = (i == 1 ? -w * 0.08f : (i == 2 ? w * 0.07f : 0.0f));
                dl.AddImage(tex->GetRendererID(), TEVector2(cx + ox - r, cy - r), TEVector2(cx + ox + r, cy + r),
                            TEVector2(0.0f, 0.0f), TEVector2(uvMaxX, uvMaxY), mixCol(t, i == 0 ? 1.0f : 0.65f));
            }
            dl.PopClipRect();
            return true;
        }
    }

    if (Abs(info.VortexStrength) > 0.5f || info.RenderMode == EParticleRenderMode::Ribbon)
    {
        // Stylized swirling vortex funnel preview
        for (int i = 0; i < 10; ++i)
        {
            float32 t = static_cast<float32>(i) / 9.0f;
            float32 y = by - t * h * 0.72f;
            float32 rx = w * (0.08f + t * 0.34f);
            float32 x0 = cx - rx;
            float32 x1 = cx + rx;
            float32 thick = 2.0f + t * 2.5f;
            dl.AddLine(TEVector2(x0, y + (i % 2 == 0 ? 2.0f : -2.0f)), TEVector2(x1, y - (i % 2 == 0 ? 2.0f : -2.0f)),
                       mixCol(t, 0.85f), thick);
        }
    }
    else if (info.RenderMode == EParticleRenderMode::Streak)
    {
        // Glowing angled streak sparks preview
        for (int i = 0; i < 6; ++i)
        {
            float32 t = static_cast<float32>(i) / 5.0f;
            float32 sx = min.x + w * (0.20f + t * 0.55f);
            float32 sy = by - h * (0.12f + (i % 3) * 0.24f);
            dl.AddLine(TEVector2(sx, sy), TEVector2(sx + w * 0.14f, sy - h * 0.18f), mixCol(t * 0.6f, 0.95f), 2.2f);
        }
    }
    else
    {
        // Layered plume/glow silhouette
        for (int i = 4; i >= 0; --i)
        {
            float32 t = static_cast<float32>(i) / 4.0f;
            float32 cy = by - t * h * 0.56f;
            float32 rad = w * (0.24f - t * 0.08f);
            float32 ox = ((i % 2 == 0) ? -1.0f : 1.0f) * w * 0.04f * t;
            dl.AddCircleFilled(TEVector2(cx + ox, cy), rad * 1.45f, mixCol(t, 0.25f));
            dl.AddCircleFilled(TEVector2(cx + ox, cy), rad, mixCol(t, 0.85f));
        }
    }

    dl.PopClipRect();
    return true;
}

static ParticleFXTabState &EnsurePfxLoaded(AssetEditorTabComponent &tab)
{
    ParticleFXTabState &ps = GetOrCreateParticleFXTabState(tab.AssetPath);
    if (!tab.AssetPath.IsEmpty() && ps.LoadedPath != tab.AssetPath)
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.LoadedPath = tab.AssetPath;
        ps.Emitter.LoadFromFile(tab.AssetPath);
        if (ps.Emitter.GetConfig().WarmupTime > 0.0f)
            ps.Emitter.Warmup(ps.Emitter.GetConfig().WarmupTime);
        ps.SimModeIdx = static_cast<int32>(ps.Emitter.GetConfig().SimMode);
    }
    return ps;
}

static void PfxOnDrawToolbar(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    ParticleFXTabState &ps = EnsurePfxLoaded(tab);

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button(ps.SimPlaying ? "Pause" : "Play"))
        ps.SimPlaying = !ps.SimPlaying;

    if (TimeGUI::Button("Burst (+32)"))
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.Emitter.EmitBurst(32, TEVector2(0.0f, 0.0f));
    }

    if (TimeGUI::Button("Reset"))
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.Emitter.Reset();
        if (ps.Emitter.GetConfig().WarmupTime > 0.0f)
            ps.Emitter.Warmup(ps.Emitter.GetConfig().WarmupTime);
    }

    TEArray<TEString> qualItems = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    if (TimeGUI::Combo("##PfxQual", &ps.QualityIdx, qualItems, UIDimension::Px(130.0f)))
        ParticleEmitter::SetGlobalQualityTier(static_cast<EParticleQualityTier>(ps.QualityIdx));

    TEArray<TEString> simItems = {"Auto", "CPU", "GPU", "Hybrid"};
    if (TimeGUI::Combo("##PfxSim", &ps.SimModeIdx, simItems, UIDimension::Px(100.0f)))
        ps.Emitter.GetConfig().SimMode = static_cast<EParticleSimMode>(ps.SimModeIdx);

    if (ps.Emitter.GetConfig().SpawnRate <= 0.001f)
        TimeGUI::Checkbox("Auto-Burst", &ps.AutoBurstPreview);
    TimeGUI::EndRow();
}

static void PfxOnRender(AssetEditorTabComponent &tab)
{
    TERef<ParticleFXTabState> *found = GetParticleFXTabStates().Find(tab.AssetPath);
    if (!found || !*found)
        return;
    ParticleFXTabState &ps = **found;
    if (tab.AssetPath.IsEmpty() || ps.LoadedPath != tab.AssetPath)
        return;

    uint32 vpW = 0;
    uint32 vpH = 0;
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        if (!ps.PreviewActive)
            return;
        if (ps.PreviewDrawnSinceRender)
        {
            ps.PreviewDrawnSinceRender = false;
            ps.InactivePreviewTicks = 0;
        }
        else
        {
            if (++ps.InactivePreviewTicks >= 60u)
            {
                ps.PreviewFB.Reset();
                ps.RetiredPreviewFB.Reset();
                ps.PreviewActive = false;
                ps.InactivePreviewTicks = 0;
            }
            return;
        }
        vpW = ps.PendingPreviewW;
        vpH = ps.PendingPreviewH;
    }
    if (vpW < 4 || vpH < 4)
        return;

    ps.RetiredPreviewFB.Reset();

    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        bool needsCreate = !ps.PreviewFB;
        if (!needsCreate)
        {
            const auto &spec = ps.PreviewFB->GetSpecification();
            if (spec.Width != vpW || spec.Height != vpH)
            {
                ps.RetiredPreviewFB = ps.PreviewFB;
                needsCreate = true;
            }
        }
        if (needsCreate)
        {
            FramebufferSpecification spec;
            spec.Width = vpW;
            spec.Height = vpH;
            spec.Attachments = {FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::RED_INTEGER,
                                FramebufferTextureFormat::Depth};
            ps.PreviewFB = Framebuffer::Create(spec);
        }
        fb = ps.PreviewFB;
    }
    if (!ps.PreviewRenderer)
        ps.PreviewRenderer = Renderer2D::Create();

    if (!fb || !ps.PreviewRenderer)
        return;

    const float32 zoom = Max(0.2f, ps.PreviewZoom);
    const float32 halfW = (static_cast<float32>(vpW) * 0.5f) / zoom;
    const float32 bottom = -(static_cast<float32>(vpH) * 0.22f) / zoom;
    const float32 top = (static_cast<float32>(vpH) * 0.78f) / zoom;
    const TEMatrix4 viewProj = TEMatrix4::Ortho(-halfW, halfW, bottom, top, -10.0f, 10.0f);

    fb->Bind();
    RenderCommand::SetBlendMode(0);
    RenderCommand::SetClearColor(TEVector4(0.055f, 0.050f, 0.068f, 1.0f));
    RenderCommand::Clear();

    ps.PreviewRenderer->BeginFrame(viewProj);
    ps.PreviewRenderer->DrawLine(TEVector2(-halfW, 0.0f), TEVector2(halfW, 0.0f), 1.0f / zoom,
                                 TEColor(0.22f, 0.26f, 0.34f, 0.55f));
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        const TEString &srcDir =
            ps.Emitter.GetSourceDir().IsEmpty() ? tab.AssetPath.GetParentPath() : ps.Emitter.GetSourceDir();
        ParticleEmitterComponent::DrawEmitterRecursive(ps.PreviewRenderer.get(), TEVector2(0.0f, 0.0f), 1.0f,
                                                       ps.Emitter, srcDir);
    }
    ps.PreviewRenderer->EndFrame();
    ps.PreviewRenderer->Flush();
    RenderCommand::SetBlendMode(0);
    fb->Unbind();
}

static void PfxOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    ParticleFXTabState &ps = EnsurePfxLoaded(tab);

    constexpr float32 dt = 1.0f / 60.0f;
    uint32 mainCount = 0;
    uint32 totalCount = 0;
    uint32 capacity = 0;
    uint32 physCount = 0;
    TEString missingTex;
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        if (ps.SimPlaying)
        {
            if (ps.AutoBurstPreview && ps.Emitter.GetConfig().SpawnRate <= 0.001f &&
                ps.Emitter.GetConfig().BurstList.IsEmpty())
            {
                ps.AutoBurstTimer += dt;
                if (ps.AutoBurstTimer >= 0.55f)
                {
                    ps.AutoBurstTimer = 0.0f;
                    ps.Emitter.EmitBurst(16, TEVector2(0.0f, 0.0f));
                }
            }
            ps.Emitter.Tick(dt, TEVector2(0.0f, 0.0f));
        }
        mainCount = ps.Emitter.GetParticles().GetCount();
        totalCount = CountParticlesRecursive(ps.Emitter);
        capacity = ps.Emitter.GetParticles().GetCapacity();
        physCount = ps.Emitter.GetPhysicsBodyCount();
        missingTex = FindMissingTextureRecursive(ps.Emitter, tab.AssetPath.GetParentPath());
    }

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = (avail.y - 22.0f) > 64.0f ? (avail.y - 22.0f) : 140.0f;

    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.PreviewActive = true;
        ps.PreviewDrawnSinceRender = true;
        ps.PendingPreviewW = static_cast<uint32>(w);
        ps.PendingPreviewH = static_cast<uint32>(h);
    }

    TimeGUIDrawList dl = TimeGUI::GetDrawList();

    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        fb = ps.PreviewFB;
    }
    uintptr_t texId = fb ? fb->GetColorAttachmentRendererID() : 0;
    if (texId != 0)
    {
        bool flipY = (RendererAPI::GetAPI() == GraphicsAPI::OpenGL || RendererAPI::GetAPI() == GraphicsAPI::OpenGLES);
        TEVector2 uv0 = flipY ? TEVector2(0.0f, 1.0f) : TEVector2(0.0f, 0.0f);
        TEVector2 uv1 = flipY ? TEVector2(1.0f, 0.0f) : TEVector2(1.0f, 1.0f);
        TimeGUI::Image(texId, TEVector2(w, h), uv0, uv1);
    }
    else
    {
        TimeGUI::InvisibleButton("##PfxPreviewPlaceholder", TEVector2(w, h));
    }

    TEVector4 previewRect = TimeGUI::GetItemRect();
    TEVector2 pos(previewRect.x, previewRect.y);
    if (previewRect.z > 1.0f)
        w = previewRect.z;
    if (previewRect.w > 1.0f)
        h = previewRect.w;

    if (texId == 0)
    {
        dl.AddRectFilled(pos, TEVector2(pos.x + w, pos.y + h), TEColor(0.055f, 0.050f, 0.068f, 1.0f), 4.0f);
        dl.AddText(TEVector2(pos.x + 10.0f, pos.y + 10.0f), "Initializing preview framebuffer...",
                   TEColor::FromRGBA8(160, 170, 190, 180));
    }

    if (TimeGUI::IsItemHovered())
    {
        float32 wheel = TimeGUI::GetMouseWheel();
        if (wheel != 0.0f)
        {
            ps.PreviewZoom *= (wheel > 0.0f) ? 1.12f : (1.0f / 1.12f);
            ps.PreviewZoom = Clamp(ps.PreviewZoom, 0.2f, 4.0f);
        }
    }

    dl.PushClipRect(pos, TEVector2(pos.x + w, pos.y + h));

    TEVector2 origin(pos.x + w * 0.5f, pos.y + h * 0.78f);
    const auto &cfg = ps.Emitter.GetConfig();

    if (cfg.EnableCollision)
    {
        float32 fy = origin.y - cfg.CollisionFloorY * ps.PreviewZoom;
        dl.AddLine(TEVector2(pos.x, fy), TEVector2(pos.x + w, fy), TEColor::FromRGBA8(100, 181, 246, 130), 1.0f);
    }

    if (cfg.Shape == EParticleShape::Circle && cfg.ShapeRadius > 0.0f)
    {
        dl.AddCircle(origin, cfg.ShapeRadius * ps.PreviewZoom, TEColor::FromRGBA8(129, 199, 132, 95), 32, 1.0f);
        if (cfg.ShapeInnerRadius > 0.0f)
            dl.AddCircle(origin, cfg.ShapeInnerRadius * ps.PreviewZoom, TEColor::FromRGBA8(129, 199, 132, 70), 24,
                         1.0f);
    }
    else if (cfg.Shape == EParticleShape::Box)
    {
        float32 ex = cfg.ShapeBoxExtents.x * ps.PreviewZoom;
        float32 ey = cfg.ShapeBoxExtents.y * ps.PreviewZoom;
        dl.AddRect(TEVector2(origin.x - ex, origin.y - ey), TEVector2(origin.x + ex, origin.y + ey),
                   TEColor::FromRGBA8(129, 199, 132, 95), 0.0f, 1.0f);
    }
    else if (cfg.Shape == EParticleShape::Line)
    {
        float32 hl = cfg.ShapeLineLength * 0.5f * ps.PreviewZoom;
        dl.AddLine(TEVector2(origin.x - hl, origin.y), TEVector2(origin.x + hl, origin.y),
                   TEColor::FromRGBA8(129, 199, 132, 135), 1.5f);
    }

    for (size_t a = 0; a < cfg.Attractors.Num(); ++a)
    {
        const ParticleForcePoint &fp = cfg.Attractors[a];
        TEVector2 ap(origin.x + fp.Position.x * ps.PreviewZoom, origin.y - fp.Position.y * ps.PreviewZoom);
        TEColor ringCol =
            (fp.Strength >= 0.0f) ? TEColor::FromRGBA8(77, 208, 225, 110) : TEColor::FromRGBA8(239, 83, 80, 110);
        TEColor dotCol =
            (fp.Strength >= 0.0f) ? TEColor::FromRGBA8(77, 208, 225, 255) : TEColor::FromRGBA8(239, 83, 80, 255);
        dl.AddCircle(ap, fp.Radius * ps.PreviewZoom, ringCol, 28, 1.0f);
        dl.AddCircleFilled(ap, 3.5f, dotCol);
    }

    dl.AddCircle(origin, 4.0f * ps.PreviewZoom, TEColor::FromRGBA8(255, 145, 95, 115), 16, 1.2f);

    if (!missingTex.IsEmpty())
    {
        TEString warn = "MISSING TEX: " + missingTex;
        TEVector2 bMin(pos.x + 8.0f, pos.y + 8.0f);
        TEVector2 bMax(pos.x + Min(w - 8.0f, 18.0f + static_cast<float32>(warn.Length()) * 7.2f), pos.y + 30.0f);
        dl.AddRectFilled(bMin, bMax, TEColor::FromRGBA8(180, 95, 18, 230), 4.0f);
        dl.AddRect(bMin, bMax, TEColor::FromRGBA8(255, 195, 75, 255), 4.0f, 1.0f);
        dl.AddText(TEVector2(bMin.x + 7.0f, bMin.y + 4.0f), warn, TEColor::FromRGBA8(255, 250, 235, 255));
    }
    dl.PopClipRect();

    const uint32 subCount = totalCount > mainCount ? (totalCount - mainCount) : 0;
    ps.CachedChainedCount = subCount;
    ps.CachedPhysCount = physCount;
}

static void PfxOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state);
static void PfxDrawModulesAndChaining(AssetEditorTabComponent &tab);
static void PfxDrawEventsPanel(AssetEditorTabComponent &tab);

static bool PfxSaveSource(AssetEditorTabComponent &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    ParticleFXTabState &ps = EnsurePfxLoaded(tab);
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.Emitter.GetConfig().Name = tab.AssetPath.GetStem();
        ps.Emitter.GetConfig().TScriptSource = source;
        ps.Emitter.ReloadDependencies();
        ps.Emitter.CompileScripts();
        if (!ps.Emitter.SaveToFile(tab.AssetPath))
            return false;
    }

    GetParticleFXThumbCache().Remove(tab.AssetPath);

    if (tab.LoadedAssetHandle != NullAssetHandle)
    {
        if (ParticleFXAsset *data = AssetWorld::Get().GetData<ParticleFXAsset>(tab.LoadedAssetHandle))
        {
            data->Name = ps.Emitter.GetConfig().Name;
            data->Config = ps.Emitter.GetConfig();
        }
    }
    return true;
}

static void PfxDrawFloatCurveEditor(const char *label, const char *id, TECurveFloat &curve, TEString &assetPath,
                                    bool &changed)
{
    TimeGUI::PushID(id);
    TimeGUI::Text(label);
    changed |= DrawPortableAssetPicker("Curve Asset", assetPath, "CurveFloatAsset");

    int32 removeIdx = -1;
    for (size_t k = 0; k < curve.Keys.Num(); ++k)
    {
        TimeGUI::PushID(static_cast<int>(k));
        TimeGUI::BeginRow(4.0f);
        if (TimeGUI::DragFloat("T", &curve.Keys[k].Time, 0.01f, 0.0f, 1.0f))
            changed = true;
        if (TimeGUI::DragFloat("V", &curve.Keys[k].Value, 0.02f, 0.0f, 5.0f))
            changed = true;
        if (TimeGUI::Button("X"))
            removeIdx = static_cast<int32>(k);
        TimeGUI::EndRow();
        TimeGUI::PopID();
    }
    if (removeIdx >= 0)
    {
        curve.Keys.RemoveAt(static_cast<size_t>(removeIdx));
        changed = true;
    }
    if (TimeGUI::Button("+ Key"))
    {
        curve.AddKey(curve.Keys.IsEmpty() ? 0.0f : 1.0f, 1.0f);
        changed = true;
    }
    TimeGUI::PopID();
}

static void PfxOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    ParticleFXTabState &ps = EnsurePfxLoaded(tab);

    auto &cfg = ps.Emitter.GetConfig();
    bool dirty = false;
    bool depsDirty = false;

    if (TimeGUI::CollapsingHeader("Core & Rendering", true))
    {
        TEArray<TEString> spaces = {"World", "Local"};
        int spaceIdx = static_cast<int>(cfg.Space);
        if (TimeGUI::Combo("Space", &spaceIdx, spaces))
        {
            cfg.Space = static_cast<EParticleSpace>(spaceIdx);
            dirty = true;
        }

        TEArray<TEString> blendModes = {"Alpha", "Additive", "Multiply", "Premultiplied"};
        int blendIdx = static_cast<int>(cfg.BlendMode);
        if (TimeGUI::Combo("Blend Mode", &blendIdx, blendModes))
        {
            cfg.BlendMode = static_cast<EParticleBlendMode>(blendIdx);
            dirty = true;
        }

        TEArray<TEString> renderModes = {"Glow Circle", "Streak", "Ribbon", "Textured Quad"};
        int renderIdx = static_cast<int>(cfg.RenderMode);
        if (TimeGUI::Combo("Render Mode", &renderIdx, renderModes))
        {
            cfg.RenderMode = static_cast<EParticleRenderMode>(renderIdx);
            ps.Emitter.Configure(cfg);
            dirty = true;
        }

        if (cfg.RenderMode == EParticleRenderMode::TexturedQuad)
        {
            dirty |= DrawPortableAssetPicker("Texture", cfg.TexturePath, "Texture2D");
            dirty |= TimeGUI::Checkbox("Align To Velocity", &cfg.bAlignToVelocity);
            if (cfg.bAlignToVelocity)
                dirty |= TimeGUI::DragFloat("Stretch By Speed", &cfg.StretchBySpeed, 0.05f, 0.0f, 8.0f);

            if (TimeGUI::DragFloat2("FlipBook Grid", cfg.FlipBookGrid, 1.0f, 1.0f, 16.0f))
            {
                cfg.FlipBookGrid = TEVector2(Max(1.0f, cfg.FlipBookGrid.x), Max(1.0f, cfg.FlipBookGrid.y));
                dirty = true;
            }
            TEArray<TEString> fbModes = {"None", "Play By FPS", "Play Over Life", "Random Static"};
            int fbIdx = static_cast<int>(cfg.FlipBookMode);
            if (TimeGUI::Combo("FlipBook Mode", &fbIdx, fbModes))
            {
                cfg.FlipBookMode = static_cast<EParticleFlipBookMode>(fbIdx);
                dirty = true;
            }
            if (cfg.FlipBookMode == EParticleFlipBookMode::PlayByFPS)
                dirty |= TimeGUI::DragFloat("FlipBook FPS", &cfg.FlipBookFPS, 0.5f, 1.0f, 60.0f);

            if (TimeGUI::DragFloat2("UV Pan Speed", cfg.UVPanSpeed, 0.05f))
                dirty = true;
        }

        if (cfg.RenderMode == EParticleRenderMode::Streak || cfg.RenderMode == EParticleRenderMode::Ribbon)
            dirty |= TimeGUI::DragFloat("Streak Length", &cfg.StreakLength, 0.005f, 0.01f, 0.5f);

        if (cfg.RenderMode == EParticleRenderMode::Ribbon || cfg.TrailLength > 0)
        {
            dirty |= DrawPortableAssetPicker("Ribbon Texture (opt)", cfg.TexturePath, "Texture2D");
            if (TimeGUI::DragInt("Trail Length", &cfg.TrailLength, 1, 0, static_cast<int>(kMaxParticleTrailPoints)))
            {
                TELockGuard<TEMutex> lock(ps.PreviewMutex);
                ps.Emitter.Configure(cfg);
                dirty = true;
            }
            dirty |= TimeGUI::DragFloat("Trail Interval", &cfg.TrailRecordInterval, 0.005f, 0.005f, 0.25f);
        }
        dirty |= TimeGUI::DragFloat("Warmup Time (s)", &cfg.WarmupTime, 0.05f, 0.0f, 5.0f);
    }

    if (TimeGUI::CollapsingHeader("Timing, Shape & Bursts", true))
    {
        dirty |= TimeGUI::DragFloat("Spawn Rate", &cfg.SpawnRate, 1.0f, 0.0f, 2000.0f);
        dirty |= TimeGUI::DragFloat("Duration (0=Inf)", &cfg.Duration, 0.1f, 0.0f, 60.0f);
        dirty |= TimeGUI::Checkbox("Looping", &cfg.bLooping);
        dirty |= TimeGUI::DragFloat("Start Delay", &cfg.StartDelay, 0.05f, 0.0f, 10.0f);
        dirty |= TimeGUI::DragFloat("Lifetime Min", &cfg.LifetimeMin, 0.05f, 0.05f, 10.0f);
        dirty |= TimeGUI::DragFloat("Lifetime Max", &cfg.LifetimeMax, 0.05f, 0.05f, 10.0f);

        TEArray<TEString> shapes = {"Point", "Circle", "Box", "Cone", "Line"};
        int shapeIdx = static_cast<int>(cfg.Shape);
        if (TimeGUI::Combo("Shape", &shapeIdx, shapes))
        {
            cfg.Shape = static_cast<EParticleShape>(shapeIdx);
            dirty = true;
        }
        if (cfg.Shape == EParticleShape::Circle || cfg.Shape == EParticleShape::Cone)
            dirty |= TimeGUI::DragFloat("Shape Radius", &cfg.ShapeRadius, 1.0f, 0.0f, 500.0f);
        if (cfg.Shape == EParticleShape::Circle)
            dirty |= TimeGUI::DragFloat("Inner Radius", &cfg.ShapeInnerRadius, 1.0f, 0.0f, 500.0f);
        if (cfg.Shape == EParticleShape::Cone)
            dirty |= TimeGUI::DragFloat("Cone Angle (deg)", &cfg.ConeAngleDeg, 1.0f, 0.0f, 180.0f);
        if (cfg.Shape == EParticleShape::Box)
        {
            if (TimeGUI::DragFloat2("Box Extents", cfg.ShapeBoxExtents, 1.0f, 0.0f, 500.0f))
                dirty = true;
        }
        if (cfg.Shape == EParticleShape::Line)
            dirty |= TimeGUI::DragFloat("Line Length", &cfg.ShapeLineLength, 1.0f, 0.0f, 600.0f);

        TimeGUI::Text("Scheduled Bursts");
        int32 remBurst = -1;
        for (size_t i = 0; i < cfg.BurstList.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int>(i));
            ParticleBurstEntry &b = cfg.BurstList[i];
            TimeGUI::BeginRow(4.0f);
            dirty |= TimeGUI::DragFloat("T", &b.Time, 0.05f, 0.0f, 30.0f);
            dirty |= TimeGUI::DragInt("N", &b.Count, 1, 1, 512);
            dirty |= TimeGUI::DragInt("Cyc", &b.Cycles, 1, 0, 100);
            dirty |= TimeGUI::DragFloat("Int", &b.Interval, 0.05f, 0.05f, 10.0f);
            if (TimeGUI::Button("X"))
                remBurst = static_cast<int32>(i);
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }
        if (remBurst >= 0)
        {
            cfg.BurstList.RemoveAt(static_cast<size_t>(remBurst));
            dirty = true;
        }
        if (TimeGUI::Button("+ Add Burst"))
        {
            cfg.BurstList.Add(ParticleBurstEntry{});
            dirty = true;
        }
    }

    if (TimeGUI::CollapsingHeader("Velocity, Size, Rotation & Color", true))
    {
        if (TimeGUI::DragFloat2("Initial Velocity", cfg.InitialVelocity, 1.0f))
            dirty = true;
        dirty |= TimeGUI::DragFloat("Velocity Spread", &cfg.VelocitySpread, 1.0f, 0.0f, 500.0f);
        TEVector2 spd(cfg.SpeedScaleMin, cfg.SpeedScaleMax);
        if (TimeGUI::DragFloat2("Speed Scale Min/Max", spd, 0.05f, 0.0f, 5.0f))
        {
            cfg.SpeedScaleMin = spd.x;
            cfg.SpeedScaleMax = spd.y;
            dirty = true;
        }
        dirty |= TimeGUI::DragFloat("Size Start", &cfg.SizeStart, 0.25f, 1.0f, 128.0f);
        dirty |= TimeGUI::DragFloat("Size End", &cfg.SizeEnd, 0.25f, 0.0f, 128.0f);
        TEVector2 sr(cfg.SizeRandomMin, cfg.SizeRandomMax);
        if (TimeGUI::DragFloat2("Size Rand Min/Max", sr, 0.05f, 0.1f, 5.0f))
        {
            cfg.SizeRandomMin = sr.x;
            cfg.SizeRandomMax = sr.y;
            dirty = true;
        }
        TEVector2 rs(cfg.RotationStartMinDeg, cfg.RotationStartMaxDeg);
        if (TimeGUI::DragFloat2("Rotation Deg Min/Max", rs, 1.0f, -360.0f, 360.0f))
        {
            cfg.RotationStartMinDeg = rs.x;
            cfg.RotationStartMaxDeg = rs.y;
            dirty = true;
        }
        TEVector2 av(cfg.AngularVelocityMinDeg, cfg.AngularVelocityMaxDeg);
        if (TimeGUI::DragFloat2("Ang Vel Deg/s Min/Max", av, 1.0f, -720.0f, 720.0f))
        {
            cfg.AngularVelocityMinDeg = av.x;
            cfg.AngularVelocityMaxDeg = av.y;
            dirty = true;
        }
        TEColor cs = cfg.ColorStart.GetValue();
        if (TimeGUI::ColorEdit4("Color Start", cs))
        {
            cfg.ColorStart = cs;
            dirty = true;
        }
        TEColor ce = cfg.ColorEnd.GetValue();
        if (TimeGUI::ColorEdit4("Color End", ce))
        {
            cfg.ColorEnd = ce;
            dirty = true;
        }
        dirty |= TimeGUI::SliderFloat("Color Variation", &cfg.ColorVariation, 0.0f, 1.0f);
    }

    if (TimeGUI::CollapsingHeader("Over-Lifetime Curves & Gradients", false))
    {
        PfxDrawFloatCurveEditor("Size Over Life", "SizeCurve", cfg.SizeOverLife, cfg.SizeCurvePath, depsDirty);
        TimeGUI::Separator();
        PfxDrawFloatCurveEditor("Alpha Over Life", "AlphaCurve", cfg.AlphaOverLife, cfg.AlphaCurvePath, depsDirty);
        TimeGUI::Separator();
        PfxDrawFloatCurveEditor("Drag Over Life", "DragCurve", cfg.DragOverLife, cfg.DragCurvePath, depsDirty);
        TimeGUI::Separator();
        depsDirty |= DrawPortableAssetPicker("Color Gradient Asset", cfg.ColorCurvePath, "CurveColorAsset");
        if (TimeGUI::Button("+ Color Stop"))
        {
            cfg.ColorOverLife.AddKey(cfg.ColorOverLife.R.Keys.IsEmpty() ? 0.0f : 1.0f, cfg.ColorStart);
            dirty = true;
        }
        int32 remStop = -1;
        for (size_t s = 0; s < cfg.ColorOverLife.R.Keys.Num(); ++s)
        {
            TimeGUI::PushID(static_cast<int>(s));
            float32 tVal = cfg.ColorOverLife.R.Keys[s].Time;
            TEColor stopCol(cfg.ColorOverLife.R.Keys[s].Value, cfg.ColorOverLife.G.Keys[s].Value,
                            cfg.ColorOverLife.B.Keys[s].Value, cfg.ColorOverLife.A.Keys[s].Value);
            TimeGUI::BeginRow(4.0f);
            if (TimeGUI::DragFloat("T", &tVal, 0.01f, 0.0f, 1.0f))
            {
                cfg.ColorOverLife.R.Keys[s].Time = tVal;
                cfg.ColorOverLife.G.Keys[s].Time = tVal;
                cfg.ColorOverLife.B.Keys[s].Time = tVal;
                cfg.ColorOverLife.A.Keys[s].Time = tVal;
                dirty = true;
            }
            if (TimeGUI::ColorEdit4("##StopCol", stopCol))
            {
                cfg.ColorOverLife.R.Keys[s].Value = stopCol.r;
                cfg.ColorOverLife.G.Keys[s].Value = stopCol.g;
                cfg.ColorOverLife.B.Keys[s].Value = stopCol.b;
                cfg.ColorOverLife.A.Keys[s].Value = stopCol.a;
                dirty = true;
            }
            if (TimeGUI::Button("X"))
                remStop = static_cast<int32>(s);
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }
        if (remStop >= 0)
        {
            cfg.ColorOverLife.R.Keys.RemoveAt(static_cast<size_t>(remStop));
            cfg.ColorOverLife.G.Keys.RemoveAt(static_cast<size_t>(remStop));
            cfg.ColorOverLife.B.Keys.RemoveAt(static_cast<size_t>(remStop));
            cfg.ColorOverLife.A.Keys.RemoveAt(static_cast<size_t>(remStop));
            dirty = true;
        }
    }

    if (TimeGUI::CollapsingHeader("Forces & PhysicsWorld Collision", false))
    {
        if (TimeGUI::DragFloat2("Gravity", cfg.Gravity, 1.0f))
            dirty = true;
        dirty |= TimeGUI::DragFloat("Drag", &cfg.Drag, 0.01f, 0.0f, 5.0f);
        dirty |= TimeGUI::DragFloat("Vortex Strength", &cfg.VortexStrength, 0.25f, -30.0f, 30.0f);
        dirty |= TimeGUI::DragFloat("Vortex Radial Pull", &cfg.VortexRadialPull, 0.5f, 0.0f, 60.0f);
        dirty |= TimeGUI::DragFloat("Funnel Slope", &cfg.FunnelSlope, 0.02f, 0.0f, 2.5f);
        dirty |= TimeGUI::DragFloat("Funnel Base Radius", &cfg.FunnelBaseRadius, 0.5f, 0.0f, 120.0f);
        dirty |= TimeGUI::DragFloat("Funnel Exponent", &cfg.FunnelExponent, 0.05f, 0.25f, 3.0f);
        dirty |= TimeGUI::Checkbox("Coherent Helix", &cfg.bCoherentHelix);
        dirty |= TimeGUI::DragFloat("Cone Taper", &cfg.ConeTaper, 0.1f, -20.0f, 20.0f);
        dirty |= TimeGUI::DragFloat("Horizontal Drag", &cfg.HorizontalDrag, 0.05f, 0.0f, 15.0f);
        dirty |= TimeGUI::DragFloat("Inward Pull", &cfg.InwardPull, 0.1f, -20.0f, 40.0f);
        dirty |= TimeGUI::DragFloat("Turbulence Strength", &cfg.TurbulenceStrength, 2.0f, 0.0f, 800.0f);
        dirty |= TimeGUI::DragFloat("Turbulence Freq", &cfg.TurbulenceFreq, 0.1f, 0.1f, 20.0f);

        TimeGUI::Separator();
        TimeGUI::Text("Point Attractors / Repulsors");
        int32 remAttr = -1;
        for (size_t i = 0; i < cfg.Attractors.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int>(i));
            ParticleForcePoint &fp = cfg.Attractors[i];
            if (TimeGUI::DragFloat2("Pos", fp.Position, 2.0f))
                dirty = true;
            TimeGUI::BeginRow(4.0f);
            dirty |= TimeGUI::DragFloat("Str", &fp.Strength, 10.0f, -2000.0f, 2000.0f);
            dirty |= TimeGUI::DragFloat("Rad", &fp.Radius, 5.0f, 10.0f, 1000.0f);
            if (TimeGUI::Button("X"))
                remAttr = static_cast<int32>(i);
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }
        if (remAttr >= 0)
        {
            cfg.Attractors.RemoveAt(static_cast<size_t>(remAttr));
            dirty = true;
        }
        if (TimeGUI::Button("+ Add Attractor"))
        {
            ParticleForcePoint fp;
            fp.Strength = 250.0f;
            fp.Radius = 180.0f;
            cfg.Attractors.Add(fp);
            dirty = true;
        }

        TimeGUI::Separator();
        TEArray<TEString> physModes = {"None", "Scene Raycast (PhysicsWorld)", "Physics Bodies (PhysicsWorld)"};
        int physIdx = static_cast<int>(cfg.PhysicsMode);
        if (TimeGUI::Combo("Physics Mode", &physIdx, physModes))
        {
            cfg.PhysicsMode = static_cast<EParticlePhysicsMode>(physIdx);
            ps.Emitter.Configure(cfg);
            dirty = true;
        }
        dirty |= TimeGUI::Checkbox("Floor Collision", &cfg.EnableCollision);
        if (cfg.EnableCollision)
            dirty |= TimeGUI::DragFloat("Floor Y", &cfg.CollisionFloorY, 1.0f);
        if (cfg.EnableCollision || cfg.PhysicsMode != EParticlePhysicsMode::None)
        {
            dirty |= TimeGUI::SliderFloat("Restitution", &cfg.Restitution, 0.0f, 1.0f);
            dirty |= TimeGUI::DragFloat("Particle Radius", &cfg.ParticleCollisionRadius, 0.5f, 1.0f, 64.0f);
            dirty |= TimeGUI::DragFloat("Particle Mass", &cfg.ParticleMass, 0.1f, 0.05f, 50.0f);
            dirty |= TimeGUI::SliderFloat("Friction", &cfg.ParticleFriction, 0.0f, 1.0f);
            dirty |= TimeGUI::Checkbox("Emit Collision Events", &cfg.EmitCollisionEvents);
        }
    }

    if (depsDirty)
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.Emitter.ReloadDependencies();
        dirty = true;
    }
    if (dirty)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

static void PfxDrawModulesAndChaining(AssetEditorTabComponent &tab)
{
    ParticleFXTabState &ps = EnsurePfxLoaded(tab);
    auto &cfg = ps.Emitter.GetConfig();
    bool depsChanged = false;

    depsChanged |= DrawPortableAssetPicker("Param Collection", cfg.ParamCollectionPath, "ParticleParamCollection");

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();
    TimeGUI::Text(TEString::Format("Modules (%zu)", cfg.ModulePaths.Num()));
    int32 removeModIdx = -1;
    for (size_t i = 0; i < cfg.ModulePaths.Num(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        TimeGUI::BeginRow(4.0f);
        TEString modLabel = "Module " + TEString::FromInt(static_cast<int32>(i + 1));
        depsChanged |= DrawPortableAssetPicker(modLabel, cfg.ModulePaths[i], "ParticleModule");
        if (EditorUtils::DangerButton("X##RemMod", TEVector2(26.0f, 22.0f)))
            removeModIdx = static_cast<int32>(i);
        TimeGUI::EndRow();
        TimeGUI::PopID();
    }
    if (removeModIdx >= 0)
    {
        cfg.ModulePaths.RemoveAt(static_cast<size_t>(removeModIdx));
        depsChanged = true;
    }
    if (EditorUtils::SuccessIconButton("+ Add Module", "UI/AddIcon", TEVector2(130.0f, 24.0f)))
        cfg.ModulePaths.Add("");

    auto drawSubList =
        [&](const char *heading, const char *idPrefix, TEArray<ParticleSubEmitterEntry> &list, int32 defaultBurst)
    {
        TimeGUI::Spacer(6.0f);
        TimeGUI::Text(TEString::Format("%s (%zu)", heading, list.Num()));
        TimeGUI::PushID(idPrefix);
        int32 remIdx = -1;
        for (size_t i = 0; i < list.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int>(i));
            depsChanged |= DrawPortableAssetPicker("Sub-FX", list[i].Path, "ParticleFX");
            TimeGUI::BeginRow(4.0f);
            if (TimeGUI::DragInt("Burst", &list[i].BurstCount, 1, 0, 64))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            if (TimeGUI::SliderFloat("Chance", &list[i].SpawnChance, 0.0f, 1.0f))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            if (EditorUtils::DangerButton("X##RemSub", TEVector2(26.0f, 22.0f)))
                remIdx = static_cast<int32>(i);
            TimeGUI::EndRow();
            TimeGUI::BeginRow(4.0f);
            if (TimeGUI::SliderFloat("Vel Inh", &list[i].VelocityInherit, 0.0f, 1.0f))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            if (TimeGUI::DragFloat2("Offset", list[i].PositionOffset, 1.0f))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            TimeGUI::EndRow();
            if (TimeGUI::Checkbox("Spawn At Origin", &list[i].bUseEmitterOrigin))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            TimeGUI::PopID();
        }
        if (remIdx >= 0)
        {
            list.RemoveAt(static_cast<size_t>(remIdx));
            depsChanged = true;
        }
        if (TimeGUI::Button("+ Add Sub-Emitter"))
        {
            list.Add({"", defaultBurst});
            depsChanged = true;
        }
        TimeGUI::PopID();
    };

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();
    TimeGUI::Text("Multi-Sub-Emitter Chaining");
    drawSubList("OnSpawn", "SubSpawn", cfg.SubEmittersOnSpawn, 1);
    drawSubList("OnDeath", "SubDeath", cfg.SubEmittersOnDeath, 1);
    drawSubList("OnCollision", "SubCollision", cfg.SubEmittersOnCollision, 2);

    if (depsChanged)
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.Emitter.ReloadDependencies();
        ps.Emitter.CompileScripts();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

static void PfxDrawEventsPanel(AssetEditorTabComponent &tab)
{
    ParticleFXTabState &ps = EnsurePfxLoaded(tab);
    auto &cfg = ps.Emitter.GetConfig();
    bool depsChanged = false;
    bool dirty = false;

    TimeGUI::TextColored(TEColor(0.45f, 0.85f, 1.0f, 1.0f), "Custom Event Handlers");
    TimeGUI::TextWrapped("Call from C++/TScript: TriggerEvent(\"EventName\"), TriggerEventAt(\"EventName\", pos), or "
                         "emit_event(\"EventName\")",
                         Max(120.0f, TimeGUI::GetAvailableRegion().x));
    TimeGUI::Separator();

    int32 remIdx = -1;
    for (size_t i = 0; i < cfg.CustomEvents.Num(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        ParticleCustomEventEntry &ev = cfg.CustomEvents[i];

        TimeGUI::BeginRow(4.0f);
        if (TimeGUI::InputText("Event Name", ev.EventName))
            dirty = true;
        if (EditorUtils::PrimaryButton("Test", TEVector2(54.0f, 22.0f)))
        {
            TELockGuard<TEMutex> lock(ps.PreviewMutex);
            ps.Emitter.TriggerEvent(ev.EventName, TEVector2(0.0f, 0.0f));
        }
        if (EditorUtils::DangerButton("X##DelEv", TEVector2(26.0f, 22.0f)))
            remIdx = static_cast<int32>(i);
        TimeGUI::EndRow();

        depsChanged |= DrawPortableAssetPicker("Sub-Emitter FX", ev.SubEmitterPath, "ParticleFX");
        TimeGUI::BeginRow(4.0f);
        if (TimeGUI::DragInt("Burst", &ev.BurstCount, 1, 0, 256))
            dirty = true;
        if (TimeGUI::Checkbox("Use Event Pos", &ev.bUseEventPosition))
            dirty = true;
        TimeGUI::EndRow();

        TimeGUI::Separator();
        TimeGUI::PopID();
    }

    if (remIdx >= 0)
    {
        cfg.CustomEvents.RemoveAt(static_cast<size_t>(remIdx));
        depsChanged = true;
    }

    if (EditorUtils::SuccessIconButton("+ Add Event", "UI/AddIcon", TEVector2(130.0f, 26.0f)))
    {
        ParticleCustomEventEntry ev;
        ev.EventName = "Event_" + TEString::FromInt(static_cast<int32>(cfg.CustomEvents.Num() + 1));
        cfg.CustomEvents.Add(ev);
        depsChanged = true;
    }

    if (depsChanged)
    {
        TELockGuard<TEMutex> lock(ps.PreviewMutex);
        ps.Emitter.ReloadDependencies();
        dirty = true;
    }
    if (dirty)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

static AssetEditorDescriptorComponent BuildParticleFXEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "ParticleFX";
    cfg.Category = "VFX";
    cfg.Description = "Pure-data ECS & DOD SoA particle FX asset";
    cfg.IconKey = "ParticleFXPlugin/ParticleFXIcon";
    cfg.HasPreview = true;
    cfg.CreateDefaultTemplateFn = &CreateParticleFXDefaultTemplate;
    cfg.OnDrawToolbarFn = &PfxOnDrawToolbar;
    cfg.OnDrawPreviewFn = &PfxOnDrawPreview;
    cfg.OnDrawInspectorFn = &PfxOnDrawInspector;
    cfg.SaveSourceFn = &PfxSaveSource;
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/ParticleFXIcon", min, max); };
    cfg.DrawThumbnailFn = &DrawParticleFXThumbnail;

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        if (TimeGUI::BeginTabBar("##PfxBottomTabs"))
        {
            if (TimeGUI::BeginTabItem("Variables"))
            {
                DualViewTrait::DrawVariableContainer(tab, state, varCfg);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Emitter"))
            {
                PfxOnDrawInspector(tab, state);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Modules & Chaining"))
            {
                PfxDrawModulesAndChaining(tab);
                TimeGUI::EndTabItem();
            }
            if (TimeGUI::BeginTabItem("Events"))
            {
                PfxDrawEventsPanel(tab);
                TimeGUI::EndTabItem();
            }
            TimeGUI::EndTabBar();
        }
    };
    cfg.EnumerateSubTabsFn = []() -> TEArray<TEString>
    {
        TEArray<TEString> tabs;
        tabs.Add("Variables");
        tabs.Add("Emitter");
        tabs.Add("ModulesAndChaining");
        tabs.Add("Events");
        return tabs;
    };
    cfg.SetSubTabFn = [](const TEString &, const TEString &subTab) -> bool
    {
        if (subTab.Equals("Variables", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("##PfxBottomTabs", 0);
            return true;
        }
        if (subTab.Equals("Emitter", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("##PfxBottomTabs", 1);
            return true;
        }
        if (subTab.Equals("ModulesAndChaining", ESearchCase::IgnoreCase) ||
            subTab.Equals("Modules", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("##PfxBottomTabs", 2);
            return true;
        }
        if (subTab.Equals("Events", ESearchCase::IgnoreCase))
        {
            TimeGUI::SetTabBarActiveIndex("##PfxBottomTabs", 3);
            return true;
        }
        return false;
    };
    cfg.OnGetStatusMetricsFn = [](AssetEditorTabComponent &tab,
                                  DualViewTabState &) -> TEArray<TEPair<TEString, TEString>>
    {
        TEArray<TEPair<TEString, TEString>> out;
        TEMap<TEString, TERef<ParticleFXTabState>> &map = GetParticleFXTabStates();
        if (TERef<ParticleFXTabState> *found = map.Find(tab.AssetPath); found && *found)
        {
            const ParticleFXTabState &ps = **found;
            const auto &ec = ps.Emitter.GetConfig();
            out.Add(TEPair<TEString, TEString>(
                "Particles", TEString::Format("%u/%u", ps.Emitter.GetActiveCount(), ec.MaxParticles)));
            if (ps.CachedChainedCount > 0)
                out.Add(TEPair<TEString, TEString>("Chained",
                                                   TEString::FromInt(static_cast<int32>(ps.CachedChainedCount))));
            if (ps.CachedPhysCount > 0)
                out.Add(TEPair<TEString, TEString>("Phys", TEString::FromInt(static_cast<int32>(ps.CachedPhysCount))));
            if (!ec.ModulePaths.IsEmpty())
                out.Add(
                    TEPair<TEString, TEString>("Modules", TEString::FromInt(static_cast<int32>(ec.ModulePaths.Num()))));
            out.Add(TEPair<TEString, TEString>("Zoom", TEString::FromFloat(ps.PreviewZoom, 2) + "x"));
        }
        return out;
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnRenderFn = &PfxOnRender;
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        TEMap<TEString, TERef<ParticleFXTabState>> &map = GetParticleFXTabStates();
        if (TERef<ParticleFXTabState> *found = map.Find(assetPath); found && *found)
        {
            TELockGuard<TEMutex> lock((*found)->PreviewMutex);
            (*found)->PreviewActive = false;
            (*found)->PreviewFB.Reset();
            (*found)->RetiredPreviewFB.Reset();
            (*found)->PreviewRenderer.Reset();
        }
        map.Remove(assetPath);
    };
    desc.OnShutdownFn = []()
    {
        TEMap<TEString, TERef<ParticleFXTabState>> &map = GetParticleFXTabStates();
        for (auto &[_, st] : map)
        {
            if (st)
            {
                TELockGuard<TEMutex> lock(st->PreviewMutex);
                st->PreviewActive = false;
                st->PreviewFB.Reset();
                st->RetiredPreviewFB.Reset();
                st->PreviewRenderer.Reset();
            }
        }
        map.Clear();
        GetParticleFXThumbCache().Clear();
        ParticleFXSystem::ClearTextureCache();
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildParticleModuleEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "ParticleModule";
    cfg.Category = "VFX";
    cfg.Description = "Reusable TScript Particle Module (.teasset)";
    cfg.IconKey = "ParticleFXPlugin/ParticleModuleIcon";
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "ParticleModule: " + name +
               "\n"
               "Param: Strength|float|1.0\n"
               "---TSCRIPT---\n"
               "// Reusable ParticleModule TScript\n"
               "on_update(float dt) {\n"
               "}\n";
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/ParticleModuleIcon", min, max); };

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        int32 &stageIdx = GetParticleModuleStages()[tab.AssetPath];
        TimeGUI::TextColored(TEColor(1.0f, 0.72f, 0.35f, 1.0f), "Particle Module");
        TEArray<TEString> stages = {"Spawn", "Update", "Collision", "Render"};
        TimeGUI::Combo("Stage", &stageIdx, stages);
        TimeGUI::Separator();
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetParticleModuleStages().Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildParticleParamCollectionEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "ParticleParamCollection";
    cfg.Category = "VFX";
    cfg.Description = "Shared Global Particle FX Parameter Collection (.teasset)";
    cfg.IconKey = "ParticleFXPlugin/ParticleParamCollectionIcon";
    cfg.TypeFilter.KindFlags = TETypeFilter_Primitive | TETypeFilter_Asset;
    cfg.TypeFilter.ContainerMask = TEContainerMask_Single;
    cfg.TypeFilter.AllowedTypes = {"Float",   "Int",   "Bool",      "Vector2",           "Vector3",
                                   "Vector4", "Color", "Texture2D", "FlipBookAnimation", "Material"};
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "ParticleParamCollection: " + name +
               "\n"
               "Property: wind_strength|Float|1.00\n";
    };
    cfg.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/ParticleParamCollectionIcon", min, max); };

    AssetEditorDescriptorComponent desc = DataAssetTrait::BuildDescriptor(cfg);
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        bool ok = DataAssetTrait::Save(tab);
        if (ok)
            ParticleParamCollection::NotifyModified();
        return ok;
    };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(ParticleFX, BuildParticleFXEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(ParticleModule, BuildParticleModuleEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(ParticleParamCollection, BuildParticleParamCollectionEditorDesc)
