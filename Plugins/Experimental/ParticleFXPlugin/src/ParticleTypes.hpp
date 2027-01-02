#pragma once
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"
#include "TEColor.hpp"

TE_ENUM()
enum class EParticleSimMode : uint8
{
    Auto = 0, // Promotes to GPU above threshold, stays CPU for small/deterministic/collision emitters
    CPU,
    GPU,
    Hybrid
};

TE_ENUM()
enum class EParticleSpace : uint8
{
    World = 0,
    Local
};

TE_ENUM()
enum class EParticleBlendMode : uint8
{
    Alpha = 0,
    Additive,
    Multiply,
    Premultiplied
};

TE_ENUM()
enum class EParticleRenderMode : uint8
{
    GlowCircle = 0,
    Streak,
    Ribbon,
    TexturedQuad
};

TE_ENUM()
enum class EParticleShape : uint8
{
    Point = 0,
    Circle,
    Box,
    Cone,
    Line
};

TE_ENUM()
enum class EParticleFlipBookMode : uint8
{
    None = 0,
    PlayByFPS,
    PlayOverLife,
    RandomStatic
};

TE_ENUM()
enum class EParticleQualityTier : uint8
{
    Low = 0, // Potato-PC safe
    Medium,
    High,
    Ultra,
    Auto
};

TE_ENUM()
enum class EParticleEventType : uint8
{
    OnSpawn = 0,
    OnDeath,
    OnCollision,
    OnCustom
};

TE_ENUM()
enum class EParticlePhysicsMode : uint8
{
    None = 0,
    SceneRaycast, // Sweeps rays against active Scene PhysicsWorld colliders (zero extra bodies)
    PhysicsBodies // Dedicated lightweight PhysicsWorld simulation with inter-particle collisions & force fields
};

static constexpr uint32 kMaxParticleTrailPoints = 8u;

struct ParticleBurstEntry
{
    float32 Time = 0.0f;
    int32 Count = 16;
    int32 Cycles = 1; // 0 = repeat forever while emitter is active
    float32 Interval = 0.5f;
};

struct ParticleForcePoint
{
    TEVector2 Position = TEVector2(0.0f, 0.0f);
    float32 Strength = 0.0f; // > 0 attractor, < 0 repulsor
    float32 Radius = 200.0f;
    float32 Falloff = 1.0f;
};

struct ParticleSubEmitterEntry
{
    TEString Path;
    int32 BurstCount = 1;
    float32 SpawnChance = 1.0f;     // [0..1] probability per trigger
    float32 VelocityInherit = 0.0f; // [0..1] fraction of parent velocity inherited
    TEVector2 PositionOffset = TEVector2(0.0f, 0.0f);
    bool bUseEmitterOrigin = false; // If true, spawn at emitter origin + offset (e.g. ground dust at y=0)
};

struct ParticleCustomEventEntry
{
    TEString EventName = "OnCustomEvent";
    TEString SubEmitterPath;
    int32 BurstCount = 8;
    bool bUseEventPosition = true;
};

struct ParticleRNG
{
    uint32 State = 0x9E3779B9u;

    void Seed(uint32 s) { State = (s == 0u) ? 0x9E3779B9u : s; }

    uint32 NextU32()
    {
        uint32 x = State;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        State = x;
        return x;
    }

    float32 NextFloat01() { return static_cast<float32>(NextU32() & 0x00FFFFFFu) / 16777216.0f; }

    float32 Range(float32 minVal, float32 maxVal) { return minVal + (maxVal - minVal) * NextFloat01(); }
};

struct ParticleEvent
{
    EParticleEventType Type = EParticleEventType::OnSpawn;
    TEVector2 Position = TEVector2(0.0f, 0.0f);
    TEVector2 Velocity = TEVector2(0.0f, 0.0f);
    TEVector2 Normal = TEVector2(0.0f, 1.0f);
    float32 CustomPayload = 0.0f;
    TEString EventName;
};

struct ParticleScalabilityProfile
{
    EParticleQualityTier Tier = EParticleQualityTier::Auto;
    uint32 MaxParticlesPerEmitter = 2048;
    uint32 MaxGlobalParticles = 16384;
    float32 SpawnRateMultiplier = 1.0f;
    bool EnablePhysicsCollision = true;
    uint32 AutoGPUPromotionThreshold = 2048;

    static ParticleScalabilityProfile ForTier(EParticleQualityTier tier)
    {
        ParticleScalabilityProfile p;
        p.Tier = tier;
        switch (tier)
        {
        case EParticleQualityTier::Low:
            p.MaxParticlesPerEmitter = 256;
            p.MaxGlobalParticles = 2048;
            p.SpawnRateMultiplier = 0.5f;
            p.EnablePhysicsCollision = false;
            break;
        case EParticleQualityTier::Medium:
            p.MaxParticlesPerEmitter = 1024;
            p.MaxGlobalParticles = 8192;
            p.SpawnRateMultiplier = 0.75f;
            p.EnablePhysicsCollision = true;
            break;
        case EParticleQualityTier::High:
            p.MaxParticlesPerEmitter = 4096;
            p.MaxGlobalParticles = 32768;
            p.SpawnRateMultiplier = 1.0f;
            p.EnablePhysicsCollision = true;
            break;
        case EParticleQualityTier::Ultra:
            p.MaxParticlesPerEmitter = 16384;
            p.MaxGlobalParticles = 131072;
            p.SpawnRateMultiplier = 1.0f;
            p.EnablePhysicsCollision = true;
            break;
        default:
            break;
        }
        return p;
    }
};
