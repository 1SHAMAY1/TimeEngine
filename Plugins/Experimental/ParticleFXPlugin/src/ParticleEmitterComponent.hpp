#pragma once

#include "PreRequisites.h"
#include "AssetWorld.hpp"
#include "ParticleFXAsset.hpp"
#include "Renderer2D.hpp"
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

    TE_PROPERTY(DisplayName = "World Scale")
    float WorldScale = 0.012f;

    TE_PROPERTY(DisplayName = "Show Frame")
    bool bShowFrame = true;

    TE_PROPERTY(DisplayName = "Frame Color")
    TEColor FrameColor = TEColor(0.10f, 0.12f, 0.17f, 0.85f);

    ParticleEmitterComponent() = default;
    ~ParticleEmitterComponent() = default;

    void LoadEffect()
    {
        const TEString &path = EffectAsset.Path;
        if (path.IsEmpty() || !TEFileSystem::Exists(path))
            return;

        m_Emitter.Reset();
        m_Loaded = m_Emitter.LoadFromFile(path);
        if (m_Loaded && AutoPlay)
        {
            for (int i = 0; i < 60; ++i)
                m_Emitter.Tick(0.016f, TEVector2(0.0f, 0.0f));
        }
        m_LoadedPath = path;
    }

    void OnAttach() { LoadEffect(); }

    void OnPropertyChanged(const TEString &propertyName)
    {
        if (propertyName == "EffectAsset")
            LoadEffect();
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

        TEVector2 origin(worldModel[3][0], worldModel[3][1]);
        if (bShowFrame)
        {
            renderer->DrawQuad(origin, TEVector2(3.10f, 2.20f), FrameColor);
            renderer->DrawRectOutline(origin, TEVector2(3.10f, 2.20f), 0.03f, TEColor(0.28f, 0.34f, 0.46f, 0.90f));
        }

        const auto &pool = m_Emitter.GetParticles();
        const uint32 count = pool.GetCount();
        if (count == 0)
            return;

        TEArray<CircleInstanceData2D> instances;
        instances.Reserve(count);
        for (uint32 i = 0; i < count; ++i)
        {
            CircleInstanceData2D inst;
            inst.Position = TEVector(origin.x + pool.PosX[i] * WorldScale, origin.y + pool.PosY[i] * WorldScale, 0.0f);
            inst.Radius = Max(0.02f, pool.Size[i] * WorldScale * 0.45f);
            inst.Color = TEVector4(pool.ColorR[i], pool.ColorG[i], pool.ColorB[i], pool.ColorA[i]);
            inst.EntityID = -1;
            instances.Add(inst);
        }
        renderer->DrawInstancedCircles(instances);
    }

private:
    ParticleEmitter m_Emitter;
    TEString m_LoadedPath = "";
    bool m_Loaded = false;
};
