#pragma once
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "ParticleAttributeSet.hpp"
#include "ParticleEventQueue.hpp"
#include "ParticleParamCollectionAsset.hpp"
#include "ParticleTypes.hpp"
#include "PreRequisites.h"

struct TScriptInstance;

struct ParticleEmitterConfig
{
    TEString Name = "FX_Default";
    EParticleSimMode SimMode = EParticleSimMode::Auto;
    EParticleSpace Space = EParticleSpace::World;
    EParticleBlendMode BlendMode = EParticleBlendMode::Additive;
    EParticleShape Shape = EParticleShape::Cone;

    uint32 MaxParticles = 512;
    float32 SpawnRate = 60.0f;
    float32 LifetimeMin = 0.8f;
    float32 LifetimeMax = 1.6f;

    TEVector2 InitialVelocity = TEVector2(0.0f, 120.0f);
    float32 VelocitySpread = 45.0f;
    TEVector2 Gravity = TEVector2(0.0f, -98.0f);
    float32 Drag = 0.05f;

    float32 SizeStart = 12.0f;
    float32 SizeEnd = 2.0f;
    TEColor ColorStart = TEColor(1.0f, 0.6f, 0.1f, 1.0f);
    TEColor ColorEnd = TEColor(1.0f, 0.1f, 0.1f, 0.0f);

    // Sprite / FlipBook / UV Support
    TEString TexturePath;
    TEVector2 UVMin = TEVector2(0.0f, 0.0f);
    TEVector2 UVMax = TEVector2(1.0f, 1.0f);
    TEVector2 FlipBookGrid = TEVector2(1.0f, 1.0f);
    EParticleFlipBookMode FlipBookMode = EParticleFlipBookMode::None;
    float32 FlipBookFPS = 12.0f;

    // Collision & Sub-Emitter Events
    bool EnableCollision = false;
    float32 CollisionFloorY = -100.0f;
    float32 Restitution = 0.5f;
    bool EmitCollisionEvents = true;

    TEString TScriptSource;
    TEArray<TEString> ModulePaths;
    TEString ParamCollectionPath;
    TEString SubEmitterOnDeathPath;
    int32 SubEmitterOnDeathBurst = 1;
    TEString SubEmitterOnCollisionPath;
    int32 SubEmitterOnCollisionBurst = 2;
};

class ParticleEmitter
{
public:
    ParticleEmitter();
    explicit ParticleEmitter(const ParticleEmitterConfig &cfg);

    void Configure(const ParticleEmitterConfig &cfg);
    const ParticleEmitterConfig &GetConfig() const { return m_Config; }
    ParticleEmitterConfig &GetConfig() { return m_Config; }

    void Tick(float32 dt, const TEVector2 &origin);
    void EmitBurst(int32 count, const TEVector2 &origin);
    void Reset();
    void CompileScripts();

    const ParticleAttributeSet &GetParticles() const { return m_Pool; }
    const ParticleEventQueue &GetEvents() const { return m_Events; }
    uint32 GetActiveCount() const { return m_Pool.GetCount(); }
    const ParticleEmitter *GetDeathSubEmitter() const { return m_DeathSubEmitter.get(); }
    const ParticleEmitter *GetCollisionSubEmitter() const { return m_CollisionSubEmitter.get(); }
    const ParticleParamCollection &GetParamCollection() const { return m_ParamCollection; }

    bool SaveToFile(const TEString &path) const;
    bool LoadFromFile(const TEString &path);

    static void SetGlobalQualityTier(EParticleQualityTier tier);
    static EParticleQualityTier GetGlobalQualityTier();
    static const ParticleScalabilityProfile &GetGlobalScalability();

private:
    void SpawnParticleAt(const TEVector2 &origin);
    void SyncConfigToScript(TScriptInstance &inst) const;
    void SyncScriptToConfig(const TScriptInstance &inst);
    void ReloadDependencies();
    TEString ResolveAssetPath(const TEString &relOrAbs) const;

    ParticleEmitterConfig m_Config;
    ParticleAttributeSet m_Pool;
    ParticleEventQueue m_Events;
    ParticleRNG m_Rng;
    float32 m_SpawnAccum = 0.0f;
    TEString m_SourceDir;
    ParticleParamCollection m_ParamCollection;
    TERef<TScriptInstance> m_ScriptInstance;
    TEArray<TERef<TScriptInstance>> m_ModuleInstances;
    TERef<ParticleEmitter> m_DeathSubEmitter;
    TERef<ParticleEmitter> m_CollisionSubEmitter;

    static ParticleScalabilityProfile s_GlobalScalability;
};
