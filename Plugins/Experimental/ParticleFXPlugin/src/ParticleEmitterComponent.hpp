#pragma once

#include "PreRequisites.h"
#include "AssetRegistry.hpp"
#include "AssetWorld.hpp"
#include "ParticleFXAsset.hpp"
#include "Project/Project.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "SceneManager.hpp"
#include "Texture.hpp"
#include "Threading/Threading.hpp"
#include "Utils/TEFileSystem.hpp"

class EntityManager;
class ParticleEmitterComponent;

// ============================================================================
// ParticleFXSystem — Dense Contiguous SoA Simulation Slot Pool & ECS System
// Keeps ParticleEmitterComponent pure-data & tiny (~120 B) inside 16 KB chunks.
// ============================================================================
class ParticleFXSystem
{
public:
    static constexpr uint32 InvalidSlot = 0xFFFFFFFFu;

    static void Register();
    static void Unregister();
    static void Shutdown();

    static uint32 AcquireSlot();
    static void ReleaseSlot(uint32 slot);
    static ParticleEmitter *GetEmitter(uint32 slot);
    static TEMutex *GetSlotMutex(uint32 slot);
    static bool LoadEffectIntoSlot(uint32 slot, const TEString &rawOrRelPath,
                                   const TEVector2 &warmupOrigin = TEVector2(0.0f, 0.0f));
    static TEString GetLoadedPath(uint32 slot);
    static uint32 GetActiveSlotCount();

    // Cached Texture resolver (dereferences Texture2D .teasset ImagePath automatically)
    static TERef<Texture> ResolveTexture(const TEString &path, const TEString &sourceDir = "");
    static void ClearTextureCache();

    // Registered ESystemPhase::Logic ECS system using ComponentQuery<TransformComponent, ParticleEmitterComponent>
    static void UpdateSystem(EntityManager &em, float dt);

    // Editor-only preview tick (invoked by Scene::OnUpdateEditor when bPreviewInEditor == true)
    static void TickEditorPreview(ParticleEmitterComponent &comp, float dt);
};

// ============================================================================
// ParticleEmitterComponent — Pure-Data ECS Component (zero embedded pools)
// ============================================================================
TE_CLASS(Component, DisplayName = "Particle Emitter", Category = "VFX", IconKey = "ParticleFXPlugin/ParticleFXIcon")
class ParticleEmitterComponent
{
public:
    GENERATED_BODY(ParticleEmitterComponent)

    TE_PROPERTY(DisplayName = "Effect Asset")
    TESoftObjectPtr<ParticleFXAsset> EffectAsset;

    TE_PROPERTY(DisplayName = "Auto Play")
    bool AutoPlay = true;

    TE_PROPERTY(DisplayName = "Preview In Editor")
    bool bPreviewInEditor = false;

    TE_PROPERTY(DisplayName = "World Scale")
    float WorldScale = 1.0f;

    TE_PROPERTY(DisplayName = "Show Frame")
    bool bShowFrame = true;

    TE_PROPERTY(DisplayName = "Show Frame in Game")
    bool bShowFrameInGame = false;

    TE_PROPERTY(DisplayName = "Frame Color")
    TEColor FrameColor = TEColor(0.10f, 0.12f, 0.17f, 0.85f);

    // Transient O(1) index into ParticleFXSystem's dense slot pool (not serialized / not reflected)
    mutable uint32 SimSlot = ParticleFXSystem::InvalidSlot;

    ParticleEmitterComponent() = default;
    ~ParticleEmitterComponent() = default;

    // Cloned entities (e.g. Editor -> Runtime Play scene snapshot) must acquire their own
    // isolated SimSlot so runtime world-space simulation never mutates editor preview state.
    ParticleEmitterComponent(const ParticleEmitterComponent &other)
        : EffectAsset(other.EffectAsset), AutoPlay(other.AutoPlay), bPreviewInEditor(other.bPreviewInEditor),
          WorldScale(other.WorldScale), bShowFrame(other.bShowFrame), bShowFrameInGame(other.bShowFrameInGame),
          FrameColor(other.FrameColor), SimSlot(ParticleFXSystem::InvalidSlot)
    {
    }

    ParticleEmitterComponent &operator=(const ParticleEmitterComponent &other)
    {
        if (this != &other)
        {
            EffectAsset = other.EffectAsset;
            AutoPlay = other.AutoPlay;
            bPreviewInEditor = other.bPreviewInEditor;
            WorldScale = other.WorldScale;
            bShowFrame = other.bShowFrame;
            bShowFrameInGame = other.bShowFrameInGame;
            FrameColor = other.FrameColor;
            SimSlot = ParticleFXSystem::InvalidSlot;
        }
        return *this;
    }

    ParticleEmitterComponent(ParticleEmitterComponent &&other) noexcept = default;
    ParticleEmitterComponent &operator=(ParticleEmitterComponent &&other) noexcept = default;

    TEString ResolveEffectPath() const
    {
        TEString path = EffectAsset.Path;
        if (path.IsEmpty() && EffectAsset.Handle != 0)
            path = AssetRegistry::GetPath(EffectAsset.Handle);
        if (path.IsEmpty())
            return "";
        if (TEFileSystem::Exists(path))
            return path;
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty())
        {
            TEString stripped = ParticleEmitter::StripLeadingAssetsPrefix(path);
            TEString candidate = assetDir / stripped;
            if (TEFileSystem::Exists(candidate))
                return candidate;
            TEString rawCand = assetDir / path;
            if (TEFileSystem::Exists(rawCand))
                return rawCand;
        }
        return path;
    }

    uint32 EnsureSlot() const
    {
        if (SimSlot == ParticleFXSystem::InvalidSlot)
            SimSlot = ParticleFXSystem::AcquireSlot();
        return SimSlot;
    }

    void LoadEffect(const TEVector2 &warmupOrigin = TEVector2(0.0f, 0.0f)) const
    {
        TEString resolved = ResolveEffectPath();
        if (resolved.IsEmpty() || !TEFileSystem::Exists(resolved))
            return;
        const uint32 slot = EnsureSlot();
        ParticleFXSystem::LoadEffectIntoSlot(slot, resolved, warmupOrigin);
    }

    void OnAttach() { LoadEffect(); }

    void OnDetach()
    {
        if (SimSlot != ParticleFXSystem::InvalidSlot)
        {
            ParticleFXSystem::ReleaseSlot(SimSlot);
            SimSlot = ParticleFXSystem::InvalidSlot;
        }
    }

    void OnPropertyChanged(const TEString &propertyName)
    {
        if (propertyName == "EffectAsset")
            LoadEffect();
        else if (propertyName == "bPreviewInEditor" && !bPreviewInEditor)
        {
            if (ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot))
                em->Reset();
        }
    }

    // Invoked by Scene::OnUpdateEditor for bPreviewInEditor. During runtime Play/Simulate,
    // ParticleFXSystem::UpdateSystem drives all emitters linearly via ComponentQuery.
    void Tick(float deltaTime)
    {
        auto activeScene = SceneManager::Get().GetActiveScene();
        if (activeScene && activeScene->IsRuntimeRunning())
            return;
        ParticleFXSystem::TickEditorPreview(*this, deltaTime);
    }

    TE_FUNCTION()
    void Play() { AutoPlay = true; }

    TE_FUNCTION()
    void Stop() { AutoPlay = false; }

    TE_FUNCTION()
    void Burst(int32 count)
    {
        if (count <= 0)
            return;
        LoadEffectIfNeeded();
        if (ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot))
            em->EmitBurst(count, TEVector2(0.0f, 0.0f));
    }

    TE_FUNCTION()
    bool TriggerEvent(const TEString &eventName)
    {
        LoadEffectIfNeeded();
        if (ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot))
            return em->TriggerEvent(eventName, TEVector2(0.0f, 0.0f));
        return false;
    }

    TE_FUNCTION()
    bool TriggerEventAt(const TEString &eventName, const TEVector2 &worldPos)
    {
        LoadEffectIfNeeded();
        if (ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot))
        {
            const float scale = Max(0.0001f, WorldScale * 0.01f);
            return em->TriggerEvent(eventName, TEVector2(worldPos.x / scale, worldPos.y / scale));
        }
        return false;
    }

    TE_FUNCTION()
    void Reset()
    {
        if (ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot))
            em->Reset();
    }

    TE_FUNCTION()
    void SetEffectAssetPath(const TEString &path)
    {
        EffectAsset.Path = path;
        LoadEffect();
    }

    TE_FUNCTION()
    uint32 GetActiveParticleCount() const
    {
        const ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot);
        return em ? em->GetActiveCount() : 0u;
    }

    TE_FUNCTION()
    uint32 GetPhysicsBodyCount() const
    {
        const ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot);
        return em ? em->GetPhysicsBodyCount() : 0u;
    }

    TE_FUNCTION()
    bool IsPlaying() const { return AutoPlay; }

    TE_FUNCTION()
    void SetWorldScale(float scale) { WorldScale = scale; }

    void LoadEffectIfNeeded(const TEVector2 &warmupOrigin = TEVector2(0.0f, 0.0f)) const
    {
        TEString path = EffectAsset.Path;
        if (path.IsEmpty() && EffectAsset.Handle != 0)
            path = AssetRegistry::GetPath(EffectAsset.Handle);
        if (path.IsEmpty())
            return;
        if (SimSlot == ParticleFXSystem::InvalidSlot || ParticleFXSystem::GetLoadedPath(SimSlot) != ResolveEffectPath())
            LoadEffect(warmupOrigin);
    }

    void OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel, const TERef<Material> &material) const
    {
        (void)material;
        if (!renderer)
            return;

        TEVector2 entityOrigin(worldModel[3][0], worldModel[3][1]);
        auto activeScene = SceneManager::Get().GetActiveScene();
        const bool isPlaying = activeScene && activeScene->IsRuntimeRunning();
        const float safeScale = Max(0.0001f, WorldScale * 0.01f);
        const TEVector2 warmupOrigin =
            isPlaying ? TEVector2(entityOrigin.x / safeScale, entityOrigin.y / safeScale) : TEVector2(0.0f, 0.0f);
        LoadEffectIfNeeded(warmupOrigin);
        const ParticleEmitter *em = ParticleFXSystem::GetEmitter(SimSlot);
        const bool drawFrame = isPlaying ? bShowFrameInGame : bShowFrame;
        if (drawFrame)
        {
            renderer->DrawQuad(entityOrigin, TEVector2(3.10f, 2.20f), FrameColor);
            renderer->DrawRectOutline(entityOrigin, TEVector2(3.10f, 2.20f), 0.03f,
                                      TEColor(0.28f, 0.34f, 0.46f, 0.90f));
        }

        if (!em)
            return;

        TEMutex *slotMutex = ParticleFXSystem::GetSlotMutex(SimSlot);
        if (slotMutex)
        {
            TELockGuard<TEMutex> lock(*slotMutex);
            const float scale = WorldScale * 0.01f;
            const bool isLocal = (em->GetConfig().Space == EParticleSpace::Local);
            const TEVector2 renderOrigin = (isPlaying && !isLocal) ? TEVector2(0.0f, 0.0f) : entityOrigin;
            DrawEmitterRecursive(renderer, renderOrigin, scale, *em,
                                 em->GetSourceDir().IsEmpty() ? ResolveEffectPath().GetParentPath()
                                                              : em->GetSourceDir());
        }
    }

    static void DrawEmitterRecursive(Renderer2D *renderer, const TEVector2 &origin, float scale,
                                     const ParticleEmitter &emitter, const TEString &sourceDir)
    {
        const auto &pool = emitter.GetParticles();
        const uint32 count = Min(pool.GetCount(), pool.GetCapacity());
        if (count > 0)
        {
            const auto &cfg = emitter.GetConfig();
            const EParticleBlendMode blendMode = cfg.BlendMode;
            const EParticleRenderMode renderMode = cfg.RenderMode;
            const bool isAdditive = (blendMode == EParticleBlendMode::Additive);
            const int rhiBlend = isAdditive ? 1 : (blendMode == EParticleBlendMode::Multiply ? 2 : 0);

            if (renderMode == EParticleRenderMode::TexturedQuad)
            {
                TERef<Texture> tex = ParticleFXSystem::ResolveTexture(cfg.TexturePath, sourceDir);
                TEArray<QuadInstanceData2D> instances;
                instances.Reserve(count);
                for (uint32 i = 0; i < count; ++i)
                {
                    QuadInstanceData2D q;
                    q.Position = TEVector(origin.x + pool.PosX[i] * scale, origin.y + pool.PosY[i] * scale, 0.0f);
                    const float sz = Max(0.02f, pool.Size[i] * scale);
                    q.Rotation = pool.Rotation[i];
                    q.Scale = TEVector2(sz, sz);
                    if (cfg.bAlignToVelocity)
                    {
                        const float vx = pool.VelX[i];
                        const float vy = pool.VelY[i];
                        const float speed = Sqrt(vx * vx + vy * vy);
                        if (speed > 1.0f)
                        {
                            q.Rotation = Atan2(vy, vx);
                            const float stretch = 1.0f + (speed * 0.01f) * Max(0.0f, cfg.StretchBySpeed);
                            q.Scale = TEVector2(sz * stretch, sz);
                        }
                    }
                    const float a = pool.ColorA[i];
                    const float rgbMul = isAdditive ? a : 1.0f;
                    q.Color = TEVector4(pool.ColorR[i] * rgbMul, pool.ColorG[i] * rgbMul, pool.ColorB[i] * rgbMul, a);
                    q.UVRect = ParticleEmitter::ComputeParticleUV(cfg, pool.FlipBookFrame[i], emitter.GetElapsedTime());
                    q.EntityID = -1;
                    instances.Add(q);
                }

                if (rhiBlend != 0)
                {
                    renderer->Flush();
                    RenderCommand::SetBlendMode(rhiBlend);
                    renderer->DrawInstancedQuads(instances, tex);
                    renderer->Flush();
                    RenderCommand::SetBlendMode(0);
                }
                else
                {
                    renderer->DrawInstancedQuads(instances, tex);
                }
            }
            else if (renderMode == EParticleRenderMode::Streak || renderMode == EParticleRenderMode::Ribbon)
            {
                if (rhiBlend != 0)
                {
                    renderer->Flush();
                    RenderCommand::SetBlendMode(rhiBlend);
                }

                const float streakMul = Max(0.01f, cfg.StreakLength);
                const bool hasTrailHistory = (pool.GetTrailMaxPoints() > 0);
                TERef<Texture> ribbonTex = (renderMode == EParticleRenderMode::Ribbon && !cfg.TexturePath.IsEmpty())
                                               ? ParticleFXSystem::ResolveTexture(cfg.TexturePath, sourceDir)
                                               : nullptr;
                if (renderMode == EParticleRenderMode::Ribbon)
                {
                    if (hasTrailHistory)
                    {
                        // Smooth camera-facing width-tapered, alpha-faded quad strip (optional scrolling ribbon
                        // texture)
                        const float uvPan = cfg.UVPanSpeed.x * emitter.GetElapsedTime();
                        for (uint32 i = 0; i < count; ++i)
                        {
                            const uint8 pts = pool.GetTrailPointCount(i);
                            if (pts < 2)
                                continue;
                            const float baseA = pool.ColorA[i];
                            const float baseR = pool.ColorR[i];
                            const float baseG = pool.ColorG[i];
                            const float baseB = pool.ColorB[i];
                            const float baseHalfW = Max(0.008f, pool.Size[i] * scale * 0.34f);

                            TEVector2 trailPts[kMaxParticleTrailPoints];
                            uint8 valid = 0;
                            for (uint8 k = 0; k < pts && k < kMaxParticleTrailPoints; ++k)
                            {
                                float tx = 0.0f, ty = 0.0f;
                                if (!pool.GetTrailPoint(i, k, tx, ty))
                                    break;
                                trailPts[valid++] = TEVector2(origin.x + tx * scale, origin.y + ty * scale);
                            }
                            if (valid < 2)
                                continue;

                            TEVector2 normals[kMaxParticleTrailPoints];
                            for (uint8 k = 0; k < valid; ++k)
                            {
                                TEVector2 dir;
                                if (k == 0)
                                    dir = trailPts[0] - trailPts[1];
                                else if (k + 1 == valid)
                                    dir = trailPts[k - 1] - trailPts[k];
                                else
                                    dir = trailPts[k - 1] - trailPts[k + 1];
                                float len = dir.Length();
                                normals[k] =
                                    (len > 1e-5f) ? TEVector2(-dir.y / len, dir.x / len) : TEVector2(0.0f, 1.0f);
                            }

                            for (uint8 k = 0; k + 1 < valid; ++k)
                            {
                                const float t0 = static_cast<float>(k) / static_cast<float>(valid - 1);
                                const float t1 = static_cast<float>(k + 1) / static_cast<float>(valid - 1);
                                const float w0 = baseHalfW * (1.0f - t0 * 0.92f);
                                const float w1 = baseHalfW * (1.0f - t1 * 0.92f);
                                const float a0 = baseA * (1.0f - t0) * 0.92f;
                                const float a1 = baseA * (1.0f - t1) * 0.92f;
                                const float m0 = isAdditive ? a0 : 1.0f;
                                const float m1 = isAdditive ? a1 : 1.0f;
                                const TEVector4 c0(baseR * m0, baseG * m0, baseB * m0, a0);
                                const TEVector4 c1(baseR * m1, baseG * m1, baseB * m1, a1);

                                const TEVector2 p0 = trailPts[k] - normals[k] * w0;
                                const TEVector2 p1 = trailPts[k] + normals[k] * w0;
                                const TEVector2 p2 = trailPts[k + 1] + normals[k + 1] * w1;
                                const TEVector2 p3 = trailPts[k + 1] - normals[k + 1] * w1;

                                renderer->DrawTexturedQuadCorners(
                                    p0, p1, p2, p3, c0, c0, c1, c1, TEVector2(t0 + uvPan, 0.0f),
                                    TEVector2(t0 + uvPan, 1.0f), TEVector2(t1 + uvPan, 1.0f),
                                    TEVector2(t1 + uvPan, 0.0f), ribbonTex);
                            }
                        }
                    }
                    else if (count > 1)
                    {
                        for (uint32 i = 1; i < count; ++i)
                        {
                            TEVector2 p0(origin.x + pool.PosX[i - 1] * scale, origin.y + pool.PosY[i - 1] * scale);
                            TEVector2 p1(origin.x + pool.PosX[i] * scale, origin.y + pool.PosY[i] * scale);
                            const float dx = p1.x - p0.x;
                            const float dy = p1.y - p0.y;
                            if (dx * dx + dy * dy > 1.25f)
                                continue;
                            const float a = pool.ColorA[i];
                            const float rgbMul = isAdditive ? a : 1.0f;
                            const float thickness = Max(0.015f, pool.Size[i] * scale * 0.28f);
                            renderer->DrawLine(p0, p1, thickness,
                                               TEColor(pool.ColorR[i] * rgbMul, pool.ColorG[i] * rgbMul,
                                                       pool.ColorB[i] * rgbMul, a * 0.72f));
                        }
                    }
                }
                if (renderMode == EParticleRenderMode::Streak || !hasTrailHistory)
                {
                    for (uint32 i = 0; i < count; ++i)
                    {
                        TEVector2 head(origin.x + pool.PosX[i] * scale, origin.y + pool.PosY[i] * scale);
                        TEVector2 tail(head.x - pool.VelX[i] * scale * streakMul,
                                       head.y - pool.VelY[i] * scale * streakMul);
                        const float a = pool.ColorA[i];
                        const float rgbMul = isAdditive ? a : 1.0f;
                        const float thickness = Max(0.012f, pool.Size[i] * scale * 0.22f);
                        renderer->DrawLine(tail, head, thickness,
                                           TEColor(pool.ColorR[i] * rgbMul, pool.ColorG[i] * rgbMul,
                                                   pool.ColorB[i] * rgbMul, a * 0.90f));
                    }
                }

                if (rhiBlend != 0)
                {
                    renderer->Flush();
                    RenderCommand::SetBlendMode(0);
                }
            }
            else
            {
                TEArray<CircleInstanceData2D> instances;
                instances.Reserve(count * 3);
                for (uint32 i = 0; i < count; ++i)
                {
                    TEVector pos(origin.x + pool.PosX[i] * scale, origin.y + pool.PosY[i] * scale, 0.0f);
                    float baseRad = Max(0.02f, pool.Size[i] * scale * 0.45f);
                    float r = pool.ColorR[i];
                    float g = pool.ColorG[i];
                    float b = pool.ColorB[i];
                    float a = pool.ColorA[i];
                    const float rgbMul = isAdditive ? a : 1.0f;

                    CircleInstanceData2D halo;
                    halo.Position = pos;
                    halo.Radius = baseRad * 1.48f;
                    halo.Color = TEVector4(r * rgbMul * (isAdditive ? 0.14f : 1.0f),
                                           g * 0.85f * rgbMul * (isAdditive ? 0.14f : 1.0f),
                                           b * 0.5f * rgbMul * (isAdditive ? 0.14f : 1.0f), a * 0.28f);
                    halo.EntityID = -1;
                    instances.Add(halo);

                    CircleInstanceData2D body;
                    body.Position = pos;
                    body.Radius = baseRad;
                    body.Color =
                        TEVector4(r * rgbMul * (isAdditive ? 0.35f : 1.0f), g * rgbMul * (isAdditive ? 0.35f : 1.0f),
                                  b * rgbMul * (isAdditive ? 0.35f : 1.0f), a * 0.82f);
                    body.EntityID = -1;
                    instances.Add(body);

                    CircleInstanceData2D core;
                    core.Position = pos;
                    core.Radius = baseRad * 0.55f;
                    core.Color = TEVector4((r + (1.0f - r) * 0.65f) * rgbMul * (isAdditive ? 0.45f : 1.0f),
                                           (g + (1.0f - g) * 0.55f) * rgbMul * (isAdditive ? 0.45f : 1.0f),
                                           (b + (1.0f - b) * 0.40f) * rgbMul * (isAdditive ? 0.45f : 1.0f), a * 0.98f);
                    core.EntityID = -1;
                    instances.Add(core);
                }

                if (rhiBlend != 0)
                {
                    renderer->Flush();
                    RenderCommand::SetBlendMode(rhiBlend);
                    renderer->DrawInstancedCircles(instances);
                    renderer->Flush();
                    RenderCommand::SetBlendMode(0);
                }
                else
                {
                    renderer->DrawInstancedCircles(instances);
                }
            }
        }

        const auto &spawnSubs = emitter.GetSpawnSubEmitters();
        for (size_t i = 0; i < spawnSubs.Num(); ++i)
            if (spawnSubs[i])
                DrawEmitterRecursive(renderer, origin, scale, *spawnSubs[i],
                                     spawnSubs[i]->GetSourceDir().IsEmpty() ? sourceDir : spawnSubs[i]->GetSourceDir());
        const auto &deathSubs = emitter.GetDeathSubEmitters();
        for (size_t i = 0; i < deathSubs.Num(); ++i)
            if (deathSubs[i])
                DrawEmitterRecursive(renderer, origin, scale, *deathSubs[i],
                                     deathSubs[i]->GetSourceDir().IsEmpty() ? sourceDir : deathSubs[i]->GetSourceDir());
        const auto &colSubs = emitter.GetCollisionSubEmitters();
        for (size_t i = 0; i < colSubs.Num(); ++i)
            if (colSubs[i])
                DrawEmitterRecursive(renderer, origin, scale, *colSubs[i],
                                     colSubs[i]->GetSourceDir().IsEmpty() ? sourceDir : colSubs[i]->GetSourceDir());
        const auto &evSubs = emitter.GetCustomEventSubEmitters();
        for (size_t i = 0; i < evSubs.Num(); ++i)
            if (evSubs[i])
                DrawEmitterRecursive(renderer, origin, scale, *evSubs[i],
                                     evSubs[i]->GetSourceDir().IsEmpty() ? sourceDir : evSubs[i]->GetSourceDir());
    }
};
