#include "PreRequisites.h"
#include "ParticleFXAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Framebuffer.hpp"
#include "ParticleEmitterComponent.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "TimeGUI.hpp"

namespace
{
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
} // namespace

ParticleFXAssetEditor::ParticleFXAssetEditor()
{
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
    m_Emitter.Configure(cfg);
}

TEString ParticleFXAssetEditor::CreateDefaultTemplate(const TEString &name) const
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

void ParticleFXAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/ParticleFXIcon", min, max);
}

bool ParticleFXAssetEditor::DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const
{
    uint64 regGen = AssetRegistry::GetGeneration();
    if (regGen != m_ThumbnailRegistryGen)
    {
        m_ThumbnailRegistryGen = regGen;
        TEArray<TEString> stale;
        for (const auto &kv : m_ThumbnailCache)
        {
            if (!kv.second.Valid)
                stale.Add(kv.first);
        }
        for (size_t i = 0; i < stale.Num(); ++i)
            m_ThumbnailCache.Remove(stale[i]);
    }

    CachedThumbnail info;
    if (CachedThumbnail *found = m_ThumbnailCache.Find(assetPath))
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
        m_ThumbnailCache[assetPath] = info;
    }

    if (!info.Valid)
        return false;

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, TIMEGUI_COL32(18, 16, 22, 255), 5.0f);
    dl.PushClipRect(min, max, true);

    const float32 w = max.x - min.x;
    const float32 h = max.y - min.y;
    const float32 cx = min.x + w * 0.5f;
    const float32 by = max.y - h * 0.16f;
    auto cs = info.ColorStart.GetValue();
    auto ce = info.ColorEnd.GetValue();

    auto mixCol = [&](float32 t, float32 alphaScale) -> uint32
    {
        float32 r = Clamp(cs.r + (ce.r - cs.r) * t, 0.0f, 1.0f);
        float32 g = Clamp(cs.g + (ce.g - cs.g) * t, 0.0f, 1.0f);
        float32 b = Clamp(cs.b + (ce.b - cs.b) * t, 0.0f, 1.0f);
        float32 a = Clamp((cs.a + (ce.a - cs.a) * t) * alphaScale, 0.0f, 1.0f);
        return TimeGUI::ColorConvertFloat4ToU32(TEVector4(r, g, b, a));
    };

    if (info.RenderMode == EParticleRenderMode::TexturedQuad && !info.TexturePath.IsEmpty())
    {
        TERef<Texture> tex = ParticleFXSystem::ResolveTexture(info.TexturePath, info.SourceDir);
        if (tex && tex->GetRendererID() != 0)
        {
            void *tid = reinterpret_cast<void *>(static_cast<uintptr_t>(tex->GetRendererID()));
            const float32 uvMaxX = (info.FlipBookCols > 1) ? (1.0f / static_cast<float32>(info.FlipBookCols)) : 1.0f;
            const float32 uvMaxY = (info.FlipBookRows > 1) ? (1.0f / static_cast<float32>(info.FlipBookRows)) : 1.0f;
            // Draw 3 soft layered sprites representing rising emission
            for (int i = 2; i >= 0; --i)
            {
                float32 t = static_cast<float32>(i) * 0.35f;
                float32 r = w * (0.30f + t * 0.14f);
                float32 cy = by - h * (0.18f + t * 0.42f);
                float32 ox = (i == 1 ? -w * 0.08f : (i == 2 ? w * 0.07f : 0.0f));
                dl.AddImage(tid, TEVector2(cx + ox - r, cy - r), TEVector2(cx + ox + r, cy + r),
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
            dl.AddLine(TEVector2(x0, y + (i % 2 == 0 ? 2.0f : -2.0f)),
                       TEVector2(x1, y - (i % 2 == 0 ? 2.0f : -2.0f)), mixCol(t, 0.85f), thick);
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
            dl.AddCircleFilled(TEVector2(cx + ox, cy), rad * 1.45f, mixCol(t, 0.25f), 16);
            dl.AddCircleFilled(TEVector2(cx + ox, cy), rad, mixCol(t, 0.85f), 16);
        }
    }

    dl.PopClipRect();
    return true;
}

void ParticleFXAssetEditor::EnsureLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_LoadedPath = tab.AssetPath;
        m_Emitter.LoadFromFile(tab.AssetPath);
        if (m_Emitter.GetConfig().WarmupTime > 0.0f)
            m_Emitter.Warmup(m_Emitter.GetConfig().WarmupTime);
        m_SimModeIdx = static_cast<int32>(m_Emitter.GetConfig().SimMode);
    }
}

void ParticleFXAssetEditor::OnDrawToolbar(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    if (TimeGUI::Button(m_SimPlaying ? "Pause" : "Play"))
        m_SimPlaying = !m_SimPlaying;

    TimeGUI::SameLine();
    if (TimeGUI::Button("Burst (+32)"))
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_Emitter.EmitBurst(32, TEVector2(0.0f, 0.0f));
    }

    TimeGUI::SameLine();
    if (TimeGUI::Button("Reset"))
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_Emitter.Reset();
        if (m_Emitter.GetConfig().WarmupTime > 0.0f)
            m_Emitter.Warmup(m_Emitter.GetConfig().WarmupTime);
    }

    TimeGUI::SameLine();
    const char *qualItems[] = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    TimeGUI::SetNextItemWidth(115.0f);
    if (TimeGUI::Combo("##PfxQual", &m_QualityIdx, qualItems, 5))
        ParticleEmitter::SetGlobalQualityTier(static_cast<EParticleQualityTier>(m_QualityIdx));

    TimeGUI::SameLine();
    const char *simItems[] = {"Auto", "CPU", "GPU", "Hybrid"};
    TimeGUI::SetNextItemWidth(85.0f);
    if (TimeGUI::Combo("##PfxSim", &m_SimModeIdx, simItems, 4))
        m_Emitter.GetConfig().SimMode = static_cast<EParticleSimMode>(m_SimModeIdx);

    if (m_Emitter.GetConfig().SpawnRate <= 0.001f)
    {
        TimeGUI::SameLine();
        TimeGUI::Checkbox("Auto-Burst", &m_AutoBurstPreview);
    }
}

void ParticleFXAssetEditor::OnRender(EditorTab &tab)
{
    if (!m_PreviewActive || tab.AssetPath.IsEmpty() || m_LoadedPath != tab.AssetPath)
        return;

    const uint32 vpW = m_PendingPreviewW;
    const uint32 vpH = m_PendingPreviewH;
    if (vpW < 4 || vpH < 4)
        return;

    // Safe to release last frame's retired framebuffer now: its UI draw data already ran.
    m_RetiredPreviewFB.Reset();

    TERef<Framebuffer> fb;
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        bool needsCreate = !m_PreviewFB;
        if (!needsCreate)
        {
            const auto &spec = m_PreviewFB->GetSpecification();
            if (spec.Width != vpW || spec.Height != vpH)
            {
                // Keep the previous framebuffer alive until next frame so ImGui drawData recorded
                // on the UI thread this frame does not bind a freed D3D11 SRV in RenderDrawData.
                m_RetiredPreviewFB = m_PreviewFB;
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
            m_PreviewFB = Framebuffer::Create(spec);
        }
        fb = m_PreviewFB;
    }
    if (!m_PreviewRenderer)
        m_PreviewRenderer = Renderer2D::Create();

    if (!fb || !m_PreviewRenderer)
        return;

    const float32 zoom = Max(0.2f, m_PreviewZoom);
    const float32 halfW = (static_cast<float32>(vpW) * 0.5f) / zoom;
    const float32 bottom = -(static_cast<float32>(vpH) * 0.22f) / zoom;
    const float32 top = (static_cast<float32>(vpH) * 0.78f) / zoom;
    const TEMatrix4 viewProj = TEMatrix4::Ortho(-halfW, halfW, bottom, top, -10.0f, 10.0f);

    fb->Bind();
    RenderCommand::SetBlendMode(0);
    RenderCommand::SetClearColor(TEVector4(0.055f, 0.050f, 0.068f, 1.0f));
    RenderCommand::Clear();

    m_PreviewRenderer->BeginFrame(viewProj);
    // Subtle ground reference line at y = 0
    m_PreviewRenderer->DrawLine(TEVector2(-halfW, 0.0f), TEVector2(halfW, 0.0f), 1.0f / zoom,
                                TEColor(0.22f, 0.26f, 0.34f, 0.55f));
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        const TEString &srcDir =
            m_Emitter.GetSourceDir().IsEmpty() ? tab.AssetPath.GetParentPath() : m_Emitter.GetSourceDir();
        ParticleEmitterComponent::DrawEmitterRecursive(m_PreviewRenderer.get(), TEVector2(0.0f, 0.0f), 1.0f, m_Emitter,
                                                       srcDir);
    }
    m_PreviewRenderer->EndFrame();
    m_PreviewRenderer->Flush();
    RenderCommand::SetBlendMode(0);
    fb->Unbind();
}

void ParticleFXAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    constexpr float32 dt = 1.0f / 60.0f;
    uint32 mainCount = 0;
    uint32 totalCount = 0;
    uint32 capacity = 0;
    uint32 physCount = 0;
    TEString missingTex;
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        if (m_SimPlaying)
        {
            if (m_AutoBurstPreview && m_Emitter.GetConfig().SpawnRate <= 0.001f &&
                m_Emitter.GetConfig().BurstList.IsEmpty())
            {
                m_AutoBurstTimer += dt;
                if (m_AutoBurstTimer >= 0.55f)
                {
                    m_AutoBurstTimer = 0.0f;
                    m_Emitter.EmitBurst(16, TEVector2(0.0f, 0.0f));
                }
            }
            m_Emitter.Tick(dt, TEVector2(0.0f, 0.0f));
        }
        mainCount = m_Emitter.GetParticles().GetCount();
        totalCount = CountParticlesRecursive(m_Emitter);
        capacity = m_Emitter.GetParticles().GetCapacity();
        physCount = m_Emitter.GetPhysicsBodyCount();
        missingTex = FindMissingTextureRecursive(m_Emitter, tab.AssetPath.GetParentPath());
    }

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = (avail.y - 22.0f) > 64.0f ? (avail.y - 22.0f) : 140.0f;

    m_PreviewActive = true;
    m_PendingPreviewW = static_cast<uint32>(w);
    m_PendingPreviewH = static_cast<uint32>(h);

    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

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
        dl.AddRectFilled(pos, TEVector2(pos.x + w, pos.y + h),
                         TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.055f, 0.050f, 0.068f, 1.0f)), 4.0f);
        dl.AddText(TEVector2(pos.x + 10.0f, pos.y + 10.0f), TIMEGUI_COL32(160, 170, 190, 180),
                   "Initializing preview framebuffer...");
        TimeGUI::Dummy(TEVector2(w, h));
    }

    if (TimeGUI::IsItemHovered())
    {
        float32 wheel = TimeGUI::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            m_PreviewZoom *= (wheel > 0.0f) ? 1.12f : (1.0f / 1.12f);
            m_PreviewZoom = Clamp(m_PreviewZoom, 0.2f, 4.0f);
        }
    }

    dl.PushClipRect(pos, TEVector2(pos.x + w, pos.y + h), true);

    TEVector2 origin(pos.x + w * 0.5f, pos.y + h * 0.78f);
    const auto &cfg = m_Emitter.GetConfig();

    if (cfg.EnableCollision)
    {
        float32 fy = origin.y - cfg.CollisionFloorY * m_PreviewZoom;
        dl.AddLine(TEVector2(pos.x, fy), TEVector2(pos.x + w, fy), TIMEGUI_COL32(100, 181, 246, 130), 1.0f);
    }

    if (cfg.Shape == EParticleShape::Circle && cfg.ShapeRadius > 0.0f)
    {
        dl.AddCircle(origin, cfg.ShapeRadius * m_PreviewZoom, TIMEGUI_COL32(129, 199, 132, 95), 32, 1.0f);
        if (cfg.ShapeInnerRadius > 0.0f)
            dl.AddCircle(origin, cfg.ShapeInnerRadius * m_PreviewZoom, TIMEGUI_COL32(129, 199, 132, 70), 24, 1.0f);
    }
    else if (cfg.Shape == EParticleShape::Box)
    {
        float32 ex = cfg.ShapeBoxExtents.x * m_PreviewZoom;
        float32 ey = cfg.ShapeBoxExtents.y * m_PreviewZoom;
        dl.AddRect(TEVector2(origin.x - ex, origin.y - ey), TEVector2(origin.x + ex, origin.y + ey),
                   TIMEGUI_COL32(129, 199, 132, 95), 0.0f, 0, 1.0f);
    }
    else if (cfg.Shape == EParticleShape::Line)
    {
        float32 hl = cfg.ShapeLineLength * 0.5f * m_PreviewZoom;
        dl.AddLine(TEVector2(origin.x - hl, origin.y), TEVector2(origin.x + hl, origin.y),
                   TIMEGUI_COL32(129, 199, 132, 135), 1.5f);
    }

    for (size_t a = 0; a < cfg.Attractors.Num(); ++a)
    {
        const ParticleForcePoint &fp = cfg.Attractors[a];
        TEVector2 ap(origin.x + fp.Position.x * m_PreviewZoom, origin.y - fp.Position.y * m_PreviewZoom);
        uint32 ringCol = (fp.Strength >= 0.0f) ? TIMEGUI_COL32(77, 208, 225, 110) : TIMEGUI_COL32(239, 83, 80, 110);
        uint32 dotCol = (fp.Strength >= 0.0f) ? TIMEGUI_COL32(77, 208, 225, 255) : TIMEGUI_COL32(239, 83, 80, 255);
        dl.AddCircle(ap, fp.Radius * m_PreviewZoom, ringCol, 28, 1.0f);
        dl.AddCircleFilled(ap, 3.5f, dotCol, 12);
    }

    // Subtle warm-tinted nozzle origin reticle
    dl.AddCircle(origin, 4.0f * m_PreviewZoom, TIMEGUI_COL32(255, 145, 95, 115), 16, 1.2f);

    // Explicit missing-texture warning badge (never silently hide behind flat circles)
    if (!missingTex.IsEmpty())
    {
        TEString warn = "MISSING TEX: " + missingTex;
        TEVector2 bMin(pos.x + 8.0f, pos.y + 8.0f);
        TEVector2 bMax(pos.x + Min(w - 8.0f, 18.0f + static_cast<float32>(warn.Length()) * 7.2f), pos.y + 30.0f);
        dl.AddRectFilled(bMin, bMax, TIMEGUI_COL32(180, 95, 18, 230), 4.0f);
        dl.AddRect(bMin, bMax, TIMEGUI_COL32(255, 195, 75, 255), 4.0f, 0, 1.0f);
        dl.AddText(TEVector2(bMin.x + 7.0f, bMin.y + 4.0f), TIMEGUI_COL32(255, 250, 235, 255), warn.c_str());
    }
    dl.PopClipRect();

    const uint32 subCount = totalCount > mainCount ? (totalCount - mainCount) : 0;
    TEString stats = "Active: " + TEString::FromInt(static_cast<int32>(mainCount)) + " / " +
                     TEString::FromInt(static_cast<int32>(capacity));
    if (subCount > 0)
        stats += " (+" + TEString::FromInt(static_cast<int32>(subCount)) + " chained)";
    if (physCount > 0)
        stats += " | Phys: " + TEString::FromInt(static_cast<int32>(physCount));
    stats += "   |   Renderer2D WYSIWYG   |   Zoom: " + TEString::FromFloat(m_PreviewZoom) + "x";
    TimeGUI::Text(stats.c_str());
}

void ParticleFXAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    if (TimeGUI::BeginTabBar("##PfxBottomTabs"))
    {
        if (TimeGUI::BeginTabItem("Variables"))
        {
            DrawVariableContainer(tab, state);
            TimeGUI::EndTabItem();
        }
        if (TimeGUI::BeginTabItem("Emitter"))
        {
            OnDrawInspector(tab, state);
            TimeGUI::EndTabItem();
        }
        if (TimeGUI::BeginTabItem("Modules & Chaining"))
        {
            DrawModulesAndChaining(tab);
            TimeGUI::EndTabItem();
        }
        if (TimeGUI::BeginTabItem("Events"))
        {
            DrawEventsPanel(tab);
            TimeGUI::EndTabItem();
        }
        TimeGUI::EndTabBar();
    }
}

bool ParticleFXAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    EnsureLoaded(tab);
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_Emitter.GetConfig().Name = tab.AssetPath.GetStem();
        m_Emitter.GetConfig().TScriptSource = source;
        m_Emitter.ReloadDependencies();
        m_Emitter.CompileScripts();

        if (!m_Emitter.SaveToFile(tab.AssetPath))
            return false;
    }

    m_ThumbnailCache.Remove(tab.AssetPath);

    if (tab.LoadedAssetHandle != NullAssetHandle)
    {
        if (ParticleFXAsset *data = AssetWorld::Get().GetData<ParticleFXAsset>(tab.LoadedAssetHandle))
        {
            data->Name = m_Emitter.GetConfig().Name;
            data->Config = m_Emitter.GetConfig();
        }
    }
    return true;
}

void ParticleFXAssetEditor::DrawFloatCurveEditor(const char *label, const char *id, TECurveFloat &curve,
                                                 TEString &assetPath, bool &changed)
{
    TimeGUI::PushID(id);
    TimeGUI::Text("%s", label);
    changed |= DrawPortableAssetPicker("Curve Asset", assetPath, "CurveFloatAsset");

    int32 removeIdx = -1;
    for (size_t k = 0; k < curve.Keys.Num(); ++k)
    {
        TimeGUI::PushID(static_cast<int>(k));
        TimeGUI::SetNextItemWidth(70.0f);
        if (TimeGUI::DragFloat("T", &curve.Keys[k].Time, 0.01f, 0.0f, 1.0f))
            changed = true;
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(70.0f);
        if (TimeGUI::DragFloat("V", &curve.Keys[k].Value, 0.02f, 0.0f, 5.0f))
            changed = true;
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
            removeIdx = static_cast<int32>(k);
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

void ParticleFXAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    auto &cfg = m_Emitter.GetConfig();
    bool dirty = false;
    bool depsDirty = false;

    if (TimeGUI::CollapsingHeader("Core & Rendering", TimeGUITreeNodeFlags_DefaultOpen))
    {
        const char *spaces[] = {"World", "Local"};
        int spaceIdx = static_cast<int>(cfg.Space);
        if (TimeGUI::Combo("Space", &spaceIdx, spaces, 2))
        {
            cfg.Space = static_cast<EParticleSpace>(spaceIdx);
            dirty = true;
        }

        const char *blendModes[] = {"Alpha", "Additive", "Multiply", "Premultiplied"};
        int blendIdx = static_cast<int>(cfg.BlendMode);
        if (TimeGUI::Combo("Blend Mode", &blendIdx, blendModes, 4))
        {
            cfg.BlendMode = static_cast<EParticleBlendMode>(blendIdx);
            dirty = true;
        }

        const char *renderModes[] = {"Glow Circle", "Streak", "Ribbon", "Textured Quad"};
        int renderIdx = static_cast<int>(cfg.RenderMode);
        if (TimeGUI::Combo("Render Mode", &renderIdx, renderModes, 4))
        {
            cfg.RenderMode = static_cast<EParticleRenderMode>(renderIdx);
            m_Emitter.Configure(cfg);
            dirty = true;
        }

        if (cfg.RenderMode == EParticleRenderMode::TexturedQuad)
        {
            dirty |= DrawPortableAssetPicker("Texture", cfg.TexturePath, "Texture2D");
            dirty |= TimeGUI::Checkbox("Align To Velocity", &cfg.bAlignToVelocity);
            if (cfg.bAlignToVelocity)
                dirty |= TimeGUI::DragFloat("Stretch By Speed", &cfg.StretchBySpeed, 0.05f, 0.0f, 8.0f);

            float32 grid[2] = {cfg.FlipBookGrid.x, cfg.FlipBookGrid.y};
            if (TimeGUI::DragFloat2("FlipBook Grid", grid, 1.0f, 1.0f, 16.0f))
            {
                cfg.FlipBookGrid = TEVector2(Max(1.0f, grid[0]), Max(1.0f, grid[1]));
                dirty = true;
            }
            const char *fbModes[] = {"None", "Play By FPS", "Play Over Life", "Random Static"};
            int fbIdx = static_cast<int>(cfg.FlipBookMode);
            if (TimeGUI::Combo("FlipBook Mode", &fbIdx, fbModes, 4))
            {
                cfg.FlipBookMode = static_cast<EParticleFlipBookMode>(fbIdx);
                dirty = true;
            }
            if (cfg.FlipBookMode == EParticleFlipBookMode::PlayByFPS)
                dirty |= TimeGUI::DragFloat("FlipBook FPS", &cfg.FlipBookFPS, 0.5f, 1.0f, 60.0f);

            float32 pan[2] = {cfg.UVPanSpeed.x, cfg.UVPanSpeed.y};
            if (TimeGUI::DragFloat2("UV Pan Speed", pan, 0.05f))
            {
                cfg.UVPanSpeed = TEVector2(pan[0], pan[1]);
                dirty = true;
            }
        }

        if (cfg.RenderMode == EParticleRenderMode::Streak || cfg.RenderMode == EParticleRenderMode::Ribbon)
            dirty |= TimeGUI::DragFloat("Streak Length", &cfg.StreakLength, 0.005f, 0.01f, 0.5f);

        if (cfg.RenderMode == EParticleRenderMode::Ribbon || cfg.TrailLength > 0)
        {
            dirty |= DrawPortableAssetPicker("Ribbon Texture (opt)", cfg.TexturePath, "Texture2D");
            if (TimeGUI::DragInt("Trail Length", &cfg.TrailLength, 1, 0,
                                 static_cast<int>(kMaxParticleTrailPoints)))
            {
                TELockGuard<TEMutex> lock(m_PreviewMutex);
                m_Emitter.Configure(cfg);
                dirty = true;
            }
            dirty |= TimeGUI::DragFloat("Trail Interval", &cfg.TrailRecordInterval, 0.005f, 0.005f, 0.25f);
        }
        dirty |= TimeGUI::DragFloat("Warmup Time (s)", &cfg.WarmupTime, 0.05f, 0.0f, 5.0f);
    }

    if (TimeGUI::CollapsingHeader("Timing, Shape & Bursts", TimeGUITreeNodeFlags_DefaultOpen))
    {
        dirty |= TimeGUI::DragFloat("Spawn Rate", &cfg.SpawnRate, 1.0f, 0.0f, 2000.0f);
        dirty |= TimeGUI::DragFloat("Duration (0=Inf)", &cfg.Duration, 0.1f, 0.0f, 60.0f);
        dirty |= TimeGUI::Checkbox("Looping", &cfg.bLooping);
        dirty |= TimeGUI::DragFloat("Start Delay", &cfg.StartDelay, 0.05f, 0.0f, 10.0f);
        dirty |= TimeGUI::DragFloat("Lifetime Min", &cfg.LifetimeMin, 0.05f, 0.05f, 10.0f);
        dirty |= TimeGUI::DragFloat("Lifetime Max", &cfg.LifetimeMax, 0.05f, 0.05f, 10.0f);

        const char *shapes[] = {"Point", "Circle", "Box", "Cone", "Line"};
        int shapeIdx = static_cast<int>(cfg.Shape);
        if (TimeGUI::Combo("Shape", &shapeIdx, shapes, 5))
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
            float32 ext[2] = {cfg.ShapeBoxExtents.x, cfg.ShapeBoxExtents.y};
            if (TimeGUI::DragFloat2("Box Extents", ext, 1.0f, 0.0f, 500.0f))
            {
                cfg.ShapeBoxExtents = TEVector2(ext[0], ext[1]);
                dirty = true;
            }
        }
        if (cfg.Shape == EParticleShape::Line)
            dirty |= TimeGUI::DragFloat("Line Length", &cfg.ShapeLineLength, 1.0f, 0.0f, 600.0f);

        TimeGUI::Text("Scheduled Bursts");
        int32 remBurst = -1;
        for (size_t i = 0; i < cfg.BurstList.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int>(i));
            ParticleBurstEntry &b = cfg.BurstList[i];
            TimeGUI::SetNextItemWidth(60.0f);
            dirty |= TimeGUI::DragFloat("T", &b.Time, 0.05f, 0.0f, 30.0f);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(55.0f);
            dirty |= TimeGUI::DragInt("N", &b.Count, 1, 1, 512);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(50.0f);
            dirty |= TimeGUI::DragInt("Cyc", &b.Cycles, 1, 0, 100);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(55.0f);
            dirty |= TimeGUI::DragFloat("Int", &b.Interval, 0.05f, 0.05f, 10.0f);
            TimeGUI::SameLine();
            if (TimeGUI::Button("X"))
                remBurst = static_cast<int32>(i);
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

    if (TimeGUI::CollapsingHeader("Velocity, Size, Rotation & Color", TimeGUITreeNodeFlags_DefaultOpen))
    {
        float32 vel[2] = {cfg.InitialVelocity.x, cfg.InitialVelocity.y};
        if (TimeGUI::DragFloat2("Initial Velocity", vel, 1.0f))
        {
            cfg.InitialVelocity = TEVector2(vel[0], vel[1]);
            dirty = true;
        }
        dirty |= TimeGUI::DragFloat("Velocity Spread", &cfg.VelocitySpread, 1.0f, 0.0f, 500.0f);
        float32 spd[2] = {cfg.SpeedScaleMin, cfg.SpeedScaleMax};
        if (TimeGUI::DragFloat2("Speed Scale Min/Max", spd, 0.05f, 0.0f, 5.0f))
        {
            cfg.SpeedScaleMin = spd[0];
            cfg.SpeedScaleMax = spd[1];
            dirty = true;
        }
        dirty |= TimeGUI::DragFloat("Size Start", &cfg.SizeStart, 0.25f, 1.0f, 128.0f);
        dirty |= TimeGUI::DragFloat("Size End", &cfg.SizeEnd, 0.25f, 0.0f, 128.0f);
        float32 sr[2] = {cfg.SizeRandomMin, cfg.SizeRandomMax};
        if (TimeGUI::DragFloat2("Size Rand Min/Max", sr, 0.05f, 0.1f, 5.0f))
        {
            cfg.SizeRandomMin = sr[0];
            cfg.SizeRandomMax = sr[1];
            dirty = true;
        }
        float32 rs[2] = {cfg.RotationStartMinDeg, cfg.RotationStartMaxDeg};
        if (TimeGUI::DragFloat2("Rotation Deg Min/Max", rs, 1.0f, -360.0f, 360.0f))
        {
            cfg.RotationStartMinDeg = rs[0];
            cfg.RotationStartMaxDeg = rs[1];
            dirty = true;
        }
        float32 av[2] = {cfg.AngularVelocityMinDeg, cfg.AngularVelocityMaxDeg};
        if (TimeGUI::DragFloat2("Ang Vel Deg/s Min/Max", av, 1.0f, -720.0f, 720.0f))
        {
            cfg.AngularVelocityMinDeg = av[0];
            cfg.AngularVelocityMaxDeg = av[1];
            dirty = true;
        }
        auto cs = cfg.ColorStart.GetValue();
        float32 csArr[4] = {cs.r, cs.g, cs.b, cs.a};
        if (TimeGUI::ColorEdit4("Color Start", csArr))
        {
            cfg.ColorStart = TEColor(csArr[0], csArr[1], csArr[2], csArr[3]);
            dirty = true;
        }
        auto ce = cfg.ColorEnd.GetValue();
        float32 ceArr[4] = {ce.r, ce.g, ce.b, ce.a};
        if (TimeGUI::ColorEdit4("Color End", ceArr))
        {
            cfg.ColorEnd = TEColor(ceArr[0], ceArr[1], ceArr[2], ceArr[3]);
            dirty = true;
        }
        dirty |= TimeGUI::SliderFloat("Color Variation", &cfg.ColorVariation, 0.0f, 1.0f);
    }

    if (TimeGUI::CollapsingHeader("Over-Lifetime Curves & Gradients", 0))
    {
        DrawFloatCurveEditor("Size Over Life", "SizeCurve", cfg.SizeOverLife, cfg.SizeCurvePath, depsDirty);
        TimeGUI::Separator();
        DrawFloatCurveEditor("Alpha Over Life", "AlphaCurve", cfg.AlphaOverLife, cfg.AlphaCurvePath, depsDirty);
        TimeGUI::Separator();
        DrawFloatCurveEditor("Drag Over Life", "DragCurve", cfg.DragOverLife, cfg.DragCurvePath, depsDirty);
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
            float32 rgba[4] = {cfg.ColorOverLife.R.Keys[s].Value, cfg.ColorOverLife.G.Keys[s].Value,
                               cfg.ColorOverLife.B.Keys[s].Value, cfg.ColorOverLife.A.Keys[s].Value};
            TimeGUI::SetNextItemWidth(60.0f);
            if (TimeGUI::DragFloat("T", &tVal, 0.01f, 0.0f, 1.0f))
            {
                cfg.ColorOverLife.R.Keys[s].Time = tVal;
                cfg.ColorOverLife.G.Keys[s].Time = tVal;
                cfg.ColorOverLife.B.Keys[s].Time = tVal;
                cfg.ColorOverLife.A.Keys[s].Time = tVal;
                dirty = true;
            }
            TimeGUI::SameLine();
            if (TimeGUI::ColorEdit4("##StopCol", rgba))
            {
                cfg.ColorOverLife.R.Keys[s].Value = rgba[0];
                cfg.ColorOverLife.G.Keys[s].Value = rgba[1];
                cfg.ColorOverLife.B.Keys[s].Value = rgba[2];
                cfg.ColorOverLife.A.Keys[s].Value = rgba[3];
                dirty = true;
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("X"))
                remStop = static_cast<int32>(s);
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

    if (TimeGUI::CollapsingHeader("Forces & PhysicsWorld Collision", 0))
    {
        float32 grav[2] = {cfg.Gravity.x, cfg.Gravity.y};
        if (TimeGUI::DragFloat2("Gravity", grav, 1.0f))
        {
            cfg.Gravity = TEVector2(grav[0], grav[1]);
            dirty = true;
        }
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
            float32 p[2] = {fp.Position.x, fp.Position.y};
            if (TimeGUI::DragFloat2("Pos", p, 2.0f))
            {
                fp.Position = TEVector2(p[0], p[1]);
                dirty = true;
            }
            TimeGUI::SetNextItemWidth(80.0f);
            dirty |= TimeGUI::DragFloat("Str", &fp.Strength, 10.0f, -2000.0f, 2000.0f);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(80.0f);
            dirty |= TimeGUI::DragFloat("Rad", &fp.Radius, 5.0f, 10.0f, 1000.0f);
            TimeGUI::SameLine();
            if (TimeGUI::Button("X"))
                remAttr = static_cast<int32>(i);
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
        const char *physModes[] = {"None", "Scene Raycast (PhysicsWorld)", "Physics Bodies (PhysicsWorld)"};
        int physIdx = static_cast<int>(cfg.PhysicsMode);
        if (TimeGUI::Combo("Physics Mode", &physIdx, physModes, 3))
        {
            cfg.PhysicsMode = static_cast<EParticlePhysicsMode>(physIdx);
            m_Emitter.Configure(cfg);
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
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_Emitter.ReloadDependencies();
        dirty = true;
    }
    if (dirty)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

void ParticleFXAssetEditor::DrawModulesAndChaining(EditorTab &tab)
{
    EnsureLoaded(tab);
    auto &cfg = m_Emitter.GetConfig();
    bool depsChanged = false;

    depsChanged |= DrawPortableAssetPicker("Param Collection", cfg.ParamCollectionPath, "ParticleParamCollection");

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Text("Modules (%zu)", cfg.ModulePaths.Num());
    int32 removeModIdx = -1;
    for (size_t i = 0; i < cfg.ModulePaths.Num(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        TEString modLabel = "Module " + TEString::FromInt(static_cast<int32>(i + 1));
        depsChanged |= DrawPortableAssetPicker(modLabel, cfg.ModulePaths[i], "ParticleModule");
        TimeGUI::SameLine();
        if (EditorUtils::DangerButton("X##RemMod", TEVector2(26.0f, 22.0f)))
            removeModIdx = static_cast<int32>(i);
        TimeGUI::PopID();
    }
    if (removeModIdx >= 0)
    {
        cfg.ModulePaths.RemoveAt(static_cast<size_t>(removeModIdx));
        depsChanged = true;
    }
    if (EditorUtils::SuccessIconButton("+ Add Module", "UI/AddIcon", TEVector2(130.0f, 24.0f)))
        cfg.ModulePaths.Add("");

    auto drawSubList = [&](const char *heading, const char *idPrefix, TEArray<ParticleSubEmitterEntry> &list,
                           int32 defaultBurst)
    {
        TimeGUI::Spacing();
        TimeGUI::Text("%s (%zu)", heading, list.Num());
        TimeGUI::PushID(idPrefix);
        int32 remIdx = -1;
        for (size_t i = 0; i < list.Num(); ++i)
        {
            TimeGUI::PushID(static_cast<int>(i));
            depsChanged |= DrawPortableAssetPicker("Sub-FX", list[i].Path, "ParticleFX");
            TimeGUI::SetNextItemWidth(70.0f);
            if (TimeGUI::DragInt("Burst", &list[i].BurstCount, 1, 0, 64))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(75.0f);
            if (TimeGUI::SliderFloat("Chance", &list[i].SpawnChance, 0.0f, 1.0f))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            TimeGUI::SameLine();
            if (EditorUtils::DangerButton("X##RemSub", TEVector2(26.0f, 22.0f)))
                remIdx = static_cast<int32>(i);
            TimeGUI::SetNextItemWidth(80.0f);
            if (TimeGUI::SliderFloat("Vel Inh", &list[i].VelocityInherit, 0.0f, 1.0f))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            TimeGUI::SameLine();
            float32 off[2] = {list[i].PositionOffset.x, list[i].PositionOffset.y};
            TimeGUI::SetNextItemWidth(120.0f);
            if (TimeGUI::DragFloat2("Offset", off, 1.0f))
            {
                list[i].PositionOffset = TEVector2(off[0], off[1]);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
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

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Text("Multi-Sub-Emitter Chaining");
    drawSubList("OnSpawn", "SubSpawn", cfg.SubEmittersOnSpawn, 1);
    drawSubList("OnDeath", "SubDeath", cfg.SubEmittersOnDeath, 1);
    drawSubList("OnCollision", "SubCollision", cfg.SubEmittersOnCollision, 2);

    if (depsChanged)
    {
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_Emitter.ReloadDependencies();
        m_Emitter.CompileScripts();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void ParticleFXAssetEditor::DrawEventsPanel(EditorTab &tab)
{
    EnsureLoaded(tab);
    auto &cfg = m_Emitter.GetConfig();
    bool depsChanged = false;
    bool dirty = false;

    TimeGUI::TextColored(TEColor(0.45f, 0.85f, 1.0f, 1.0f), "Custom Event Handlers");
    TimeGUI::TextDisabled("Call from C++/TScript: TriggerEvent(\"EventName\"), TriggerEventAt(\"EventName\", pos), or emit_event(\"EventName\")");
    TimeGUI::Separator();

    int32 remIdx = -1;
    for (size_t i = 0; i < cfg.CustomEvents.Num(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        ParticleCustomEventEntry &ev = cfg.CustomEvents[i];

        TimeGUI::SetNextItemWidth(160.0f);
        if (TimeGUI::InputText("Event Name", ev.EventName))
            dirty = true;
        TimeGUI::SameLine();
        if (EditorUtils::PrimaryButton("Test", TEVector2(54.0f, 22.0f)))
        {
            TELockGuard<TEMutex> lock(m_PreviewMutex);
            m_Emitter.TriggerEvent(ev.EventName, TEVector2(0.0f, 0.0f));
        }
        TimeGUI::SameLine();
        if (EditorUtils::DangerButton("X##DelEv", TEVector2(26.0f, 22.0f)))
            remIdx = static_cast<int32>(i);

        depsChanged |= DrawPortableAssetPicker("Sub-Emitter FX", ev.SubEmitterPath, "ParticleFX");
        TimeGUI::SetNextItemWidth(90.0f);
        if (TimeGUI::DragInt("Burst", &ev.BurstCount, 1, 0, 256))
            dirty = true;
        TimeGUI::SameLine();
        if (TimeGUI::Checkbox("Use Event Pos", &ev.bUseEventPosition))
            dirty = true;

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
        TELockGuard<TEMutex> lock(m_PreviewMutex);
        m_Emitter.ReloadDependencies();
        dirty = true;
    }
    if (dirty)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

TEString ParticleModuleAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "ParticleModule: " + name +
           "\n"
           "Param: Strength|float|1.0\n"
           "---TSCRIPT---\n"
           "// Reusable ParticleModule TScript\n"
           "on_update(float dt) {\n"
           "}\n";
}

void ParticleModuleAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextColored(TEColor(1.0f, 0.72f, 0.35f, 1.0f), "Particle Module");
    const char *stages[] = {"Spawn", "Update", "Collision", "Render"};
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::Combo("Stage", &m_StageIdx, stages, 4);
    TimeGUI::Separator();
    DrawVariableContainer(tab, state);
}

void ParticleModuleAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/ParticleModuleIcon", min, max);
}

TEString ParticleParamCollectionAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "ParticleParamCollection: " + name +
           "\n"
           "Property: wind_strength|Float|1.00\n";
}

void ParticleParamCollectionAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "ParticleFXPlugin/ParticleParamCollectionIcon", min, max);
}

bool ParticleParamCollectionAssetEditor::SaveTab(EditorTab &tab)
{
    bool ok = DataAssetEditor::SaveTab(tab);
    if (ok)
        ParticleParamCollection::NotifyModified();
    return ok;
}
