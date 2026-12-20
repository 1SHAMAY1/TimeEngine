#pragma once
#include "../Core/Modules/SpawnModules.hpp"
#include "../Core/Modules/UpdateModules.hpp"
#include "../Core/ParticlePool.hpp"
#include "../Core/ParticleSpawner.hpp"
#include "../Core/ParticleTypes.hpp"
#include "../Core/ParticleUpdater.hpp"
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

class ParticleEmitterComponent : public TComponent
{
public:
    GENERATED_BODY(ParticleEmitterComponent)

    // === Emitter Settings ===
    TE_PROPERTY(bool, Playing, "Playing", true)
    TE_PROPERTY(bool, Loop, "Loop", true)
    TE_PROPERTY(float, MaxCapacity, "Max Capacity", 2000.0f)

    // === Emitter Spawn ===
    TE_PROPERTY(bool, EnableRate, "Enable Rate", true)
    TE_PROPERTY(float, EmitRate, "Emit Rate", 60.0f)
    TE_PROPERTY(bool, EnableBurst, "Enable Burst", false)
    TE_PROPERTY(float, BurstCount, "Burst Count", 25.0f)
    TE_PROPERTY(float, BurstInterval, "Burst Interval", 1.0f)

    // === Particle Spawn ===
    TE_PROPERTY(float, ShapeRadius, "Shape Radius", 0.5f)
    TE_PROPERTY(float, ShapeArcAngle, "Shape Arc Angle", 45.0f)
    TE_PROPERTY(TEVector, ShapeBoxExtents, "Shape Box Extents", TEVector(1.0f, 1.0f, 0.0f))

    TE_PROPERTY(TEVector, BaseDirection, "Direction", TEVector(0.0f, 1.0f, 0.0f))
    TE_PROPERTY(float, SpeedMin, "Speed Min", 2.0f)
    TE_PROPERTY(float, SpeedMax, "Speed Max", 5.0f)
    TE_PROPERTY(float, SpreadAngle, "Spread Angle", 30.0f)

    TE_PROPERTY(float, LifetimeMin, "Lifetime Min", 1.0f)
    TE_PROPERTY(float, LifetimeMax, "Lifetime Max", 2.5f)

    TE_PROPERTY(float, SizeMin, "Size Min", 0.4f)
    TE_PROPERTY(float, SizeMax, "Size Max", 0.8f)
    TE_PROPERTY(TEColor, StartColor, "Start Color", TEColor::White())
    TE_PROPERTY(TEColor, EndColor, "End Color", TEColor(1.0f, 1.0f, 1.0f, 0.0f))

    // === Particle Update ===
    TE_PROPERTY(TEVector, Gravity, "Gravity", TEVector(0.0f, -9.81f, 0.0f))
    TE_PROPERTY(float, LinearDrag, "Linear Drag", 0.1f)

    TE_PROPERTY(bool, PhysicsSimulated, "Physics Collision", false)
    TE_PROPERTY(float, Bounciness, "Bounciness", 0.6f)
    TE_PROPERTY(float, Friction, "Friction", 0.1f)

    EEmissionShape EmissionShape = EEmissionShape::Circle2D;
    ESimulationSpace SimSpace = ESimulationSpace::World;
    EParticleBlendMode BlendMode = EParticleBlendMode::AlphaBlend;

    ParticleEmitterComponent();
    virtual ~ParticleEmitterComponent() override = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    void SyncModules();
    void Update(float dt, const TEVector &worldPos, class PhysicsWorld *physicsWorld = nullptr);
    void Reset();

    ParticlePool &GetPool() { return m_Pool; }
    const ParticlePool &GetPool() const { return m_Pool; }

    // Preset configurations
    void ApplyFirePreset();
    void ApplySparksPreset();
    void ApplyExplosionPreset();
    void ApplySmokePreset();
    void ApplyRainPreset();

private:
    ParticlePool m_Pool;
    ParticleSpawner m_Spawner;
    ParticleUpdater m_Updater;

    TERef<SpawnRateModule> m_RateModule;
    TERef<BurstSpawnModule> m_BurstModule;
    TERef<ShapeLocationModule> m_ShapeModule;
    TERef<InitialVelocityModule> m_VelocityModule;
    TERef<InitialLifetimeModule> m_LifetimeModule;
    TERef<InitialSizeColorModule> m_SizeColorModule;

    TERef<GravityForceModule> m_GravityModule;
    TERef<LinearDragModule> m_DragModule;
    TERef<ColorOverLifeModule> m_ColorModule;
    TERef<SizeOverLifeModule> m_SizeModule;
    TERef<PhysicsCollisionModule> m_CollisionModule;

    bool m_ModulesInitialized = false;
};

#ifdef TE_EDITOR
TE_REGISTER_ENUM(EEmissionShape, {"Point", EEmissionShape::Point}, {"Circle 2D", EEmissionShape::Circle2D},
       {"Box 2D", EEmissionShape::Box2D}, {"Cone 2D", EEmissionShape::Cone2D}, {"Sphere 3D", EEmissionShape::Sphere3D},
       {"Box 3D", EEmissionShape::Box3D})

TE_REGISTER_ENUM(ESimulationSpace, {"World", ESimulationSpace::World}, {"Local", ESimulationSpace::Local})

TE_REGISTER_ENUM(EParticleBlendMode, {"Alpha Blend", EParticleBlendMode::AlphaBlend}, {"Additive", EParticleBlendMode::Additive},
       {"Multiply", EParticleBlendMode::Multiply}, {"Opaque", EParticleBlendMode::Opaque})

TE_REGISTER_COMPONENT(ParticleEmitterComponent, "Particle Emitter")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, bool, Playing, "Playing")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, bool, Loop, "Loop")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, MaxCapacity, "Max Capacity")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, ESimulationSpace, SimSpace, "Simulation Space")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, EParticleBlendMode, BlendMode, "Blend Mode")

// Emitter Spawn
TE_REGISTER_PROPERTY(ParticleEmitterComponent, bool, EnableRate, "Enable Rate")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, EmitRate, "Emit Rate")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, bool, EnableBurst, "Enable Burst")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, BurstCount, "Burst Count")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, BurstInterval, "Burst Interval")

// Particle Spawn
TE_REGISTER_PROPERTY(ParticleEmitterComponent, EEmissionShape, EmissionShape, "Emission Shape")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, ShapeRadius, "Shape Radius")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, ShapeArcAngle, "Shape Arc Angle")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, TEVector, ShapeBoxExtents, "Shape Box Extents")

TE_REGISTER_PROPERTY(ParticleEmitterComponent, TEVector, BaseDirection, "Direction")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, SpeedMin, "Speed Min")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, SpeedMax, "Speed Max")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, SpreadAngle, "Spread Angle")

TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, LifetimeMin, "Lifetime Min")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, LifetimeMax, "Lifetime Max")

TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, SizeMin, "Size Min")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, SizeMax, "Size Max")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, TEColor, StartColor, "Start Color")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, TEColor, EndColor, "End Color")

// Particle Update
TE_REGISTER_PROPERTY(ParticleEmitterComponent, TEVector, Gravity, "Gravity")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, LinearDrag, "Linear Drag")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, bool, PhysicsSimulated, "Physics Collision")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, Bounciness, "Bounciness")
TE_REGISTER_PROPERTY(ParticleEmitterComponent, float, Friction, "Friction")

#endif
