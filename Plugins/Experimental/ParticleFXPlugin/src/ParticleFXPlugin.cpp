#include "PreRequisites.h"
#include "ParticleFXPlugin.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "EntityManager.hpp"
#include "Log.h"
#include "ParticleFXAsset.hpp"
#include "ParticleFXAssetEditor.hpp"
#include "ParticleEmitterComponent.hpp"
#include "ParticleModuleAsset.hpp"
#include "ParticleParamCollectionAsset.hpp"
#include "Renderer2D.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Utils/TEFileSystem.hpp"

void ParticleFXPlugin::OnLoad()
{
    TE_CORE_INFO("[ParticleFXPlugin] Loading DOD SoA + TScript ParticleFXPlugin v2.0...");
    // Premake runs TEHT on Engine only (not Plugins yet), so register metadata at plugin load.
    auto &reg = ComponentRegistry::Get();
    reg.SetCurrentRegistrationPlugin("ParticleFXPlugin");
    reg.RegisterComponent<ParticleEmitterComponent>("ParticleEmitterComponent", "Particle Emitter");
    reg.RegisterProperty<ParticleEmitterComponent, TESoftObjectPtr<ParticleFXAsset>>(
        "ParticleEmitterComponent", "EffectAsset", "Effect Asset", "TESoftObjectPtr<ParticleFXAsset>",
        &ParticleEmitterComponent::EffectAsset, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "AutoPlay", "Auto Play", "bool",
                                                         &ParticleEmitterComponent::AutoPlay, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bPreviewInEditor",
                                                         "Preview In Editor", "bool",
                                                         &ParticleEmitterComponent::bPreviewInEditor, 0);
    reg.RegisterProperty<ParticleEmitterComponent, float>("ParticleEmitterComponent", "WorldScale", "World Scale",
                                                          "float", &ParticleEmitterComponent::WorldScale, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bShowFrame", "Show Frame", "bool",
                                                         &ParticleEmitterComponent::bShowFrame, 0);
    reg.RegisterProperty<ParticleEmitterComponent, bool>("ParticleEmitterComponent", "bShowFrameInGame",
                                                         "Show Frame in Game", "bool",
                                                         &ParticleEmitterComponent::bShowFrameInGame, 0);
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

static AssetTypeDescriptor MakeParticleFXDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ParticleFX";
    desc.OwnerModule = "ParticleFXPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<ParticleFXAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "DOD Particle FX Emitter Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<ParticleFXAsset>();
        if (!asset->GetEmitter().LoadFromFile(path))
            return false;
        w.SetPayloadRef<ParticleFXAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<ParticleFXAsset>(h);
        return asset && asset->GetEmitter().SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<ParticleFXAsset>();
        asset->m_Name = name.IsEmpty() ? "NewParticleFX" : name;
        w.SetPayloadRef<ParticleFXAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeParticleModuleDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ParticleModule";
    desc.OwnerModule = "ParticleFXPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<ParticleModuleAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Reusable TScript Particle Module Asset (.teasset)";
#endif
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<ParticleModuleAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<ParticleModuleAsset>();
        asset->m_Name = name.IsEmpty() ? "NewParticleModule" : name;
        w.SetPayloadRef<ParticleModuleAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeParticleParamCollectionDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "ParticleParamCollection";
    desc.OwnerModule = "ParticleFXPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<ParticleParamCollectionAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Shared Global Particle FX Parameter Collection (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<ParticleParamCollectionAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<ParticleParamCollectionAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<ParticleParamCollectionAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<ParticleParamCollectionAsset>();
        asset->GetCollection().m_Name = name.IsEmpty() ? "NewParticleParamCollection" : name;
        w.SetPayloadRef<ParticleParamCollectionAsset>(h, asset);
        return true;
    };
    return desc;
}

TE_DEFINE_PLUGIN(ParticleFXPlugin)
TE_REGISTER_ASSET_TYPE(ParticleFX, MakeParticleFXDescriptor())
TE_REGISTER_ASSET_TYPE(ParticleModule, MakeParticleModuleDescriptor())
TE_REGISTER_ASSET_TYPE(ParticleParamCollection, MakeParticleParamCollectionDescriptor())
TE_REGISTER_ASSET_EDITOR(ParticleFXAssetEditor)
TE_REGISTER_ASSET_EDITOR(ParticleModuleAssetEditor)
