#include "PreRequisites.h"
#include "ParticleFXPlugin.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetManager.hpp"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "Log.h"
#include "ParticleFXAsset.hpp"
#include "ParticleFXAssetEditor.hpp"
#include "ParticleModuleAsset.hpp"
#include "Renderer2D.hpp"
#include "TComponent.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

class ParticleEmitterComponent : public TComponent
{
public:
    static constexpr const char *StaticClassName = "ParticleEmitterComponent";

    TEString EffectAssetPath = "";
    bool AutoPlay = true;
    float WorldScale = 0.012f;
    bool bShowFrame = true;
    TEColor FrameColor = TEColor(0.10f, 0.12f, 0.17f, 0.85f);

    ParticleEmitterComponent() = default;
    virtual ~ParticleEmitterComponent() override = default;

    void LoadEffect()
    {
        if (EffectAssetPath.IsEmpty() || !TEFileSystem::Exists(EffectAssetPath))
            return;

        m_Emitter.Reset();
        m_Loaded = m_Emitter.LoadFromFile(EffectAssetPath);
        if (m_Loaded && AutoPlay)
        {
            for (int i = 0; i < 60; ++i)
                m_Emitter.Tick(0.016f, TEVector2(0.0f, 0.0f));
        }
        m_LoadedPath = EffectAssetPath;
    }

    virtual void OnAttach() override { LoadEffect(); }

    virtual void OnPropertyChanged(const TEString &propertyName) override
    {
        if (propertyName == "EffectAssetPath")
            LoadEffect();
    }

    virtual void Tick(float deltaTime) override
    {
        if (!EffectAssetPath.IsEmpty() && (!m_Loaded || m_LoadedPath != EffectAssetPath))
            LoadEffect();
        if (m_Loaded && AutoPlay)
            m_Emitter.Tick(deltaTime, TEVector2(0.0f, 0.0f));
    }

    virtual void OnRender(Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<Material> &material) const override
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

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    ParticleEmitter m_Emitter;
    TEString m_LoadedPath = "";
    bool m_Loaded = false;
};

void ParticleFXPlugin::OnLoad()
{
    TE_CORE_INFO("[ParticleFXPlugin] Loading DOD SoA + TScript ParticleFXPlugin v2.0...");
    auto &reg = ComponentRegistry::Get();
    reg.SetCurrentRegistrationPlugin("ParticleFXPlugin");
    reg.RegisterComponent<ParticleEmitterComponent>("ParticleEmitterComponent", "Particle Emitter");
    reg.RegisterProperty<ParticleEmitterComponent, TEString>("ParticleEmitterComponent", "EffectAssetPath",
                                                             "Effect Asset Path", "TEString",
                                                             &ParticleEmitterComponent::EffectAssetPath, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "AutoPlay", "Auto Play", "bool",
                                                         &ParticleEmitterComponent::AutoPlay, 0);
    reg.RegisterProperty<ParticleEmitterComponent, float>("ParticleEmitterComponent", "WorldScale", "World Scale",
                                                          "float", &ParticleEmitterComponent::WorldScale, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bShowFrame", "Show Frame", "bool",
                                                         &ParticleEmitterComponent::bShowFrame, 0);
    reg.RegisterProperty<ParticleEmitterComponent, TEColor>("ParticleEmitterComponent", "FrameColor", "Frame Color",
                                                            "TEColor", &ParticleEmitterComponent::FrameColor, 0);
    reg.SetComponentCategory("ParticleEmitterComponent", "VFX");
    reg.SetCurrentRegistrationPlugin("");
}

void ParticleFXPlugin::OnUnload()
{
    TE_CORE_INFO("[ParticleFXPlugin] Unloading ParticleFXPlugin...");
    ComponentRegistry::Get().UnregisterPlugin("ParticleFXPlugin");
}

void ParticleFXPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    unsigned int bgCol = 0xFF2E120A;
    unsigned int borderCol = 0xFFFF7675;
    dl.AddRectFilled(min, max, bgCol, 6.0f);
    dl.AddRect(min, max, borderCol, 6.0f, 0, 1.0f);

    TEVector2 nz1(min.x + 8.0f, max.y - 8.0f), nz2(min.x + 16.0f, max.y - 12.0f), nz3(min.x + 12.0f, max.y - 16.0f);
    dl.AddTriangleFilled(nz1, nz2, nz3, 0xFFE17055);

    dl.AddLine(TEVector2(min.x + 15.0f, max.y - 15.0f), TEVector2(min.x + 25.0f, min.y + 20.0f), 0x88FF7675, 1.2f);
    dl.AddLine(TEVector2(min.x + 16.0f, max.y - 13.0f), TEVector2(min.x + 36.0f, min.y + 26.0f), 0x88FDCB6E, 1.2f);

    auto DrawStar = [&](const TEVector2 &p, float32 s, unsigned int col)
    {
        dl.AddLine(TEVector2(p.x - s, p.y), TEVector2(p.x + s, p.y), col, 1.5f);
        dl.AddLine(TEVector2(p.x, p.y - s), TEVector2(p.x, p.y + s), col, 1.5f);
        dl.AddCircleFilled(p, 1.5f, 0xFFFFFFFF);
    };

    DrawStar(TEVector2(min.x + 26.0f, min.y + 16.0f), 6.0f, 0xFFFFEAA7);
    DrawStar(TEVector2(min.x + 36.0f, min.y + 22.0f), 4.5f, 0xFFFF7675);
    DrawStar(TEVector2(min.x + 32.0f, min.y + 35.0f), 3.5f, 0xFFFD79A8);
    dl.AddCircleFilled(TEVector2(min.x + 20.0f, min.y + 26.0f), 1.5f, 0xFFFEEAA7);
}

TE_TEST_CASE(ParticleFX, SoAPool_SpawnTickCollisionAndSwapPop)
{
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_UnitTest";
    cfg.MaxParticles = 64;
    cfg.SpawnRate = 0.0f;
    cfg.LifetimeMin = 0.5f;
    cfg.LifetimeMax = 0.5f;
    cfg.InitialVelocity = TEVector2(0.0f, -100.0f);
    cfg.VelocitySpread = 0.0f;
    cfg.Gravity = TEVector2(0.0f, -100.0f);
    cfg.EnableCollision = true;
    cfg.CollisionFloorY = -5.0f;
    cfg.Restitution = 0.5f;

    ParticleEmitter emitter(cfg);
    emitter.EmitBurst(16, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 16u);

    // Tick so particles hit the floor and emit OnCollision events
    emitter.Tick(0.1f, TEVector2(0.0f, 0.0f));
    TE_CHECK(emitter.GetEvents().GetCount() > 0u);

    // Tick past MaxAge so all particles die cleanly via O(1) swap-and-pop
    emitter.Tick(0.6f, TEVector2(0.0f, 0.0f));
    TE_CHECK_EQ(emitter.GetActiveCount(), 0u);
}

TE_TEST_CASE(ParticleFX, Scalability_PotatoTierEnforcesHardCaps)
{
    ParticleEmitter::SetGlobalQualityTier(EParticleQualityTier::Low);
    const auto &prof = ParticleEmitter::GetGlobalScalability();
    TE_CHECK_EQ(prof.MaxParticlesPerEmitter, 256u);
    TE_CHECK(prof.EnablePhysicsCollision == false);
    ParticleEmitter::SetGlobalQualityTier(EParticleQualityTier::High);
}

TE_REGISTER_PLUGIN(ParticleFXPlugin)
TE_REGISTER_ASSET(ParticleFXAsset)
TE_REGISTER_ASSET(ParticleModuleAsset)
TE_REGISTER_ASSET_EDITOR(ParticleFXAssetEditor)
TE_REGISTER_ASSET_EDITOR(ParticleModuleAssetEditor)
