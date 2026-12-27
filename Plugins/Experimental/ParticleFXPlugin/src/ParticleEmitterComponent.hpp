#pragma once

#include "PreRequisites.h"
#include "AssetWorld.hpp"
#include "AssetRegistry.hpp"
#include "Project/Project.hpp"
#include "ParticleFXAsset.hpp"
#include "RenderCommand.hpp"
#include "Renderer2D.hpp"
#include "SceneManager.hpp"
#include "Utils/TEFileSystem.hpp"

TE_CLASS(Component, DisplayName = "Particle Emitter", Category = "VFX")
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

    ParticleEmitterComponent() = default;
    ~ParticleEmitterComponent() = default;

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
            TEString candidate = assetDir / path;
            if (TEFileSystem::Exists(candidate))
                return candidate;
        }
        return path;
    }

    void LoadEffect() const
    {
        TEString resolved = ResolveEffectPath();
        if (resolved.IsEmpty() || !TEFileSystem::Exists(resolved))
            return;

        m_Emitter.Reset();
        m_Loaded = m_Emitter.LoadFromFile(resolved);
        m_LoadedPath = EffectAsset.Path;
    }

    void OnAttach() { LoadEffect(); }

    void OnPropertyChanged(const TEString &propertyName)
    {
        if (propertyName == "EffectAsset")
            LoadEffect();
        else if (propertyName == "bPreviewInEditor" && !bPreviewInEditor)
            m_Emitter.Reset();
    }

    void Tick(float deltaTime)
    {
        if (!EffectAsset.Path.IsEmpty() && (!m_Loaded || m_LoadedPath != EffectAsset.Path))
            LoadEffect();
        if (m_Loaded && AutoPlay)
            m_Emitter.Tick(deltaTime, TEVector2(0.0f, 0.0f));
    }

    void OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel, const TERef<Material> &material) const
    {
        (void)material;
        if (!renderer)
            return;

        if (!EffectAsset.Path.IsEmpty() && (!m_Loaded || m_LoadedPath != EffectAsset.Path))
            LoadEffect();

        TEVector2 origin(worldModel[3][0], worldModel[3][1]);
        auto activeScene = SceneManager::Get().GetActiveScene();
        const bool isPlaying = activeScene && activeScene->IsRuntimeRunning();
        const bool drawFrame = isPlaying ? bShowFrameInGame : bShowFrame;
        if (drawFrame)
        {
            renderer->DrawQuad(origin, TEVector2(3.10f, 2.20f), FrameColor);
            renderer->DrawRectOutline(origin, TEVector2(3.10f, 2.20f), 0.03f, TEColor(0.28f, 0.34f, 0.46f, 0.90f));
        }

        const float scale = WorldScale * 0.01f;
        DrawEmitterRecursive(renderer, origin, scale, m_Emitter);
    }

private:
    static void DrawEmitterRecursive(Renderer2D *renderer, const TEVector2 &origin, float scale,
                                     const ParticleEmitter &emitter)
    {
        const auto &pool = emitter.GetParticles();
        const uint32 count = pool.GetCount();
        if (count > 0)
        {
            const EParticleBlendMode blendMode = emitter.GetConfig().BlendMode;
            const bool isAdditive = (blendMode == EParticleBlendMode::Additive);
            const int rhiBlend = isAdditive ? 1 : (blendMode == EParticleBlendMode::Multiply ? 2 : 0);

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
                body.Color = TEVector4(r * rgbMul * (isAdditive ? 0.35f : 1.0f),
                                       g * rgbMul * (isAdditive ? 0.35f : 1.0f),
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

        if (const ParticleEmitter *subDeath = emitter.GetDeathSubEmitter())
            DrawEmitterRecursive(renderer, origin, scale, *subDeath);
        if (const ParticleEmitter *subCol = emitter.GetCollisionSubEmitter())
            DrawEmitterRecursive(renderer, origin, scale, *subCol);
    }

    mutable ParticleEmitter m_Emitter;
    mutable TEString m_LoadedPath = "";
    mutable bool m_Loaded = false;
};
