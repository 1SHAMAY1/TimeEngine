#pragma once
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "Math/TECurve.hpp"
#include "ParticleAttributeSet.hpp"
#include "ParticleEventQueue.hpp"
#include "ParticleParamCollectionAsset.hpp"
#include "ParticleTypes.hpp"
#include "PreRequisites.h"

struct TScriptInstance;
class PhysicsWorld;

struct ParticleEmitterConfig
{
    TEString Name = "FX_Default";
    EParticleSimMode SimMode = EParticleSimMode::Auto;
    EParticleSpace Space = EParticleSpace::World;
    EParticleBlendMode BlendMode = EParticleBlendMode::Additive;
    EParticleRenderMode RenderMode = EParticleRenderMode::GlowCircle;
    EParticleShape Shape = EParticleShape::Cone;

    // Shape Parameters (in emitter units / pixels)
    float32 ShapeRadius = 0.0f;
    float32 ShapeInnerRadius = 0.0f;
    TEVector2 ShapeBoxExtents = TEVector2(20.0f, 10.0f);
    float32 ShapeLineLength = 60.0f;
    float32 ConeAngleDeg = 25.0f;

    // Emitter Timing & Scheduled Bursts
    uint32 MaxParticles = 512;
    float32 SpawnRate = 60.0f;
    float32 Duration = 0.0f; // 0 = infinite continuous
    bool bLooping = true;
    float32 StartDelay = 0.0f;
    TEArray<ParticleBurstEntry> BurstList;

    float32 LifetimeMin = 0.8f;
    float32 LifetimeMax = 1.6f;

    // Motion & Per-Particle Random Ranges
    TEVector2 InitialVelocity = TEVector2(0.0f, 120.0f);
    float32 VelocitySpread = 45.0f;
    float32 SpeedScaleMin = 1.0f;
    float32 SpeedScaleMax = 1.0f;
    TEVector2 Gravity = TEVector2(0.0f, -98.0f);
    float32 Drag = 0.05f;

    // Size, Rotation & Color (+ Per-Particle Random Variance)
    float32 SizeStart = 12.0f;
    float32 SizeEnd = 2.0f;
    float32 SizeRandomMin = 1.0f;
    float32 SizeRandomMax = 1.0f;
    float32 RotationStartMinDeg = 0.0f;
    float32 RotationStartMaxDeg = 0.0f;
    float32 AngularVelocityMinDeg = 0.0f;
    float32 AngularVelocityMaxDeg = 0.0f;
    TEColor ColorStart = TEColor(1.0f, 0.6f, 0.1f, 1.0f);
    TEColor ColorEnd = TEColor(1.0f, 0.1f, 0.1f, 0.0f);
    float32 ColorVariation = 0.0f; // [0..1] per-particle RGB brightness/hue jitter

    // Over-Lifetime Curves & Multi-Stop Color Gradients (optional; empty falls back to linear Start->End)
    TECurveFloat SizeOverLife;
    TEString SizeCurvePath;
    TECurveFloat AlphaOverLife;
    TEString AlphaCurvePath;
    TECurveFloat DragOverLife;
    TEString DragCurvePath;
    TECurveColor ColorOverLife;
    TEString ColorCurvePath;

    // Vortex / Funnel / Turbulence & Point Attractors/Repulsors
    float32 VortexStrength = 0.0f;
    float32 VortexRadialPull = 0.0f;
    float32 FunnelSlope = 0.0f;
    float32 FunnelBaseRadius = 6.0f;
    float32 FunnelExponent = 1.0f; // > 1.0 flares into a wide curved V-cone anvil
    bool bCoherentHelix = false;   // Smooth sweeping bands instead of chaotic per-particle phase jitter
    float32 ConeTaper = 0.0f;      // > 0 pinches rising particles toward center X, < 0 widens outward
    float32 HorizontalDrag = 0.0f; // Extra X-axis damping so vertical flames stay tight
    float32 InwardPull = 0.0f;     // Continuous pull toward emitter X centerline
    float32 TurbulenceStrength = 0.0f;
    float32 TurbulenceFreq = 2.0f;
    float32 StreakLength = 0.08f;
    bool bAlignToVelocity = false; // Rotate textured quads along motion vector
    float32 StretchBySpeed = 0.0f; // Extra length multiplier per 100 px/s speed when aligned
    float32 WarmupTime = 0.0f;     // Pre-simulate seconds on load/reset (e.g. Fire/Tornado full on frame 1)
    TEArray<ParticleForcePoint> Attractors;

    // True Per-Particle Trail / Ribbon History
    int32 TrailLength = 0; // 0 = auto (enabled for Ribbon mode), 2..kMaxParticleTrailPoints
    float32 TrailRecordInterval = 0.025f;

    // Sprite / FlipBook / UV Pan Support
    TEString TexturePath;
    TEVector2 UVMin = TEVector2(0.0f, 0.0f);
    TEVector2 UVMax = TEVector2(1.0f, 1.0f);
    TEVector2 UVPanSpeed = TEVector2(0.0f, 0.0f);
    TEVector2 FlipBookGrid = TEVector2(1.0f, 1.0f);
    EParticleFlipBookMode FlipBookMode = EParticleFlipBookMode::None;
    float32 FlipBookFPS = 12.0f;

    // Collision & PhysicsWorld Integration (backend-agnostic)
    EParticlePhysicsMode PhysicsMode = EParticlePhysicsMode::None;
    bool EnableCollision = false;
    float32 CollisionFloorY = -100.0f;
    float32 Restitution = 0.5f;
    float32 ParticleCollisionRadius = 4.0f;
    float32 ParticleMass = 1.0f;
    float32 ParticleFriction = 0.3f;
    bool EmitCollisionEvents = true;

    TEString TScriptSource;
    TEArray<TEString> ModulePaths;
    TEString ParamCollectionPath;

    // Multi-Sub-Emitters per lifecycle event & Custom Code-Callable Events
    TEArray<ParticleSubEmitterEntry> SubEmittersOnSpawn;
    TEArray<ParticleSubEmitterEntry> SubEmittersOnDeath;
    TEArray<ParticleSubEmitterEntry> SubEmittersOnCollision;
    TEArray<ParticleCustomEventEntry> CustomEvents;

    // Legacy single-entry paths kept synchronized for backward compatibility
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
    ~ParticleEmitter();

    ParticleEmitter(const ParticleEmitter &other);
    ParticleEmitter &operator=(const ParticleEmitter &other);
    ParticleEmitter(ParticleEmitter &&other) noexcept;
    ParticleEmitter &operator=(ParticleEmitter &&other) noexcept;

    void Configure(const ParticleEmitterConfig &cfg);
    const ParticleEmitterConfig &GetConfig() const { return m_Config; }
    ParticleEmitterConfig &GetConfig() { return m_Config; }

    void Tick(float32 dt, const TEVector2 &origin, PhysicsWorld *scenePhysics = nullptr,
              float32 emitterToWorldScale = 0.01f);
    void EmitBurst(int32 count, const TEVector2 &origin, const TEVector2 &inheritedVelocity = TEVector2(0.0f, 0.0f));
    bool TriggerEvent(const TEString &eventName, const TEVector2 &position, int32 overrideBurst = -1);
    bool TriggerEvent(const TEString &eventName, int32 overrideBurst = -1);
    void EmitScriptEvent(const TEString &eventName);
    void EmitScriptEventAt(const TEString &eventName, float32 x, float32 y);
    void Warmup(float32 seconds, const TEVector2 &origin = TEVector2(0.0f, 0.0f), float32 stepDt = 1.0f / 60.0f);
    void Reset();
    void ReloadDependencies();
    void CompileScripts();

    using EventCallback = TEFunction<void(const ParticleEvent &)>;
    void SetEventCallback(EventCallback cb) { m_EventCallback = TEMove(cb); }

    const ParticleAttributeSet &GetParticles() const { return m_Pool; }
    const ParticleEventQueue &GetEvents() const { return m_Events; }
    const ParticleEventQueue &GetLastFrameEvents() const { return m_LastFrameEvents; }
    const TEString &GetSourceDir() const { return m_SourceDir; }
    uint32 GetActiveCount() const { return m_Pool.GetCount(); }
    uint32 GetPhysicsBodyCount() const;
    bool HasPhysicsWorld() const { return m_LocalPhysicsWorld != nullptr; }

    // Multi-sub-emitter accessors
    const TEArray<TERef<ParticleEmitter>> &GetSpawnSubEmitters() const { return m_SpawnSubEmitters; }
    const TEArray<TERef<ParticleEmitter>> &GetDeathSubEmitters() const { return m_DeathSubEmitters; }
    const TEArray<TERef<ParticleEmitter>> &GetCollisionSubEmitters() const { return m_CollisionSubEmitters; }
    const TEArray<TERef<ParticleEmitter>> &GetCustomEventSubEmitters() const { return m_CustomEventSubEmitters; }

    // Backward-compatible primary sub-emitter getters
    const ParticleEmitter *GetDeathSubEmitter() const
    {
        return m_DeathSubEmitters.IsEmpty() ? nullptr : m_DeathSubEmitters[0].get();
    }
    const ParticleEmitter *GetCollisionSubEmitter() const
    {
        return m_CollisionSubEmitters.IsEmpty() ? nullptr : m_CollisionSubEmitters[0].get();
    }

    const ParticleParamCollection &GetParamCollection() const { return m_ParamCollection; }
    float32 GetElapsedTime() const { return m_ElapsedTime; }
    float32 GetCycleTime() const { return m_CycleTime; }

    bool SaveToFile(const TEString &path) const;
    bool LoadFromFile(const TEString &path);

    // Helper: compute UV rect for a particle's flipbook frame & UV pan offset
    static TEVector4 ComputeParticleUV(const ParticleEmitterConfig &cfg, float32 flipBookFrame, float32 elapsedTime);
    static TEString StripLeadingAssetsPrefix(const TEString &rawPath);

    static void SetGlobalQualityTier(EParticleQualityTier tier);
    static EParticleQualityTier GetGlobalQualityTier();
    static const ParticleScalabilityProfile &GetGlobalScalability();

private:
    void SpawnParticleAt(const TEVector2 &origin, const TEVector2 &inheritedVelocity = TEVector2(0.0f, 0.0f));
    void PushEvent(const ParticleEvent &evt);
    TEVector2 SampleShapeOffset(TEVector2 &outDirHint);
    void SyncLegacySubEmitterFields();
    void SyncConfigToScript(TScriptInstance &inst) const;
    void SyncScriptToConfig(const TScriptInstance &inst);
    void LoadExternalCurves();
    void ReloadParamCollection();
    void EnsureTrailHistoryAllocated();
    void EnsureLocalPhysicsWorld();
    void DestroyLocalPhysicsWorld();
    void SyncPhysicsStaticObjects();
    uint32 CreatePhysicsParticleBody(float32 x, float32 y, float32 vx, float32 vy, float32 radius);
    void DestroyPhysicsParticleBody(uint32 bodyID);
    void ResetBurstStates();
    void FireScheduledBursts(float32 prevCycleTime, float32 newCycleTime, const TEVector2 &origin);
    TEString ResolveAssetPath(const TEString &relOrAbs) const;

    static void OnPhysicsCollisionBegin(uint32 entityA, uint32 entityB, const TEVector2 &normal, void *userData);

    ParticleEmitterConfig m_Config;
    ParticleAttributeSet m_Pool;
    ParticleEventQueue m_Events;
    ParticleEventQueue m_LastFrameEvents;
    EventCallback m_EventCallback;
    TEVector2 m_LastOrigin = TEVector2(0.0f, 0.0f);
    ParticleRNG m_Rng;
    float32 m_SpawnAccum = 0.0f;
    float32 m_ElapsedTime = 0.0f;
    float32 m_CycleTime = 0.0f;
    float32 m_TrailSampleAccum = 0.0f;
    TEArray<int32> m_BurstCyclesFired;
    TEArray<float32> m_BurstNextTime;
    bool m_CycleDone = false;

    TEString m_SourceDir;
    ParticleParamCollection m_ParamCollection;
    uint64 m_LoadedParamVersion = 0;

    TERef<TScriptInstance> m_ScriptInstance;
    TEArray<TERef<TScriptInstance>> m_ModuleInstances;

    TEArray<TERef<ParticleEmitter>> m_SpawnSubEmitters;
    TEArray<TERef<ParticleEmitter>> m_DeathSubEmitters;
    TEArray<TERef<ParticleEmitter>> m_CollisionSubEmitters;
    TEArray<TERef<ParticleEmitter>> m_CustomEventSubEmitters;

    // External curve overrides (loaded from CurveFloatAsset / CurveColorAsset)
    TECurveFloat m_ExternalSizeCurve;
    TECurveFloat m_ExternalAlphaCurve;
    TECurveFloat m_ExternalDragCurve;
    TECurveColor m_ExternalColorCurve;

    // Dedicated lightweight PhysicsWorld (lazily created only when PhysicsMode == PhysicsBodies)
    TEScope<PhysicsWorld> m_LocalPhysicsWorld;
    uint32 m_PhysicsFloorID = 0;
    TEArray<uint32> m_PhysicsForceFieldIDs;
    bool m_PhysicsStaticDirty = true;

    static ParticleScalabilityProfile s_GlobalScalability;
};
