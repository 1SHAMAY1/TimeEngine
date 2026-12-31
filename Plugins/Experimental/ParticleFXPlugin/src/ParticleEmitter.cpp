#include "PreRequisites.h"
#include "ParticleEmitter.hpp"
#include "EngineTypes/TESet.hpp"
#include "Log.h"
#include "PhysicsWorld.hpp"
#include "Project/Project.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
static constexpr int32 kMaxSubEmitterLoadDepth = 4;
thread_local TESet<TEString> t_ActiveLoadPaths;
thread_local int32 t_SubEmitterLoadDepth = 0;

struct ScopedLoadPathGuard
{
    TEString Key;
    bool Inserted = false;
    explicit ScopedLoadPathGuard(const TEString &rawPath)
    {
        Key = rawPath.Replace("\\", "/").ToLower();
        if (!Key.IsEmpty() && t_ActiveLoadPaths.find(Key) == t_ActiveLoadPaths.end())
        {
            t_ActiveLoadPaths.insert(Key);
            Inserted = true;
        }
        ++t_SubEmitterLoadDepth;
    }
    ~ScopedLoadPathGuard()
    {
        --t_SubEmitterLoadDepth;
        if (Inserted)
            t_ActiveLoadPaths.erase(Key);
    }
};
} // namespace

ParticleScalabilityProfile ParticleEmitter::s_GlobalScalability =
    ParticleScalabilityProfile::ForTier(EParticleQualityTier::High);

static constexpr float32 kDegToRad = 3.14159265358979323846f / 180.0f;
static constexpr float32 kTwoPi = 6.28318530717958647692f;
static constexpr float32 kPxPerMeter = 100.0f;
static constexpr float32 kMetersPerPx = 0.01f;

static TEString SerializeCurveFloatKeys(const char *prefix, const TECurveFloat &curve)
{
    TEString out;
    for (size_t i = 0; i < curve.Keys.Num(); ++i)
    {
        const TECurveKey &k = curve.Keys[i];
        out += TEString(prefix) + ": " + TEString::FromFloat(k.Time) + " " + TEString::FromFloat(k.Value) + " " +
               TEString::FromInt(static_cast<int32>(k.InterpMode)) + "\n";
    }
    return out;
}

static TEString SerializeCurveColorKeys(const char *prefix, const TECurveColor &curve)
{
    TEString out;
    size_t count = curve.R.Keys.Num();
    if (curve.G.Keys.Num() < count)
        count = curve.G.Keys.Num();
    if (curve.B.Keys.Num() < count)
        count = curve.B.Keys.Num();
    if (curve.A.Keys.Num() < count)
        count = curve.A.Keys.Num();
    for (size_t i = 0; i < count; ++i)
    {
        out += TEString(prefix) + ": " + TEString::FromFloat(curve.R.Keys[i].Time) + " " +
               TEString::FromFloat(curve.R.Keys[i].Value) + " " + TEString::FromFloat(curve.G.Keys[i].Value) + " " +
               TEString::FromFloat(curve.B.Keys[i].Value) + " " + TEString::FromFloat(curve.A.Keys[i].Value) + "\n";
    }
    return out;
}

ParticleEmitter::ParticleEmitter()
{
    m_Pool.Reserve(m_Config.MaxParticles);
    m_Events.Reserve(256);
    m_LastFrameEvents.Reserve(256);
    EnsureTrailHistoryAllocated();
}

ParticleEmitter::ParticleEmitter(const ParticleEmitterConfig &cfg) : m_Config(cfg)
{
    uint32 cap = cfg.MaxParticles < s_GlobalScalability.MaxParticlesPerEmitter
                     ? cfg.MaxParticles
                     : s_GlobalScalability.MaxParticlesPerEmitter;
    m_Pool.Reserve(cap);
    m_Events.Reserve(256);
    m_LastFrameEvents.Reserve(256);
    EnsureTrailHistoryAllocated();
    ResetBurstStates();
    if (cfg.PhysicsMode == EParticlePhysicsMode::PhysicsBodies)
        m_Pool.EnablePhysicsHandles(true);
}

ParticleEmitter::~ParticleEmitter() { DestroyLocalPhysicsWorld(); }

ParticleEmitter::ParticleEmitter(const ParticleEmitter &other)
    : m_Config(other.m_Config), m_Pool(other.m_Pool), m_Events(other.m_Events),
      m_LastFrameEvents(other.m_LastFrameEvents), m_EventCallback(other.m_EventCallback),
      m_LastOrigin(other.m_LastOrigin), m_Rng(other.m_Rng),
      m_SpawnAccum(other.m_SpawnAccum), m_ElapsedTime(other.m_ElapsedTime), m_CycleTime(other.m_CycleTime),
      m_TrailSampleAccum(other.m_TrailSampleAccum), m_BurstCyclesFired(other.m_BurstCyclesFired),
      m_BurstNextTime(other.m_BurstNextTime), m_CycleDone(other.m_CycleDone), m_SourceDir(other.m_SourceDir),
      m_ParamCollection(other.m_ParamCollection), m_LoadedParamVersion(other.m_LoadedParamVersion),
      m_ExternalSizeCurve(other.m_ExternalSizeCurve), m_ExternalAlphaCurve(other.m_ExternalAlphaCurve),
      m_ExternalDragCurve(other.m_ExternalDragCurve), m_ExternalColorCurve(other.m_ExternalColorCurve)
{
    if (m_Pool.HasPhysicsHandles())
    {
        for (uint32 i = 0; i < m_Pool.PhysicsBodyID.Num(); ++i)
            m_Pool.PhysicsBodyID[i] = 0;
    }
    m_PhysicsFloorID = 0;
    m_PhysicsStaticDirty = true;
}

ParticleEmitter &ParticleEmitter::operator=(const ParticleEmitter &other)
{
    if (this == &other)
        return *this;
    DestroyLocalPhysicsWorld();
    m_Config = other.m_Config;
    m_Pool = other.m_Pool;
    m_Events = other.m_Events;
    m_LastFrameEvents = other.m_LastFrameEvents;
    m_EventCallback = other.m_EventCallback;
    m_LastOrigin = other.m_LastOrigin;
    m_Rng = other.m_Rng;
    m_SpawnAccum = other.m_SpawnAccum;
    m_ElapsedTime = other.m_ElapsedTime;
    m_CycleTime = other.m_CycleTime;
    m_TrailSampleAccum = other.m_TrailSampleAccum;
    m_BurstCyclesFired = other.m_BurstCyclesFired;
    m_BurstNextTime = other.m_BurstNextTime;
    m_CycleDone = other.m_CycleDone;
    m_SourceDir = other.m_SourceDir;
    m_ParamCollection = other.m_ParamCollection;
    m_LoadedParamVersion = other.m_LoadedParamVersion;
    m_ExternalSizeCurve = other.m_ExternalSizeCurve;
    m_ExternalAlphaCurve = other.m_ExternalAlphaCurve;
    m_ExternalDragCurve = other.m_ExternalDragCurve;
    m_ExternalColorCurve = other.m_ExternalColorCurve;
    m_ScriptInstance.Reset();
    m_ModuleInstances.Clear();
    m_SpawnSubEmitters.Clear();
    m_DeathSubEmitters.Clear();
    m_CollisionSubEmitters.Clear();
    m_CustomEventSubEmitters.Clear();
    if (m_Pool.HasPhysicsHandles())
    {
        for (uint32 i = 0; i < m_Pool.PhysicsBodyID.Num(); ++i)
            m_Pool.PhysicsBodyID[i] = 0;
    }
    m_PhysicsStaticDirty = true;
    return *this;
}

ParticleEmitter::ParticleEmitter(ParticleEmitter &&other) noexcept
    : m_Config(TEMove(other.m_Config)), m_Pool(TEMove(other.m_Pool)), m_Events(TEMove(other.m_Events)),
      m_LastFrameEvents(TEMove(other.m_LastFrameEvents)), m_EventCallback(TEMove(other.m_EventCallback)),
      m_LastOrigin(other.m_LastOrigin), m_Rng(other.m_Rng), m_SpawnAccum(other.m_SpawnAccum), m_ElapsedTime(other.m_ElapsedTime),
      m_CycleTime(other.m_CycleTime), m_TrailSampleAccum(other.m_TrailSampleAccum),
      m_BurstCyclesFired(TEMove(other.m_BurstCyclesFired)), m_BurstNextTime(TEMove(other.m_BurstNextTime)),
      m_CycleDone(other.m_CycleDone), m_SourceDir(TEMove(other.m_SourceDir)),
      m_ParamCollection(TEMove(other.m_ParamCollection)), m_LoadedParamVersion(other.m_LoadedParamVersion),
      m_ScriptInstance(TEMove(other.m_ScriptInstance)), m_ModuleInstances(TEMove(other.m_ModuleInstances)),
      m_SpawnSubEmitters(TEMove(other.m_SpawnSubEmitters)), m_DeathSubEmitters(TEMove(other.m_DeathSubEmitters)),
      m_CollisionSubEmitters(TEMove(other.m_CollisionSubEmitters)),
      m_CustomEventSubEmitters(TEMove(other.m_CustomEventSubEmitters)),
      m_ExternalSizeCurve(TEMove(other.m_ExternalSizeCurve)),
      m_ExternalAlphaCurve(TEMove(other.m_ExternalAlphaCurve)),
      m_ExternalDragCurve(TEMove(other.m_ExternalDragCurve)),
      m_ExternalColorCurve(TEMove(other.m_ExternalColorCurve)),
      m_LocalPhysicsWorld(TEMove(other.m_LocalPhysicsWorld)), m_PhysicsFloorID(other.m_PhysicsFloorID),
      m_PhysicsForceFieldIDs(TEMove(other.m_PhysicsForceFieldIDs)), m_PhysicsStaticDirty(other.m_PhysicsStaticDirty)
{
    other.m_PhysicsFloorID = 0;
    if (m_LocalPhysicsWorld)
        m_LocalPhysicsWorld->SetCollisionBeginCallback(&ParticleEmitter::OnPhysicsCollisionBegin, this);
}

ParticleEmitter &ParticleEmitter::operator=(ParticleEmitter &&other) noexcept
{
    if (this == &other)
        return *this;
    DestroyLocalPhysicsWorld();
    m_Config = TEMove(other.m_Config);
    m_Pool = TEMove(other.m_Pool);
    m_Events = TEMove(other.m_Events);
    m_LastFrameEvents = TEMove(other.m_LastFrameEvents);
    m_EventCallback = TEMove(other.m_EventCallback);
    m_LastOrigin = other.m_LastOrigin;
    m_Rng = other.m_Rng;
    m_SpawnAccum = other.m_SpawnAccum;
    m_ElapsedTime = other.m_ElapsedTime;
    m_CycleTime = other.m_CycleTime;
    m_TrailSampleAccum = other.m_TrailSampleAccum;
    m_BurstCyclesFired = TEMove(other.m_BurstCyclesFired);
    m_BurstNextTime = TEMove(other.m_BurstNextTime);
    m_CycleDone = other.m_CycleDone;
    m_SourceDir = TEMove(other.m_SourceDir);
    m_ParamCollection = TEMove(other.m_ParamCollection);
    m_LoadedParamVersion = other.m_LoadedParamVersion;
    m_ScriptInstance = TEMove(other.m_ScriptInstance);
    m_ModuleInstances = TEMove(other.m_ModuleInstances);
    m_SpawnSubEmitters = TEMove(other.m_SpawnSubEmitters);
    m_DeathSubEmitters = TEMove(other.m_DeathSubEmitters);
    m_CollisionSubEmitters = TEMove(other.m_CollisionSubEmitters);
    m_CustomEventSubEmitters = TEMove(other.m_CustomEventSubEmitters);
    m_ExternalSizeCurve = TEMove(other.m_ExternalSizeCurve);
    m_ExternalAlphaCurve = TEMove(other.m_ExternalAlphaCurve);
    m_ExternalDragCurve = TEMove(other.m_ExternalDragCurve);
    m_ExternalColorCurve = TEMove(other.m_ExternalColorCurve);
    m_LocalPhysicsWorld = TEMove(other.m_LocalPhysicsWorld);
    m_PhysicsFloorID = other.m_PhysicsFloorID;
    m_PhysicsForceFieldIDs = TEMove(other.m_PhysicsForceFieldIDs);
    m_PhysicsStaticDirty = other.m_PhysicsStaticDirty;
    other.m_PhysicsFloorID = 0;
    if (m_LocalPhysicsWorld)
        m_LocalPhysicsWorld->SetCollisionBeginCallback(&ParticleEmitter::OnPhysicsCollisionBegin, this);
    return *this;
}

void ParticleEmitter::EnsureTrailHistoryAllocated()
{
    uint32 needed = 0;
    if (m_Config.TrailLength > 0)
        needed = static_cast<uint32>(Clamp(m_Config.TrailLength, 2, static_cast<int32>(kMaxParticleTrailPoints)));
    else if (m_Config.RenderMode == EParticleRenderMode::Ribbon)
        needed = kMaxParticleTrailPoints;

    m_Pool.EnableTrailHistory(needed);
}

void ParticleEmitter::Configure(const ParticleEmitterConfig &cfg)
{
    const bool modeChanged = (cfg.PhysicsMode != m_Config.PhysicsMode);
    m_Config = cfg;
    uint32 cap = cfg.MaxParticles < s_GlobalScalability.MaxParticlesPerEmitter
                     ? cfg.MaxParticles
                     : s_GlobalScalability.MaxParticlesPerEmitter;
    if (cap < 1u)
        cap = 1u;
    m_Pool.Reserve(cap);
    EnsureTrailHistoryAllocated();
    ResetBurstStates();
    if (modeChanged && cfg.PhysicsMode != EParticlePhysicsMode::PhysicsBodies)
    {
        DestroyLocalPhysicsWorld();
        m_Pool.EnablePhysicsHandles(false);
    }
    else if (cfg.PhysicsMode == EParticlePhysicsMode::PhysicsBodies)
    {
        m_Pool.EnablePhysicsHandles(true);
        m_PhysicsStaticDirty = true;
    }
}

void ParticleEmitter::ResetBurstStates()
{
    const size_t n = m_Config.BurstList.Num();
    m_BurstCyclesFired.Resize(n);
    m_BurstNextTime.Resize(n);
    for (size_t i = 0; i < n; ++i)
    {
        m_BurstCyclesFired[i] = 0;
        m_BurstNextTime[i] = Max(0.0f, m_Config.BurstList[i].Time);
    }
}

void ParticleEmitter::Reset()
{
    if (m_LocalPhysicsWorld && m_Pool.HasPhysicsHandles())
    {
        const uint32 count = m_Pool.GetCount();
        for (uint32 i = 0; i < count; ++i)
        {
            if (m_Pool.PhysicsBodyID[i] != 0)
                DestroyPhysicsParticleBody(m_Pool.PhysicsBodyID[i]);
        }
    }
    m_Pool.Clear();
    m_Events.Clear();
    m_LastFrameEvents.Clear();
    m_SpawnAccum = 0.0f;
    m_ElapsedTime = 0.0f;
    m_CycleTime = 0.0f;
    m_TrailSampleAccum = 0.0f;
    m_CycleDone = false;
    ResetBurstStates();
    m_PhysicsStaticDirty = true;

    for (size_t i = 0; i < m_SpawnSubEmitters.Num(); ++i)
        if (m_SpawnSubEmitters[i])
            m_SpawnSubEmitters[i]->Reset();
    for (size_t i = 0; i < m_DeathSubEmitters.Num(); ++i)
        if (m_DeathSubEmitters[i])
            m_DeathSubEmitters[i]->Reset();
    for (size_t i = 0; i < m_CollisionSubEmitters.Num(); ++i)
        if (m_CollisionSubEmitters[i])
            m_CollisionSubEmitters[i]->Reset();
    for (size_t i = 0; i < m_CustomEventSubEmitters.Num(); ++i)
        if (m_CustomEventSubEmitters[i])
            m_CustomEventSubEmitters[i]->Reset();

    CompileScripts();
}

void ParticleEmitter::OnPhysicsCollisionBegin(uint32 entityA, uint32 entityB, const TEVector2 &normal, void *userData)
{
    ParticleEmitter *self = static_cast<ParticleEmitter *>(userData);
    if (!self || !self->m_LocalPhysicsWorld || !self->m_Config.EmitCollisionEvents)
        return;

    if (entityA == self->m_PhysicsFloorID && entityB == self->m_PhysicsFloorID)
        return;

    uint32 targetID = (entityA != self->m_PhysicsFloorID) ? entityA : entityB;
    TEVector2 posM, velM;
    self->m_LocalPhysicsWorld->GetRawBodyState(targetID, posM, velM);

    ParticleEvent evt;
    evt.Type = EParticleEventType::OnCollision;
    evt.Position = posM * kPxPerMeter;
    evt.Velocity = velM * kPxPerMeter;
    evt.Normal = normal;
    self->PushEvent(evt);
}

void ParticleEmitter::EnsureLocalPhysicsWorld()
{
    if (m_LocalPhysicsWorld)
        return;
    m_LocalPhysicsWorld = CreateScope<PhysicsWorld>();
    m_LocalPhysicsWorld->SetGravity(m_Config.Gravity * kMetersPerPx);
    m_LocalPhysicsWorld->SetCollisionBeginCallback(&ParticleEmitter::OnPhysicsCollisionBegin, this);
    m_Pool.EnablePhysicsHandles(true);
    m_PhysicsStaticDirty = true;
}

void ParticleEmitter::DestroyLocalPhysicsWorld()
{
    if (!m_LocalPhysicsWorld)
        return;
    m_LocalPhysicsWorld->SetCollisionBeginCallback(nullptr, nullptr);
    m_LocalPhysicsWorld.Reset();
    m_PhysicsFloorID = 0;
    m_PhysicsForceFieldIDs.Clear();
    m_PhysicsStaticDirty = true;
    if (m_Pool.HasPhysicsHandles())
    {
        for (uint32 i = 0; i < m_Pool.PhysicsBodyID.Num(); ++i)
            m_Pool.PhysicsBodyID[i] = 0;
    }
}

void ParticleEmitter::SyncPhysicsStaticObjects()
{
    if (!m_LocalPhysicsWorld)
        return;

    m_LocalPhysicsWorld->SetGravity(m_Config.Gravity * kMetersPerPx);

    if (!m_PhysicsStaticDirty)
        return;
    m_PhysicsStaticDirty = false;

    if (m_PhysicsFloorID != 0)
    {
        m_LocalPhysicsWorld->RemoveRawBody(m_PhysicsFloorID);
        m_PhysicsFloorID = 0;
    }
    if (m_Config.EnableCollision)
    {
        TEArray<TEVector2> pts;
        pts.Add(TEVector2(-40.0f, 0.0f));
        pts.Add(TEVector2(40.0f, 0.0f));
        m_PhysicsFloorID = m_LocalPhysicsWorld->AddChainColliderBody(
            TEVector2(0.0f, m_Config.CollisionFloorY * kMetersPerPx), pts, m_Config.Restitution,
            m_Config.ParticleFriction);
    }

    for (size_t i = 0; i < m_PhysicsForceFieldIDs.Num(); ++i)
        m_LocalPhysicsWorld->RemoveRawBody(m_PhysicsForceFieldIDs[i]);
    m_PhysicsForceFieldIDs.Clear();

    for (size_t i = 0; i < m_Config.Attractors.Num(); ++i)
    {
        const ParticleForcePoint &fp = m_Config.Attractors[i];
        if (Abs(fp.Strength) < 1e-4f || fp.Radius <= 0.0f)
            continue;
        // Force field type: 0 = Inward (attractor), 1 = Outward (repulsor)
        uint32 fid = m_LocalPhysicsWorld->AddForceFieldPoint(fp.Position * kMetersPerPx, fp.Strength >= 0.0f ? 0 : 1,
                                                             Abs(fp.Strength) * kMetersPerPx, fp.Radius * kMetersPerPx);
        if (fid != 0)
            m_PhysicsForceFieldIDs.Add(fid);
    }
}

uint32 ParticleEmitter::CreatePhysicsParticleBody(float32 x, float32 y, float32 vx, float32 vy, float32 radius)
{
    if (!m_LocalPhysicsWorld)
        return 0;
    return m_LocalPhysicsWorld->AddCircleParticleBody(TEVector2(x * kMetersPerPx, y * kMetersPerPx),
                                                        TEVector2(vx * kMetersPerPx, vy * kMetersPerPx),
                                                        radius * kMetersPerPx, m_Config.ParticleMass, m_Config.Drag,
                                                        m_Config.Restitution, m_Config.ParticleFriction);
}

void ParticleEmitter::DestroyPhysicsParticleBody(uint32 bodyID)
{
    if (m_LocalPhysicsWorld && bodyID != 0)
        m_LocalPhysicsWorld->RemoveRawBody(bodyID);
}

uint32 ParticleEmitter::GetPhysicsBodyCount() const
{
    if (!m_LocalPhysicsWorld || !m_Pool.HasPhysicsHandles())
        return 0;
    uint32 live = 0;
    const uint32 n = m_Pool.GetCount();
    for (uint32 i = 0; i < n; ++i)
    {
        if (m_Pool.PhysicsBodyID[i] != 0)
            ++live;
    }
    return live;
}

void ParticleEmitter::SyncConfigToScript(TScriptInstance &inst) const
{
    inst.SetPropertyValue("spawn_rate", TScriptValue(static_cast<double>(m_Config.SpawnRate)));
    inst.SetPropertyValue("size_start", TScriptValue(static_cast<double>(m_Config.SizeStart)));
    inst.SetPropertyValue("size_end", TScriptValue(static_cast<double>(m_Config.SizeEnd)));
    inst.SetPropertyValue("velocity_spread", TScriptValue(static_cast<double>(m_Config.VelocitySpread)));
    inst.SetPropertyValue("drag", TScriptValue(static_cast<double>(m_Config.Drag)));
    inst.SetPropertyValue("gravity_x", TScriptValue(static_cast<double>(m_Config.Gravity.x)));
    inst.SetPropertyValue("gravity_y", TScriptValue(static_cast<double>(m_Config.Gravity.y)));
    inst.SetPropertyValue("initial_vx", TScriptValue(static_cast<double>(m_Config.InitialVelocity.x)));
    inst.SetPropertyValue("initial_vy", TScriptValue(static_cast<double>(m_Config.InitialVelocity.y)));
    inst.SetPropertyValue("lifetime_min", TScriptValue(static_cast<double>(m_Config.LifetimeMin)));
    inst.SetPropertyValue("lifetime_max", TScriptValue(static_cast<double>(m_Config.LifetimeMax)));
    inst.SetPropertyValue("vortex_strength", TScriptValue(static_cast<double>(m_Config.VortexStrength)));
    inst.SetPropertyValue("vortex_radial_pull", TScriptValue(static_cast<double>(m_Config.VortexRadialPull)));
    inst.SetPropertyValue("funnel_slope", TScriptValue(static_cast<double>(m_Config.FunnelSlope)));
    inst.SetPropertyValue("funnel_base_radius", TScriptValue(static_cast<double>(m_Config.FunnelBaseRadius)));
    inst.SetPropertyValue("turbulence_strength", TScriptValue(static_cast<double>(m_Config.TurbulenceStrength)));
    inst.SetPropertyValue("turbulence_freq", TScriptValue(static_cast<double>(m_Config.TurbulenceFreq)));
    inst.SetPropertyValue("streak_length", TScriptValue(static_cast<double>(m_Config.StreakLength)));
    inst.SetPropertyValue("uv_pan_x", TScriptValue(static_cast<double>(m_Config.UVPanSpeed.x)));
    inst.SetPropertyValue("uv_pan_y", TScriptValue(static_cast<double>(m_Config.UVPanSpeed.y)));
    inst.SetPropertyValue("shape_radius", TScriptValue(static_cast<double>(m_Config.ShapeRadius)));
    inst.SetPropertyValue("elapsed_time", TScriptValue(static_cast<double>(m_ElapsedTime)));
    for (const auto &[name, val] : m_ParamCollection.GetParams())
    {
        switch (val.Type)
        {
        case EDataPropertyType::Float:
            inst.SetPropertyValue(name, TScriptValue::Number(static_cast<double>(val.FloatVal)));
            break;
        case EDataPropertyType::Double:
            inst.SetPropertyValue(name, TScriptValue::Number(val.DoubleVal));
            break;
        case EDataPropertyType::Int:
            inst.SetPropertyValue(name, TScriptValue::Number(static_cast<double>(val.IntVal)));
            break;
        case EDataPropertyType::Int64:
            inst.SetPropertyValue(name, TScriptValue::Number(static_cast<double>(val.Int64Val)));
            break;
        case EDataPropertyType::Bool:
            inst.SetPropertyValue(name, TScriptValue::Bool(val.BoolVal));
            break;
        case EDataPropertyType::String:
            inst.SetPropertyValue(name, TScriptValue::String(val.GetStringVal()));
            break;
        case EDataPropertyType::Vector2:
            inst.SetPropertyValue(name, TScriptValue::Vec2(val.Vec2Val));
            break;
        case EDataPropertyType::Vector3:
            inst.SetPropertyValue(name, TScriptValue::Vec3(val.Vec3Val));
            break;
        case EDataPropertyType::Vector4:
            inst.SetPropertyValue(name, TScriptValue::Vec4(val.Vec4Val));
            break;
        case EDataPropertyType::Color:
        {
            const auto c = val.ColorVal.GetValue();
            inst.SetPropertyValue(name, TScriptValue::Color(TEVector4(c.r, c.g, c.b, c.a)));
            break;
        }
        case EDataPropertyType::AssetHandle:
            inst.SetPropertyValue(name, TScriptValue::AssetRef(val.HandleVal, val.GetTypeId()));
            break;
        default:
            break;
        }
    }
}

void ParticleEmitter::SyncScriptToConfig(const TScriptInstance &inst)
{
    auto readFloat = [&](const char *name, float32 &target)
    {
        TScriptValue v = inst.GetPropertyValue(name);
        if (v.type == EScriptValueType::Number)
            target = static_cast<float32>(v.numberVal);
    };
    readFloat("spawn_rate", m_Config.SpawnRate);
    readFloat("size_start", m_Config.SizeStart);
    readFloat("size_end", m_Config.SizeEnd);
    readFloat("velocity_spread", m_Config.VelocitySpread);
    readFloat("drag", m_Config.Drag);
    readFloat("gravity_x", m_Config.Gravity.x);
    readFloat("gravity_y", m_Config.Gravity.y);
    readFloat("initial_vx", m_Config.InitialVelocity.x);
    readFloat("initial_vy", m_Config.InitialVelocity.y);
    readFloat("lifetime_min", m_Config.LifetimeMin);
    readFloat("lifetime_max", m_Config.LifetimeMax);
    readFloat("vortex_strength", m_Config.VortexStrength);
    readFloat("vortex_radial_pull", m_Config.VortexRadialPull);
    readFloat("funnel_slope", m_Config.FunnelSlope);
    readFloat("funnel_base_radius", m_Config.FunnelBaseRadius);
    readFloat("turbulence_strength", m_Config.TurbulenceStrength);
    readFloat("turbulence_freq", m_Config.TurbulenceFreq);
    readFloat("streak_length", m_Config.StreakLength);
    readFloat("uv_pan_x", m_Config.UVPanSpeed.x);
    readFloat("uv_pan_y", m_Config.UVPanSpeed.y);
    readFloat("shape_radius", m_Config.ShapeRadius);
}

TEString ParticleEmitter::StripLeadingAssetsPrefix(const TEString &rawPath)
{
    TEString clean = rawPath.Replace("\\", "/");
    if (clean.StartsWith("./"))
        clean = clean.Substr(2);
    if (clean.StartsWith("Assets/", ESearchCase::IgnoreCase))
        clean = clean.Substr(7);
    return clean;
}

TEString ParticleEmitter::ResolveAssetPath(const TEString &relOrAbs) const
{
    if (relOrAbs.IsEmpty() || TEFileSystem::Exists(relOrAbs))
        return relOrAbs;
    TEString normalized = relOrAbs.Replace("\\", "/");
    if (TEFileSystem::Exists(normalized))
        return normalized;
    TEString stripped = StripLeadingAssetsPrefix(normalized);
    if (!m_SourceDir.IsEmpty())
    {
        TEString candidate = m_SourceDir + "/" + normalized;
        if (TEFileSystem::Exists(candidate))
            return candidate;
        if (stripped != normalized)
        {
            TEString strippedCand = m_SourceDir + "/" + stripped;
            if (TEFileSystem::Exists(strippedCand))
                return strippedCand;
        }
    }
    TEString assetDir = Project::GetAssetDirectory();
    if (!assetDir.IsEmpty())
    {
        TEString candidate = assetDir / stripped;
        if (TEFileSystem::Exists(candidate))
            return candidate;
        TEString rawCand = assetDir / normalized;
        if (TEFileSystem::Exists(rawCand))
            return rawCand;
    }
    return relOrAbs;
}

void ParticleEmitter::PushEvent(const ParticleEvent &evt)
{
    m_Events.Push(evt);
    if (evt.Type == EParticleEventType::OnCustom)
        m_LastFrameEvents.Push(evt);
    if (m_EventCallback)
        m_EventCallback(evt);
}

void ParticleEmitter::EmitScriptEvent(const TEString &eventName)
{
    TriggerEvent(eventName, m_LastOrigin, -1);
}

void ParticleEmitter::EmitScriptEventAt(const TEString &eventName, float32 x, float32 y)
{
    TriggerEvent(eventName, TEVector2(x, y), -1);
}

void ParticleEmitter::Warmup(float32 seconds, const TEVector2 &origin, float32 stepDt)
{
    if (seconds <= 0.0f || stepDt <= 0.0f)
        return;
    const float32 clamped = Min(seconds, 5.0f);
    const int32 steps = Clamp(static_cast<int32>(clamped / stepDt), 1, 300);
    for (int32 s = 0; s < steps; ++s)
        Tick(stepDt, origin, nullptr, kMetersPerPx);
}

void ParticleEmitter::SyncLegacySubEmitterFields()
{
    if (!m_Config.SubEmittersOnDeath.IsEmpty())
    {
        m_Config.SubEmitterOnDeathPath = m_Config.SubEmittersOnDeath[0].Path;
        m_Config.SubEmitterOnDeathBurst = m_Config.SubEmittersOnDeath[0].BurstCount;
    }
    else
    {
        m_Config.SubEmitterOnDeathPath = "";
    }
    if (!m_Config.SubEmittersOnCollision.IsEmpty())
    {
        m_Config.SubEmitterOnCollisionPath = m_Config.SubEmittersOnCollision[0].Path;
        m_Config.SubEmitterOnCollisionBurst = m_Config.SubEmittersOnCollision[0].BurstCount;
    }
    else
    {
        m_Config.SubEmitterOnCollisionPath = "";
    }
}

void ParticleEmitter::LoadExternalCurves()
{
    m_ExternalSizeCurve.Clear();
    m_ExternalAlphaCurve.Clear();
    m_ExternalDragCurve.Clear();
    m_ExternalColorCurve.Clear();

    auto loadFloat = [&](const TEString &relPath, TECurveFloat &outCurve)
    {
        if (relPath.IsEmpty())
            return;
        TEString resolved = ResolveAssetPath(relPath);
        if (!TEFileSystem::Exists(resolved))
            return;
        TECurveFloatAsset asset;
        if (asset.LoadFromFile(resolved))
            outCurve = asset.Curve;
    };

    loadFloat(m_Config.SizeCurvePath, m_ExternalSizeCurve);
    loadFloat(m_Config.AlphaCurvePath, m_ExternalAlphaCurve);
    loadFloat(m_Config.DragCurvePath, m_ExternalDragCurve);

    if (!m_Config.ColorCurvePath.IsEmpty())
    {
        TEString resolved = ResolveAssetPath(m_Config.ColorCurvePath);
        if (TEFileSystem::Exists(resolved))
        {
            TECurveColorAsset asset;
            if (asset.LoadFromFile(resolved))
                m_ExternalColorCurve = asset.Curve;
        }
    }
}

void ParticleEmitter::ReloadParamCollection()
{
    m_ParamCollection.Clear();
    m_LoadedParamVersion = ParticleParamCollection::GetGlobalVersion();
    if (!m_Config.ParamCollectionPath.IsEmpty())
    {
        TEString resolved = ResolveAssetPath(m_Config.ParamCollectionPath);
        if (TEFileSystem::Exists(resolved))
            m_ParamCollection.LoadFromFile(resolved);
    }
}

void ParticleEmitter::ReloadDependencies()
{
    ReloadParamCollection();
    LoadExternalCurves();

    if (m_Config.SubEmittersOnDeath.IsEmpty() && !m_Config.SubEmitterOnDeathPath.IsEmpty())
        m_Config.SubEmittersOnDeath.Add({m_Config.SubEmitterOnDeathPath, m_Config.SubEmitterOnDeathBurst});
    if (m_Config.SubEmittersOnCollision.IsEmpty() && !m_Config.SubEmitterOnCollisionPath.IsEmpty())
        m_Config.SubEmittersOnCollision.Add({m_Config.SubEmitterOnCollisionPath, m_Config.SubEmitterOnCollisionBurst});

    auto loadSubList = [&](const TEArray<ParticleSubEmitterEntry> &entries, TEArray<TERef<ParticleEmitter>> &outList)
    {
        outList.Clear();
        if (t_SubEmitterLoadDepth >= kMaxSubEmitterLoadDepth)
            return;
        for (size_t i = 0; i < entries.Num(); ++i)
        {
            if (entries[i].Path.IsEmpty())
                continue;
            TEString resolved = ResolveAssetPath(entries[i].Path);
            if (!TEFileSystem::Exists(resolved))
                continue;
            if (resolved.GetStem() == m_Config.Name)
                continue;
            TEString normKey = resolved.Replace("\\", "/").ToLower();
            if (t_ActiveLoadPaths.find(normKey) != t_ActiveLoadPaths.end())
            {
                TE_CORE_WARN("[ParticleFX] Skipping cyclic sub-emitter reference: {} -> {}", m_Config.Name.c_str(),
                             resolved.c_str());
                continue;
            }
            auto sub = CreateRef<ParticleEmitter>();
            if (sub->LoadFromFile(resolved))
                outList.Add(TEMove(sub));
        }
    };

    loadSubList(m_Config.SubEmittersOnSpawn, m_SpawnSubEmitters);
    loadSubList(m_Config.SubEmittersOnDeath, m_DeathSubEmitters);
    loadSubList(m_Config.SubEmittersOnCollision, m_CollisionSubEmitters);
    m_CustomEventSubEmitters.Clear();
    m_CustomEventSubEmitters.Resize(m_Config.CustomEvents.Num());
    if (t_SubEmitterLoadDepth < kMaxSubEmitterLoadDepth)
    {
        for (size_t i = 0; i < m_Config.CustomEvents.Num(); ++i)
        {
            const TEString &evPath = m_Config.CustomEvents[i].SubEmitterPath;
            if (evPath.IsEmpty())
                continue;
            TEString resolved = ResolveAssetPath(evPath);
            if (!TEFileSystem::Exists(resolved) || resolved.GetStem() == m_Config.Name)
                continue;
            TEString normKey = resolved.Replace("\\", "/").ToLower();
            if (t_ActiveLoadPaths.find(normKey) != t_ActiveLoadPaths.end())
            {
                TE_CORE_WARN("[ParticleFX] Skipping cyclic custom-event sub-emitter: {} -> {}", m_Config.Name.c_str(),
                             resolved.c_str());
                continue;
            }
            auto sub = CreateRef<ParticleEmitter>();
            if (sub->LoadFromFile(resolved))
                m_CustomEventSubEmitters[i] = TEMove(sub);
        }
    }
    SyncLegacySubEmitterFields();
}

void ParticleEmitter::CompileScripts()
{
    m_ScriptInstance.Reset();
    m_ModuleInstances.Clear();

    if (!m_Config.TScriptSource.IsEmpty())
    {
        TScriptAsset asset(m_Config.TScriptSource);
        if (asset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->LoadFromAsset(asset);
            inst->BindObject(this, "ParticleEmitter");
            SyncConfigToScript(*inst);
            inst->DispatchReady();
            SyncScriptToConfig(*inst);
            m_ScriptInstance = TEMove(inst);
        }
    }

    for (size_t i = 0; i < m_Config.ModulePaths.Num(); ++i)
    {
        TEString modPath = ResolveAssetPath(m_Config.ModulePaths[i]);
        if (modPath.IsEmpty() || !TEFileSystem::Exists(modPath))
            continue;
        TEString content = TEFileSystem::ReadAllText(modPath);
        int32 sep = content.Find("---TSCRIPT---");
        if (sep == -1)
            continue;
        TEString modSrc = content.Mid(static_cast<size_t>(sep + 13));
        if (modSrc.Trim().IsEmpty())
            continue;
        TScriptAsset modAsset(modSrc);
        if (modAsset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->LoadFromAsset(modAsset);
            inst->BindObject(this, "ParticleEmitter");
            SyncConfigToScript(*inst);
            inst->DispatchReady();
            SyncScriptToConfig(*inst);
            m_ModuleInstances.Add(TEMove(inst));
        }
    }
}

TEVector2 ParticleEmitter::SampleShapeOffset(TEVector2 &outDirHint)
{
    outDirHint = TEVector2(0.0f, 1.0f);
    switch (m_Config.Shape)
    {
    case EParticleShape::Point:
        return TEVector2(0.0f, 0.0f);
    case EParticleShape::Circle:
    {
        float32 angle = m_Rng.Range(0.0f, kTwoPi);
        float32 rMin = Clamp(m_Config.ShapeInnerRadius, 0.0f, Max(0.0f, m_Config.ShapeRadius));
        float32 rMax = Max(rMin, m_Config.ShapeRadius);
        float32 r = Sqrt(m_Rng.Range(rMin * rMin, rMax * rMax));
        outDirHint = TEVector2(Cos(angle), Sin(angle));
        return outDirHint * r;
    }
    case EParticleShape::Box:
    {
        float32 rx = m_Rng.Range(-m_Config.ShapeBoxExtents.x, m_Config.ShapeBoxExtents.x);
        float32 ry = m_Rng.Range(-m_Config.ShapeBoxExtents.y, m_Config.ShapeBoxExtents.y);
        return TEVector2(rx, ry);
    }
    case EParticleShape::Line:
    {
        float32 half = m_Config.ShapeLineLength * 0.5f;
        float32 lx = m_Rng.Range(-half, half);
        return TEVector2(lx, 0.0f);
    }
    case EParticleShape::Cone:
    default:
    {
        float32 angle = m_Rng.Range(-m_Config.ConeAngleDeg, m_Config.ConeAngleDeg) * kDegToRad;
        outDirHint = TEVector2(Sin(angle), Cos(angle));
        if (m_Config.ShapeRadius > 0.0f)
            return TEVector2(m_Rng.Range(-m_Config.ShapeRadius, m_Config.ShapeRadius), 0.0f);
        return TEVector2(0.0f, 0.0f);
    }
    }
}

void ParticleEmitter::SpawnParticleAt(const TEVector2 &origin, const TEVector2 &inheritedVelocity)
{
    int32 idx = m_Pool.SpawnOne();
    if (idx < 0)
        return;

    uint32 i = static_cast<uint32>(idx);
    TEVector2 dirHint;
    TEVector2 shapeOffset = SampleShapeOffset(dirHint);
    float32 px = origin.x + shapeOffset.x;
    float32 py = origin.y + shapeOffset.y;
    m_Pool.PosX[i] = px;
    m_Pool.PosY[i] = py;

    float32 speedScale = m_Rng.Range(Min(m_Config.SpeedScaleMin, m_Config.SpeedScaleMax),
                                     Max(m_Config.SpeedScaleMin, m_Config.SpeedScaleMax));
    float32 spreadX = m_Rng.Range(-m_Config.VelocitySpread, m_Config.VelocitySpread);
    float32 spreadY = m_Rng.Range(-m_Config.VelocitySpread * 0.5f, m_Config.VelocitySpread * 0.5f);

    float32 baseVx = m_Config.InitialVelocity.x * speedScale;
    float32 baseVy = m_Config.InitialVelocity.y * speedScale;
    if (m_Config.Shape == EParticleShape::Circle)
    {
        float32 speed = Sqrt(baseVx * baseVx + baseVy * baseVy);
        baseVx = dirHint.x * speed;
        baseVy = dirHint.y * speed;
    }
    else if (m_Config.Shape == EParticleShape::Cone && m_Config.ConeAngleDeg > 0.0f)
    {
        float32 speed = Sqrt(baseVx * baseVx + baseVy * baseVy);
        float32 baseAngle = (speed > 1e-4f) ? Atan2(baseVx, baseVy) : 0.0f;
        float32 coneOff = m_Rng.Range(-m_Config.ConeAngleDeg, m_Config.ConeAngleDeg) * kDegToRad;
        baseVx = Sin(baseAngle + coneOff) * speed;
        baseVy = Cos(baseAngle + coneOff) * speed;
    }

    float32 vx = baseVx + spreadX + inheritedVelocity.x;
    float32 vy = baseVy + spreadY + inheritedVelocity.y;
    m_Pool.VelX[i] = vx;
    m_Pool.VelY[i] = vy;

    m_Pool.Age[i] = 0.0f;
    m_Pool.MaxAge[i] = m_Rng.Range(Min(m_Config.LifetimeMin, m_Config.LifetimeMax),
                                   Max(m_Config.LifetimeMin, m_Config.LifetimeMax));
    if (m_Pool.MaxAge[i] < 0.05f)
        m_Pool.MaxAge[i] = 0.05f;

    float32 sizeScale = m_Rng.Range(Min(m_Config.SizeRandomMin, m_Config.SizeRandomMax),
                                    Max(m_Config.SizeRandomMin, m_Config.SizeRandomMax));
    m_Pool.SizeScale[i] = sizeScale;
    m_Pool.Size[i] = m_Config.SizeStart * sizeScale;

    m_Pool.Rotation[i] = m_Rng.Range(Min(m_Config.RotationStartMinDeg, m_Config.RotationStartMaxDeg),
                                     Max(m_Config.RotationStartMinDeg, m_Config.RotationStartMaxDeg)) *
                         kDegToRad;
    m_Pool.AngularVel[i] = m_Rng.Range(Min(m_Config.AngularVelocityMinDeg, m_Config.AngularVelocityMaxDeg),
                                       Max(m_Config.AngularVelocityMinDeg, m_Config.AngularVelocityMaxDeg)) *
                           kDegToRad;

    float32 tintR = 1.0f, tintG = 1.0f, tintB = 1.0f;
    if (m_Config.ColorVariation > 0.0f)
    {
        float32 v = Clamp(m_Config.ColorVariation, 0.0f, 1.0f);
        tintR = Clamp(1.0f + m_Rng.Range(-v, v), 0.0f, 1.5f);
        tintG = Clamp(1.0f + m_Rng.Range(-v, v), 0.0f, 1.5f);
        tintB = Clamp(1.0f + m_Rng.Range(-v, v), 0.0f, 1.5f);
    }
    m_Pool.ColorTintR[i] = tintR;
    m_Pool.ColorTintG[i] = tintG;
    m_Pool.ColorTintB[i] = tintB;
    m_Pool.ColorTintA[i] = 1.0f;

    auto c = m_Config.ColorStart.GetValue();
    m_Pool.ColorR[i] = c.r * tintR;
    m_Pool.ColorG[i] = c.g * tintG;
    m_Pool.ColorB[i] = c.b * tintB;
    m_Pool.ColorA[i] = c.a;

    if (m_Config.FlipBookMode == EParticleFlipBookMode::RandomStatic)
    {
        int32 total = static_cast<int32>(m_Config.FlipBookGrid.x * m_Config.FlipBookGrid.y);
        m_Pool.FlipBookFrame[i] = total > 1 ? static_cast<float32>(m_Rng.NextU32() % static_cast<uint32>(total)) : 0.0f;
    }
    else
    {
        m_Pool.FlipBookFrame[i] = 0.0f;
    }

    if (m_Pool.GetTrailMaxPoints() > 0)
        m_Pool.InitTrail(i, px, py);

    if (m_Config.PhysicsMode == EParticlePhysicsMode::PhysicsBodies && s_GlobalScalability.EnablePhysicsCollision)
    {
        EnsureLocalPhysicsWorld();
        SyncPhysicsStaticObjects();
        m_Pool.PhysicsBodyID[i] = CreatePhysicsParticleBody(px, py, vx, vy, m_Config.ParticleCollisionRadius);
    }

    if (!m_SpawnSubEmitters.IsEmpty())
    {
        ParticleEvent spawnEvt;
        spawnEvt.Type = EParticleEventType::OnSpawn;
        spawnEvt.Position = TEVector2(px, py);
        spawnEvt.Velocity = TEVector2(vx, vy);
        PushEvent(spawnEvt);
    }
}

void ParticleEmitter::EmitBurst(int32 count, const TEVector2 &origin, const TEVector2 &inheritedVelocity)
{
    EnsureTrailHistoryAllocated();
    for (int32 i = 0; i < count; ++i)
        SpawnParticleAt(origin, inheritedVelocity);
}

bool ParticleEmitter::TriggerEvent(const TEString &eventName, const TEVector2 &position, int32 overrideBurst)
{
    if (eventName.IsEmpty())
        return false;

    bool firedAny = false;
    for (size_t i = 0; i < m_Config.CustomEvents.Num(); ++i)
    {
        const ParticleCustomEventEntry &ev = m_Config.CustomEvents[i];
        if (!ev.EventName.Equals(eventName, ESearchCase::IgnoreCase))
            continue;
        if (i >= m_CustomEventSubEmitters.Num() || !m_CustomEventSubEmitters[i])
            continue;
        const int32 burst = (overrideBurst >= 0) ? overrideBurst : ev.BurstCount;
        if (burst > 0)
        {
            const TEVector2 spawnPos = ev.bUseEventPosition ? position : TEVector2(0.0f, 0.0f);
            m_CustomEventSubEmitters[i]->EmitBurst(burst, spawnPos);
            firedAny = true;
        }
    }

    ParticleEvent evt;
    evt.Type = EParticleEventType::OnCustom;
    evt.Position = position;
    evt.EventName = eventName;
    PushEvent(evt);
    return firedAny;
}

bool ParticleEmitter::TriggerEvent(const TEString &eventName, int32 overrideBurst)
{
    return TriggerEvent(eventName, TEVector2(0.0f, 0.0f), overrideBurst);
}

void ParticleEmitter::FireScheduledBursts(float32 prevCycleTime, float32 newCycleTime, const TEVector2 &origin)
{
    const size_t n = m_Config.BurstList.Num();
    if (m_BurstCyclesFired.Num() != n)
        ResetBurstStates();

    for (size_t i = 0; i < n; ++i)
    {
        const ParticleBurstEntry &b = m_Config.BurstList[i];
        if (b.Count <= 0)
            continue;
        while ((b.Cycles == 0 || m_BurstCyclesFired[i] < b.Cycles) && m_BurstNextTime[i] >= prevCycleTime &&
               m_BurstNextTime[i] <= newCycleTime)
        {
            EmitBurst(b.Count, origin);
            m_BurstCyclesFired[i]++;
            if (b.Interval <= 0.001f && b.Cycles == 0)
                break;
            m_BurstNextTime[i] += Max(0.01f, b.Interval);
        }
    }
}

void ParticleEmitter::Tick(float32 dt, const TEVector2 &origin, PhysicsWorld *scenePhysics,
                           float32 emitterToWorldScale)
{
    if (dt <= 0.0f)
        return;

    EnsureTrailHistoryAllocated();
    m_LastOrigin = origin;
    m_ElapsedTime += dt;
    if (m_Events.GetCount() > 0)
        m_LastFrameEvents = m_Events;
    m_Events.Clear();

    // O(1) live ParamCollection hot-reload check
    if (!m_Config.ParamCollectionPath.IsEmpty() && ParticleParamCollection::GetGlobalVersion() != m_LoadedParamVersion)
        ReloadParamCollection();

    // 0. Execute attached TScript & ParticleModules to drive live emitter parameters
    if (m_ScriptInstance)
    {
        SyncConfigToScript(*m_ScriptInstance);
        m_ScriptInstance->DispatchUpdate(dt);
        SyncScriptToConfig(*m_ScriptInstance);
    }
    for (size_t m = 0; m < m_ModuleInstances.Num(); ++m)
    {
        if (m_ModuleInstances[m])
        {
            SyncConfigToScript(*m_ModuleInstances[m]);
            m_ModuleInstances[m]->DispatchUpdate(dt);
            SyncScriptToConfig(*m_ModuleInstances[m]);
        }
    }

    // 1. Timing (StartDelay, Duration, Looping) + Scheduled Bursts + Continuous Spawn
    const bool inStartDelay = (m_ElapsedTime < m_Config.StartDelay);
    if (!inStartDelay && !m_CycleDone)
    {
        const float32 prevCycle = m_CycleTime;
        m_CycleTime += dt;
        FireScheduledBursts(prevCycle, m_CycleTime, origin);

        float32 effectiveRate = m_Config.SpawnRate * s_GlobalScalability.SpawnRateMultiplier;
        m_SpawnAccum += effectiveRate * dt;
        int32 toSpawn = static_cast<int32>(m_SpawnAccum);
        if (toSpawn > 0)
        {
            m_SpawnAccum -= static_cast<float32>(toSpawn);
            for (int32 s = 0; s < toSpawn; ++s)
                SpawnParticleAt(origin);
        }

        if (m_Config.Duration > 0.0f && m_CycleTime >= m_Config.Duration)
        {
            if (m_Config.bLooping)
            {
                m_CycleTime = 0.0f;
                ResetBurstStates();
            }
            else
            {
                m_CycleDone = true;
            }
        }
    }

    // 2. Step dedicated backend-agnostic PhysicsWorld once if enabled
    const bool usePhysicsBodies =
        (m_Config.PhysicsMode == EParticlePhysicsMode::PhysicsBodies && s_GlobalScalability.EnablePhysicsCollision);
    if (usePhysicsBodies)
    {
        EnsureLocalPhysicsWorld();
        SyncPhysicsStaticObjects();
        if (m_LocalPhysicsWorld)
        {
            if (m_Config.VortexStrength != 0.0f || m_Config.VortexRadialPull != 0.0f ||
                m_Config.TurbulenceStrength != 0.0f)
            {
                const uint32 cnt = m_Pool.GetCount();
                for (uint32 i = 0; i < cnt; ++i)
                {
                    uint32 bid = m_Pool.PhysicsBodyID[i];
                    if (bid == 0)
                        continue;
                    TEVector2 posM, velM;
                    if (!m_LocalPhysicsWorld->GetRawBodyState(bid, posM, velM))
                        continue;
                    float32 px = posM.x * kPxPerMeter;
                    float32 py = posM.y * kPxPerMeter;
                    float32 vx = velM.x * kPxPerMeter;
                    float32 vy = velM.y * kPxPerMeter;
                    if (m_Config.VortexStrength != 0.0f || m_Config.VortexRadialPull != 0.0f)
                    {
                        const float32 relY = Max(0.0f, py - origin.y);
                        const float32 hNorm = Max(0.0f, relY * 0.01f);
                        const float32 targetR =
                            m_Config.FunnelBaseRadius + Pow(hNorm, Max(0.25f, m_Config.FunnelExponent)) * 100.0f * m_Config.FunnelSlope;
                        const float32 phaseOffset =
                            m_Config.bCoherentHelix ? (m_ElapsedTime * m_Config.VortexStrength + relY * 0.025f)
                                                    : (m_Pool.Age[i] * m_Config.VortexStrength + static_cast<float32>(i) * 2.39996f);
                        const float32 targetX = origin.x + Sin(phaseOffset) * targetR;
                        vx += (targetX - px) * m_Config.VortexRadialPull * dt;
                        vy += Cos(phaseOffset) * Abs(m_Config.VortexStrength) * 4.5f * dt;
                    }
                    if (m_Config.TurbulenceStrength != 0.0f)
                    {
                        const float32 tp = (m_ElapsedTime + m_Pool.Age[i]) * m_Config.TurbulenceFreq +
                                           static_cast<float32>(i) * 1.61803f;
                        vx += Sin(tp * 1.73f) * m_Config.TurbulenceStrength * dt;
                        vy += Cos(tp * 1.31f) * m_Config.TurbulenceStrength * 0.65f * dt;
                    }
                    m_LocalPhysicsWorld->SetRawBodyVelocity(bid, TEVector2(vx * kMetersPerPx, vy * kMetersPerPx));
                }
            }
            m_LocalPhysicsWorld->Step(dt);
        }
    }

    // 3. Determine active curves (external asset overrides inline curve)
    const TECurveFloat *sizeCurve = !m_ExternalSizeCurve.IsEmpty()
                                        ? &m_ExternalSizeCurve
                                        : (!m_Config.SizeOverLife.IsEmpty() ? &m_Config.SizeOverLife : nullptr);
    const TECurveFloat *alphaCurve = !m_ExternalAlphaCurve.IsEmpty()
                                         ? &m_ExternalAlphaCurve
                                         : (!m_Config.AlphaOverLife.IsEmpty() ? &m_Config.AlphaOverLife : nullptr);
    const TECurveFloat *dragCurve = !m_ExternalDragCurve.IsEmpty()
                                        ? &m_ExternalDragCurve
                                        : (!m_Config.DragOverLife.IsEmpty() ? &m_Config.DragOverLife : nullptr);
    const bool hasExtColor = !m_ExternalColorCurve.R.IsEmpty();
    const bool hasInlineColor = !m_Config.ColorOverLife.R.IsEmpty();
    const TECurveColor *colorCurve =
        hasExtColor ? &m_ExternalColorCurve : (hasInlineColor ? &m_Config.ColorOverLife : nullptr);

    // 4. Trail sample timing
    bool recordTrailSample = false;
    if (m_Pool.GetTrailMaxPoints() > 0)
    {
        m_TrailSampleAccum += dt;
        if (m_TrailSampleAccum >= Max(0.005f, m_Config.TrailRecordInterval))
        {
            m_TrailSampleAccum = 0.0f;
            recordTrailSample = true;
        }
    }

    // 5. DOD SoA Update Loop (zero heap allocations)
    auto cStart = m_Config.ColorStart.GetValue();
    auto cEnd = m_Config.ColorEnd.GetValue();
    const bool useSceneRaycast = (m_Config.PhysicsMode == EParticlePhysicsMode::SceneRaycast && scenePhysics != nullptr &&
                                  s_GlobalScalability.EnablePhysicsCollision);
    const float32 pxToWorld = emitterToWorldScale;

    uint32 i = 0;
    while (i < m_Pool.GetCount())
    {
        m_Pool.Age[i] += dt;
        if (m_Pool.Age[i] >= m_Pool.MaxAge[i])
        {
            ParticleEvent deathEvt;
            deathEvt.Type = EParticleEventType::OnDeath;
            deathEvt.Position = TEVector2(m_Pool.PosX[i], m_Pool.PosY[i]);
            deathEvt.Velocity = TEVector2(m_Pool.VelX[i], m_Pool.VelY[i]);
            PushEvent(deathEvt);

            uint32 killedBodyID = 0;
            m_Pool.Kill(i, &killedBodyID);
            if (killedBodyID != 0)
                DestroyPhysicsParticleBody(killedBodyID);
            continue;
        }

        const float32 t = Clamp(m_Pool.Age[i] / m_Pool.MaxAge[i], 0.0f, 1.0f);

        if (usePhysicsBodies && m_LocalPhysicsWorld && m_Pool.PhysicsBodyID[i] != 0)
        {
            TEVector2 posM, velM;
            m_LocalPhysicsWorld->GetRawBodyState(m_Pool.PhysicsBodyID[i], posM, velM);
            m_Pool.PosX[i] = posM.x * kPxPerMeter;
            m_Pool.PosY[i] = posM.y * kPxPerMeter;
            m_Pool.VelX[i] = velM.x * kPxPerMeter;
            m_Pool.VelY[i] = velM.y * kPxPerMeter;
        }
        else
        {
            const float32 prevX = m_Pool.PosX[i];
            const float32 prevY = m_Pool.PosY[i];

            float32 vx = m_Pool.VelX[i] + m_Config.Gravity.x * dt;
            float32 vy = m_Pool.VelY[i] + m_Config.Gravity.y * dt;

            // Point Attractors / Repulsors
            for (size_t a = 0; a < m_Config.Attractors.Num(); ++a)
            {
                const ParticleForcePoint &fp = m_Config.Attractors[a];
                if (Abs(fp.Strength) < 1e-4f || fp.Radius <= 0.0f)
                    continue;
                const float32 dx = (origin.x + fp.Position.x) - prevX;
                const float32 dy = (origin.y + fp.Position.y) - prevY;
                const float32 distSq = dx * dx + dy * dy;
                const float32 maxR = fp.Radius;
                if (distSq > 1.0f && distSq < maxR * maxR)
                {
                    const float32 dist = Sqrt(distSq);
                    const float32 normDist = 1.0f - (dist / maxR);
                    const float32 falloff = (fp.Falloff == 1.0f) ? normDist : Pow(normDist, Max(0.05f, fp.Falloff));
                    const float32 accel = fp.Strength * falloff * dt;
                    vx += (dx / dist) * accel;
                    vy += (dy / dist) * accel;
                }
            }

            // Per-particle Vortex / Funnel Spiral force (coherent helical bands or jittered swirl)
            if (m_Config.VortexStrength != 0.0f || m_Config.VortexRadialPull != 0.0f)
            {
                const float32 relY = Max(0.0f, prevY - origin.y);
                const float32 hNorm = Max(0.0f, relY * 0.01f);
                const float32 targetR =
                    m_Config.FunnelBaseRadius + Pow(hNorm, Max(0.25f, m_Config.FunnelExponent)) * 100.0f * m_Config.FunnelSlope;
                const float32 bandPhase =
                    m_Config.bCoherentHelix
                        ? (m_ElapsedTime * m_Config.VortexStrength * 0.65f + relY * 0.032f +
                           static_cast<float32>(i % 3u) * 2.0943951f)
                        : (m_Pool.Age[i] * m_Config.VortexStrength + static_cast<float32>(i) * 2.39996f);
                const float32 targetX = origin.x + Sin(bandPhase) * targetR;
                vx += (targetX - prevX) * m_Config.VortexRadialPull * dt;
                if (!m_Config.bCoherentHelix)
                    vy += Cos(bandPhase) * Abs(m_Config.VortexStrength) * 4.5f * dt;
            }

            // Cone taper / inward centerline pull (pinches fire tips upward or flares plumes outward)
            if (m_Config.InwardPull != 0.0f || m_Config.ConeTaper != 0.0f)
            {
                const float32 dxCenter = prevX - origin.x;
                const float32 heightFactor = Clamp(Max(0.0f, prevY - origin.y) / 140.0f, 0.0f, 2.0f);
                vx -= dxCenter * (m_Config.InwardPull + m_Config.ConeTaper * heightFactor) * dt;
            }

            // Per-particle phase-varied turbulence swirl
            if (m_Config.TurbulenceStrength != 0.0f)
            {
                const float32 tp =
                    (m_ElapsedTime + m_Pool.Age[i]) * m_Config.TurbulenceFreq + static_cast<float32>(i) * 1.61803f;
                vx += Sin(tp * 1.73f) * m_Config.TurbulenceStrength * dt;
                vy += Cos(tp * 1.31f) * m_Config.TurbulenceStrength * 0.65f * dt;
            }

            float32 effectiveDrag = m_Config.Drag;
            if (dragCurve)
                effectiveDrag *= Max(0.0f, dragCurve->EvaluateNormalized(t));
            float32 dragFactor = 1.0f - (effectiveDrag * dt);
            if (dragFactor < 0.0f)
                dragFactor = 0.0f;
            float32 xDragFactor = 1.0f - (m_Config.HorizontalDrag * dt);
            if (xDragFactor < 0.0f)
                xDragFactor = 0.0f;

            vx *= dragFactor * xDragFactor;
            vy *= dragFactor;
            float32 newX = prevX + vx * dt;
            float32 newY = prevY + vy * dt;

            // Real scene collider collision via backend-agnostic PhysicsWorld::SweepLine
            if (useSceneRaycast)
            {
                TEVector2 startW(prevX * pxToWorld, prevY * pxToWorld);
                TEVector2 endW(newX * pxToWorld, newY * pxToWorld);
                TESpatialHitResult hit = scenePhysics->SweepLine(startW, endW);
                if (hit.Hit)
                {
                    const float32 invScale = (Abs(pxToWorld) > 1e-5f) ? (1.0f / pxToWorld) : 1.0f;
                    newX = hit.Point.x * invScale + hit.Normal.x * m_Config.ParticleCollisionRadius;
                    newY = hit.Point.y * invScale + hit.Normal.y * m_Config.ParticleCollisionRadius;
                    const float32 vn = vx * hit.Normal.x + vy * hit.Normal.y;
                    if (vn < 0.0f)
                    {
                        vx -= (1.0f + m_Config.Restitution) * vn * hit.Normal.x;
                        vy -= (1.0f + m_Config.Restitution) * vn * hit.Normal.y;
                    }
                    if (m_Config.EmitCollisionEvents)
                    {
                        ParticleEvent colEvt;
                        colEvt.Type = EParticleEventType::OnCollision;
                        colEvt.Position = TEVector2(newX, newY);
                        colEvt.Velocity = TEVector2(vx, vy);
                        colEvt.Normal = hit.Normal;
                        PushEvent(colEvt);
                    }
                }
            }

            // Optional flat floor collision (relative to emitter origin) + OnCollision event
            const float32 floorY = origin.y + m_Config.CollisionFloorY;
            if (m_Config.EnableCollision && s_GlobalScalability.EnablePhysicsCollision && newY < floorY)
            {
                newY = floorY;
                vy = -vy * m_Config.Restitution;
                if (m_Config.EmitCollisionEvents)
                {
                    ParticleEvent colEvt;
                    colEvt.Type = EParticleEventType::OnCollision;
                    colEvt.Position = TEVector2(newX, newY);
                    colEvt.Velocity = TEVector2(vx, vy);
                    colEvt.Normal = TEVector2(0.0f, 1.0f);
                    PushEvent(colEvt);
                }
            }

            m_Pool.VelX[i] = vx;
            m_Pool.VelY[i] = vy;
            m_Pool.PosX[i] = newX;
            m_Pool.PosY[i] = newY;
        }

        // Rotation integration
        m_Pool.Rotation[i] += m_Pool.AngularVel[i] * dt;

        // Record trail ring buffer point
        if (recordTrailSample)
            m_Pool.PushTrailPoint(i, m_Pool.PosX[i], m_Pool.PosY[i]);

        // Size over life (curve or linear)
        if (sizeCurve)
            m_Pool.Size[i] = Max(0.0f, m_Config.SizeStart * sizeCurve->EvaluateNormalized(t) * m_Pool.SizeScale[i]);
        else
            m_Pool.Size[i] = (m_Config.SizeStart + (m_Config.SizeEnd - m_Config.SizeStart) * t) * m_Pool.SizeScale[i];

        // Color & Alpha over life (multi-stop gradient curve or linear)
        float32 cr, cg, cb, ca;
        if (colorCurve)
        {
            TEColor eval = colorCurve->EvaluateNormalized(t);
            auto ev = eval.GetValue();
            cr = ev.r;
            cg = ev.g;
            cb = ev.b;
            ca = ev.a;
        }
        else
        {
            cr = cStart.r + (cEnd.r - cStart.r) * t;
            cg = cStart.g + (cEnd.g - cStart.g) * t;
            cb = cStart.b + (cEnd.b - cStart.b) * t;
            ca = cStart.a + (cEnd.a - cStart.a) * t;
        }
        if (alphaCurve)
            ca *= Clamp(alphaCurve->EvaluateNormalized(t), 0.0f, 1.0f);

        m_Pool.ColorR[i] = cr * m_Pool.ColorTintR[i];
        m_Pool.ColorG[i] = cg * m_Pool.ColorTintG[i];
        m_Pool.ColorB[i] = cb * m_Pool.ColorTintB[i];
        m_Pool.ColorA[i] = ca * m_Pool.ColorTintA[i];

        // FlipBook frame update
        if (m_Config.FlipBookMode == EParticleFlipBookMode::PlayOverLife)
        {
            float32 total = Max(1.0f, m_Config.FlipBookGrid.x * m_Config.FlipBookGrid.y);
            m_Pool.FlipBookFrame[i] = Clamp(t * total, 0.0f, total - 0.001f);
        }
        else if (m_Config.FlipBookMode == EParticleFlipBookMode::PlayByFPS)
        {
            m_Pool.FlipBookFrame[i] += m_Config.FlipBookFPS * dt;
        }

        ++i;
    }

    // 6. Drive multi-sub-emitters from emitted lifecycle events & tick custom event sub-emitters
    const bool hasAnySubs = !m_SpawnSubEmitters.IsEmpty() || !m_DeathSubEmitters.IsEmpty() ||
                            !m_CollisionSubEmitters.IsEmpty() || !m_CustomEventSubEmitters.IsEmpty();
    if (hasAnySubs)
    {
        auto fireSubEntry = [&](ParticleEmitter *sub, const ParticleSubEmitterEntry &entry, const ParticleEvent &evt)
        {
            if (!sub || entry.BurstCount <= 0)
                return;
            const float32 chance = Clamp(entry.SpawnChance, 0.0f, 1.0f);
            if (chance <= 0.0f || (chance < 1.0f && m_Rng.NextFloat01() > chance))
                return;
            const TEVector2 basePos = entry.bUseEmitterOrigin ? origin : evt.Position;
            const TEVector2 spawnPos = basePos + entry.PositionOffset;
            const TEVector2 inhVel = evt.Velocity * entry.VelocityInherit;
            sub->EmitBurst(entry.BurstCount, spawnPos, inhVel);
        };

        const auto &evts = m_Events.GetEvents();
        for (size_t e = 0; e < evts.Num(); ++e)
        {
            const ParticleEvent &evt = evts[e];
            if (evt.Type == EParticleEventType::OnSpawn)
            {
                for (size_t s = 0; s < m_SpawnSubEmitters.Num() && s < m_Config.SubEmittersOnSpawn.Num(); ++s)
                    fireSubEntry(m_SpawnSubEmitters[s].get(), m_Config.SubEmittersOnSpawn[s], evt);
            }
            else if (evt.Type == EParticleEventType::OnDeath)
            {
                for (size_t s = 0; s < m_DeathSubEmitters.Num() && s < m_Config.SubEmittersOnDeath.Num(); ++s)
                    fireSubEntry(m_DeathSubEmitters[s].get(), m_Config.SubEmittersOnDeath[s], evt);
            }
            else if (evt.Type == EParticleEventType::OnCollision)
            {
                for (size_t s = 0; s < m_CollisionSubEmitters.Num() && s < m_Config.SubEmittersOnCollision.Num(); ++s)
                    fireSubEntry(m_CollisionSubEmitters[s].get(), m_Config.SubEmittersOnCollision[s], evt);
            }
        }

        for (size_t s = 0; s < m_SpawnSubEmitters.Num(); ++s)
            if (m_SpawnSubEmitters[s])
                m_SpawnSubEmitters[s]->Tick(dt, origin, scenePhysics, emitterToWorldScale);
        for (size_t s = 0; s < m_DeathSubEmitters.Num(); ++s)
            if (m_DeathSubEmitters[s])
                m_DeathSubEmitters[s]->Tick(dt, origin, scenePhysics, emitterToWorldScale);
        for (size_t s = 0; s < m_CollisionSubEmitters.Num(); ++s)
            if (m_CollisionSubEmitters[s])
                m_CollisionSubEmitters[s]->Tick(dt, origin, scenePhysics, emitterToWorldScale);
        for (size_t s = 0; s < m_CustomEventSubEmitters.Num(); ++s)
            if (m_CustomEventSubEmitters[s])
                m_CustomEventSubEmitters[s]->Tick(dt, origin, scenePhysics, emitterToWorldScale);
    }
}

TEVector4 ParticleEmitter::ComputeParticleUV(const ParticleEmitterConfig &cfg, float32 flipBookFrame,
                                             float32 elapsedTime)
{
    int32 cols = Max(1, static_cast<int32>(cfg.FlipBookGrid.x));
    int32 rows = Max(1, static_cast<int32>(cfg.FlipBookGrid.y));
    int32 total = cols * rows;

    float32 u0 = cfg.UVMin.x;
    float32 v0 = cfg.UVMin.y;
    float32 u1 = cfg.UVMax.x;
    float32 v1 = cfg.UVMax.y;

    if (total > 1)
    {
        int32 frameIdx = static_cast<int32>(flipBookFrame) % total;
        if (frameIdx < 0)
            frameIdx += total;
        int32 col = frameIdx % cols;
        int32 row = frameIdx / cols;
        float32 cw = (u1 - u0) / static_cast<float32>(cols);
        float32 ch = (v1 - v0) / static_cast<float32>(rows);
        u0 += col * cw;
        v0 += row * ch;
        u1 = u0 + cw;
        v1 = v0 + ch;
    }

    if (cfg.UVPanSpeed.x != 0.0f || cfg.UVPanSpeed.y != 0.0f)
    {
        float32 du = cfg.UVPanSpeed.x * elapsedTime;
        float32 dv = cfg.UVPanSpeed.y * elapsedTime;
        if (total == 1)
        {
            du -= static_cast<float32>(static_cast<int32>(du));
            dv -= static_cast<float32>(static_cast<int32>(dv));
        }
        u0 += du;
        u1 += du;
        v0 += dv;
        v1 += dv;
    }

    // RenderBatcher::DrawInstancedQuads maps UVRect.y to quad bottom (y = -0.5) and UVRect.w to quad top (y = +0.5).
    // Swap v0/v1 so image top (v = 0) maps to quad top and image bottom (v = 1) maps to quad bottom.
    return TEVector4(u0, v1, u1, v0);
}

bool ParticleEmitter::SaveToFile(const TEString &path) const
{
    TEString out;
    out += "ParticleFX: " + m_Config.Name + "\n";
    out += "Space: " + TEString::FromInt(static_cast<int32>(m_Config.Space)) + "\n";
    out += "BlendMode: " + TEString::FromInt(static_cast<int32>(m_Config.BlendMode)) + "\n";
    out += "RenderMode: " + TEString::FromInt(static_cast<int32>(m_Config.RenderMode)) + "\n";
    out += "Shape: " + TEString::FromInt(static_cast<int32>(m_Config.Shape)) + "\n";
    out += "ShapeRadius: " + TEString::FromFloat(m_Config.ShapeRadius) + "\n";
    out += "ShapeInnerRadius: " + TEString::FromFloat(m_Config.ShapeInnerRadius) + "\n";
    out += "ShapeBoxExtents: " + TEString::FromFloat(m_Config.ShapeBoxExtents.x) + " " +
           TEString::FromFloat(m_Config.ShapeBoxExtents.y) + "\n";
    out += "ShapeLineLength: " + TEString::FromFloat(m_Config.ShapeLineLength) + "\n";
    out += "ConeAngleDeg: " + TEString::FromFloat(m_Config.ConeAngleDeg) + "\n";
    out += "Duration: " + TEString::FromFloat(m_Config.Duration) + "\n";
    out += "Looping: " + TEString(m_Config.bLooping ? "1" : "0") + "\n";
    out += "StartDelay: " + TEString::FromFloat(m_Config.StartDelay) + "\n";
    for (size_t i = 0; i < m_Config.BurstList.Num(); ++i)
    {
        const ParticleBurstEntry &b = m_Config.BurstList[i];
        out += "Burst: " + TEString::FromFloat(b.Time) + " " + TEString::FromInt(b.Count) + " " +
               TEString::FromInt(b.Cycles) + " " + TEString::FromFloat(b.Interval) + "\n";
    }
    out += "VortexStrength: " + TEString::FromFloat(m_Config.VortexStrength) + "\n";
    out += "VortexRadialPull: " + TEString::FromFloat(m_Config.VortexRadialPull) + "\n";
    out += "FunnelSlope: " + TEString::FromFloat(m_Config.FunnelSlope) + "\n";
    out += "FunnelBaseRadius: " + TEString::FromFloat(m_Config.FunnelBaseRadius) + "\n";
    out += "FunnelExponent: " + TEString::FromFloat(m_Config.FunnelExponent) + "\n";
    out += "CoherentHelix: " + TEString(m_Config.bCoherentHelix ? "1" : "0") + "\n";
    out += "ConeTaper: " + TEString::FromFloat(m_Config.ConeTaper) + "\n";
    out += "HorizontalDrag: " + TEString::FromFloat(m_Config.HorizontalDrag) + "\n";
    out += "InwardPull: " + TEString::FromFloat(m_Config.InwardPull) + "\n";
    out += "TurbulenceStrength: " + TEString::FromFloat(m_Config.TurbulenceStrength) + "\n";
    out += "TurbulenceFreq: " + TEString::FromFloat(m_Config.TurbulenceFreq) + "\n";
    out += "StreakLength: " + TEString::FromFloat(m_Config.StreakLength) + "\n";
    out += "AlignToVelocity: " + TEString(m_Config.bAlignToVelocity ? "1" : "0") + "\n";
    out += "StretchBySpeed: " + TEString::FromFloat(m_Config.StretchBySpeed) + "\n";
    out += "WarmupTime: " + TEString::FromFloat(m_Config.WarmupTime) + "\n";
    out += "TrailLength: " + TEString::FromInt(m_Config.TrailLength) + "\n";
    out += "TrailRecordInterval: " + TEString::FromFloat(m_Config.TrailRecordInterval) + "\n";
    if (!m_Config.TexturePath.IsEmpty())
        out += "TexturePath: " + m_Config.TexturePath + "\n";
    out += "UVPanSpeed: " + TEString::FromFloat(m_Config.UVPanSpeed.x) + " " +
           TEString::FromFloat(m_Config.UVPanSpeed.y) + "\n";
    out += "FlipBookGrid: " + TEString::FromFloat(m_Config.FlipBookGrid.x) + " " +
           TEString::FromFloat(m_Config.FlipBookGrid.y) + "\n";
    out += "FlipBookMode: " + TEString::FromInt(static_cast<int32>(m_Config.FlipBookMode)) + "\n";
    out += "FlipBookFPS: " + TEString::FromFloat(m_Config.FlipBookFPS) + "\n";
    out += "MaxParticles: " + TEString::FromInt(static_cast<int32>(m_Config.MaxParticles)) + "\n";
    out += "SpawnRate: " + TEString::FromFloat(m_Config.SpawnRate) + "\n";
    out += "LifetimeMin: " + TEString::FromFloat(m_Config.LifetimeMin) + "\n";
    out += "LifetimeMax: " + TEString::FromFloat(m_Config.LifetimeMax) + "\n";
    out += "SizeStart: " + TEString::FromFloat(m_Config.SizeStart) + "\n";
    out += "SizeEnd: " + TEString::FromFloat(m_Config.SizeEnd) + "\n";
    out += "SizeRandom: " + TEString::FromFloat(m_Config.SizeRandomMin) + " " +
           TEString::FromFloat(m_Config.SizeRandomMax) + "\n";
    out += "SpeedScale: " + TEString::FromFloat(m_Config.SpeedScaleMin) + " " +
           TEString::FromFloat(m_Config.SpeedScaleMax) + "\n";
    out += "RotationStartDeg: " + TEString::FromFloat(m_Config.RotationStartMinDeg) + " " +
           TEString::FromFloat(m_Config.RotationStartMaxDeg) + "\n";
    out += "AngularVelocityDeg: " + TEString::FromFloat(m_Config.AngularVelocityMinDeg) + " " +
           TEString::FromFloat(m_Config.AngularVelocityMaxDeg) + "\n";
    out += "ColorVariation: " + TEString::FromFloat(m_Config.ColorVariation) + "\n";
    out += "Gravity: " + TEString::FromFloat(m_Config.Gravity.x) + " " + TEString::FromFloat(m_Config.Gravity.y) + "\n";
    out += "InitialVelocity: " + TEString::FromFloat(m_Config.InitialVelocity.x) + " " +
           TEString::FromFloat(m_Config.InitialVelocity.y) + "\n";
    out += "VelocitySpread: " + TEString::FromFloat(m_Config.VelocitySpread) + "\n";
    out += "Drag: " + TEString::FromFloat(m_Config.Drag) + "\n";
    auto cs = m_Config.ColorStart.GetValue();
    auto ce = m_Config.ColorEnd.GetValue();
    out += "ColorStart: " + TEString::FromFloat(cs.r) + " " + TEString::FromFloat(cs.g) + " " +
           TEString::FromFloat(cs.b) + " " + TEString::FromFloat(cs.a) + "\n";
    out += "ColorEnd: " + TEString::FromFloat(ce.r) + " " + TEString::FromFloat(ce.g) + " " +
           TEString::FromFloat(ce.b) + " " + TEString::FromFloat(ce.a) + "\n";
    if (!m_Config.SizeCurvePath.IsEmpty())
        out += "SizeCurvePath: " + m_Config.SizeCurvePath + "\n";
    out += SerializeCurveFloatKeys("SizeKey", m_Config.SizeOverLife);
    if (!m_Config.AlphaCurvePath.IsEmpty())
        out += "AlphaCurvePath: " + m_Config.AlphaCurvePath + "\n";
    out += SerializeCurveFloatKeys("AlphaKey", m_Config.AlphaOverLife);
    if (!m_Config.DragCurvePath.IsEmpty())
        out += "DragCurvePath: " + m_Config.DragCurvePath + "\n";
    out += SerializeCurveFloatKeys("DragKey", m_Config.DragOverLife);
    if (!m_Config.ColorCurvePath.IsEmpty())
        out += "ColorCurvePath: " + m_Config.ColorCurvePath + "\n";
    out += SerializeCurveColorKeys("ColorKey", m_Config.ColorOverLife);
    for (size_t i = 0; i < m_Config.Attractors.Num(); ++i)
    {
        const ParticleForcePoint &fp = m_Config.Attractors[i];
        out += "Attractor: " + TEString::FromFloat(fp.Position.x) + " " + TEString::FromFloat(fp.Position.y) + " " +
               TEString::FromFloat(fp.Strength) + " " + TEString::FromFloat(fp.Radius) + " " +
               TEString::FromFloat(fp.Falloff) + "\n";
    }
    out += "PhysicsMode: " + TEString::FromInt(static_cast<int32>(m_Config.PhysicsMode)) + "\n";
    out += "EnableCollision: " + TEString(m_Config.EnableCollision ? "1" : "0") + "\n";
    out += "CollisionFloorY: " + TEString::FromFloat(m_Config.CollisionFloorY) + "\n";
    out += "Restitution: " + TEString::FromFloat(m_Config.Restitution) + "\n";
    out += "ParticleCollisionRadius: " + TEString::FromFloat(m_Config.ParticleCollisionRadius) + "\n";
    out += "ParticleMass: " + TEString::FromFloat(m_Config.ParticleMass) + "\n";
    out += "ParticleFriction: " + TEString::FromFloat(m_Config.ParticleFriction) + "\n";
    out += "EmitCollisionEvents: " + TEString(m_Config.EmitCollisionEvents ? "1" : "0") + "\n";
    for (size_t i = 0; i < m_Config.ModulePaths.Num(); ++i)
        out += "Module: " + m_Config.ModulePaths[i] + "\n";
    if (!m_Config.ParamCollectionPath.IsEmpty())
        out += "ParamCollection: " + m_Config.ParamCollectionPath + "\n";
    auto serializeSubEntry = [](const char *key, const ParticleSubEmitterEntry &se) -> TEString
    {
        return TEString(key) + ": " + se.Path + " " + TEString::FromInt(se.BurstCount) + " " +
               TEString::FromFloat(se.SpawnChance) + " " + TEString::FromFloat(se.VelocityInherit) + " " +
               TEString::FromFloat(se.PositionOffset.x) + " " + TEString::FromFloat(se.PositionOffset.y) + " " +
               (se.bUseEmitterOrigin ? "1" : "0") + "\n";
    };
    for (size_t i = 0; i < m_Config.SubEmittersOnSpawn.Num(); ++i)
    {
        if (!m_Config.SubEmittersOnSpawn[i].Path.IsEmpty())
            out += serializeSubEntry("SubEmitterOnSpawn", m_Config.SubEmittersOnSpawn[i]);
    }
    for (size_t i = 0; i < m_Config.SubEmittersOnDeath.Num(); ++i)
    {
        if (!m_Config.SubEmittersOnDeath[i].Path.IsEmpty())
            out += serializeSubEntry("SubEmitterOnDeathEntry", m_Config.SubEmittersOnDeath[i]);
    }
    for (size_t i = 0; i < m_Config.SubEmittersOnCollision.Num(); ++i)
    {
        if (!m_Config.SubEmittersOnCollision[i].Path.IsEmpty())
            out += serializeSubEntry("SubEmitterOnCollisionEntry", m_Config.SubEmittersOnCollision[i]);
    }
    for (size_t i = 0; i < m_Config.CustomEvents.Num(); ++i)
    {
        const ParticleCustomEventEntry &ev = m_Config.CustomEvents[i];
        out += "CustomEvent: " + ev.EventName + "|" + ev.SubEmitterPath + "|" + TEString::FromInt(ev.BurstCount) +
               "|" + (ev.bUseEventPosition ? "1" : "0") + "\n";
    }
    if (!m_Config.SubEmitterOnDeathPath.IsEmpty())
    {
        out += "SubEmitterOnDeath: " + m_Config.SubEmitterOnDeathPath + "\n";
        out += "SubEmitterOnDeathBurst: " + TEString::FromInt(m_Config.SubEmitterOnDeathBurst) + "\n";
    }
    if (!m_Config.SubEmitterOnCollisionPath.IsEmpty())
    {
        out += "SubEmitterOnCollision: " + m_Config.SubEmitterOnCollisionPath + "\n";
        out += "SubEmitterOnCollisionBurst: " + TEString::FromInt(m_Config.SubEmitterOnCollisionBurst) + "\n";
    }
    if (!m_Config.TScriptSource.IsEmpty())
    {
        out += "---TSCRIPT---\n";
        out += m_Config.TScriptSource;
        if (!m_Config.TScriptSource.EndsWith("\n"))
            out += "\n";
    }
    return TEFileSystem::WriteAllText(path, out);
}

bool ParticleEmitter::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;

    ScopedLoadPathGuard loadGuard(path);

    int32 sepIdx = -1;
    for (int32 k = static_cast<int32>(path.Length()) - 1; k >= 0; --k)
    {
        if (path[static_cast<size_t>(k)] == '/' || path[static_cast<size_t>(k)] == '\\')
        {
            sepIdx = k;
            break;
        }
    }
    m_SourceDir = sepIdx > 0 ? path.Left(static_cast<size_t>(sepIdx)) : TEString();
    m_Config.ModulePaths.Clear();
    m_Config.BurstList.Clear();
    m_Config.Attractors.Clear();
    m_Config.SizeOverLife.Clear();
    m_Config.AlphaOverLife.Clear();
    m_Config.DragOverLife.Clear();
    m_Config.ColorOverLife.Clear();
    m_Config.SizeCurvePath = "";
    m_Config.AlphaCurvePath = "";
    m_Config.DragCurvePath = "";
    m_Config.ColorCurvePath = "";
    m_Config.TexturePath = "";
    m_Config.ParamCollectionPath = "";
    m_Config.SubEmittersOnSpawn.Clear();
    m_Config.SubEmittersOnDeath.Clear();
    m_Config.SubEmittersOnCollision.Clear();
    m_Config.CustomEvents.Clear();
    m_Config.SubEmitterOnDeathPath = "";
    m_Config.SubEmitterOnCollisionPath = "";

    bool inScript = false;
    TEString scriptBuf;
    TEString legacyDeathPath;
    int32 legacyDeathBurst = 1;
    TEString legacyColPath;
    int32 legacyColBurst = 2;

    TEFileSystem::ForEachLine(
        path,
        [&](const TEString &raw) -> bool
        {
            if (inScript)
            {
                scriptBuf += raw + "\n";
                return true;
            }
            TEString line = raw.Trim();
            if (line.IsEmpty())
                return true;
            if (line == "---TSCRIPT---")
            {
                inScript = true;
                return true;
            }
            if (line.StartsWith("ParticleFX: "))
                m_Config.Name = line.Substr(12).Trim();
            else if (line.StartsWith("Space: "))
                m_Config.Space = static_cast<EParticleSpace>(line.Substr(7).Trim().ToInt64());
            else if (line.StartsWith("BlendMode: "))
            {
                TEString bm = line.Substr(11).Trim();
                if (bm == "Alpha")
                    m_Config.BlendMode = EParticleBlendMode::Alpha;
                else if (bm == "Additive")
                    m_Config.BlendMode = EParticleBlendMode::Additive;
                else if (bm == "Multiply")
                    m_Config.BlendMode = EParticleBlendMode::Multiply;
                else if (bm == "Premultiplied")
                    m_Config.BlendMode = EParticleBlendMode::Premultiplied;
                else
                    m_Config.BlendMode = static_cast<EParticleBlendMode>(bm.ToInt64());
            }
            else if (line.StartsWith("RenderMode: "))
            {
                TEString rm = line.Substr(12).Trim();
                if (rm == "GlowCircle")
                    m_Config.RenderMode = EParticleRenderMode::GlowCircle;
                else if (rm == "Streak")
                    m_Config.RenderMode = EParticleRenderMode::Streak;
                else if (rm == "Ribbon")
                    m_Config.RenderMode = EParticleRenderMode::Ribbon;
                else if (rm == "TexturedQuad")
                    m_Config.RenderMode = EParticleRenderMode::TexturedQuad;
                else
                    m_Config.RenderMode = static_cast<EParticleRenderMode>(rm.ToInt64());
            }
            else if (line.StartsWith("Shape: "))
                m_Config.Shape = static_cast<EParticleShape>(line.Substr(7).Trim().ToInt64());
            else if (line.StartsWith("ShapeRadius: "))
                m_Config.ShapeRadius = line.Substr(13).Trim().ToFloat();
            else if (line.StartsWith("ShapeInnerRadius: "))
                m_Config.ShapeInnerRadius = line.Substr(18).Trim().ToFloat();
            else if (line.StartsWith("ShapeBoxExtents: "))
            {
                auto v = line.Substr(17).Trim().Split(' ');
                if (v.Num() >= 2)
                    m_Config.ShapeBoxExtents = TEVector2(v[0].ToFloat(), v[1].ToFloat());
            }
            else if (line.StartsWith("ShapeLineLength: "))
                m_Config.ShapeLineLength = line.Substr(17).Trim().ToFloat();
            else if (line.StartsWith("ConeAngleDeg: "))
                m_Config.ConeAngleDeg = line.Substr(14).Trim().ToFloat();
            else if (line.StartsWith("Duration: "))
                m_Config.Duration = line.Substr(10).Trim().ToFloat();
            else if (line.StartsWith("Looping: "))
                m_Config.bLooping = (line.Substr(9).Trim().ToInt64() != 0);
            else if (line.StartsWith("StartDelay: "))
                m_Config.StartDelay = line.Substr(12).Trim().ToFloat();
            else if (line.StartsWith("Burst: "))
            {
                auto v = line.Substr(7).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    ParticleBurstEntry b;
                    b.Time = v[0].ToFloat();
                    b.Count = static_cast<int32>(v[1].ToInt64());
                    if (v.Num() >= 3)
                        b.Cycles = static_cast<int32>(v[2].ToInt64());
                    if (v.Num() >= 4)
                        b.Interval = v[3].ToFloat();
                    m_Config.BurstList.Add(b);
                }
            }
            else if (line.StartsWith("VortexStrength: "))
                m_Config.VortexStrength = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("VortexRadialPull: "))
                m_Config.VortexRadialPull = line.Substr(18).Trim().ToFloat();
            else if (line.StartsWith("FunnelSlope: "))
                m_Config.FunnelSlope = line.Substr(13).Trim().ToFloat();
            else if (line.StartsWith("FunnelBaseRadius: "))
                m_Config.FunnelBaseRadius = line.Substr(18).Trim().ToFloat();
            else if (line.StartsWith("FunnelExponent: "))
                m_Config.FunnelExponent = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("CoherentHelix: "))
                m_Config.bCoherentHelix = (line.Substr(15).Trim().ToInt64() != 0);
            else if (line.StartsWith("ConeTaper: "))
                m_Config.ConeTaper = line.Substr(11).Trim().ToFloat();
            else if (line.StartsWith("HorizontalDrag: "))
                m_Config.HorizontalDrag = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("InwardPull: "))
                m_Config.InwardPull = line.Substr(12).Trim().ToFloat();
            else if (line.StartsWith("TurbulenceStrength: "))
                m_Config.TurbulenceStrength = line.Substr(20).Trim().ToFloat();
            else if (line.StartsWith("TurbulenceFreq: "))
                m_Config.TurbulenceFreq = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("StreakLength: "))
                m_Config.StreakLength = line.Substr(14).Trim().ToFloat();
            else if (line.StartsWith("AlignToVelocity: "))
                m_Config.bAlignToVelocity = (line.Substr(17).Trim().ToInt64() != 0);
            else if (line.StartsWith("StretchBySpeed: "))
                m_Config.StretchBySpeed = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("WarmupTime: "))
                m_Config.WarmupTime = line.Substr(12).Trim().ToFloat();
            else if (line.StartsWith("TrailLength: "))
                m_Config.TrailLength = static_cast<int32>(line.Substr(13).Trim().ToInt64());
            else if (line.StartsWith("TrailRecordInterval: "))
                m_Config.TrailRecordInterval = line.Substr(21).Trim().ToFloat();
            else if (line.StartsWith("TexturePath: "))
                m_Config.TexturePath = line.Substr(13).Trim();
            else if (line.StartsWith("UVPanSpeed: "))
            {
                auto v = line.Substr(12).Trim().Split(' ');
                if (v.Num() >= 2)
                    m_Config.UVPanSpeed = TEVector2(v[0].ToFloat(), v[1].ToFloat());
            }
            else if (line.StartsWith("FlipBookGrid: "))
            {
                auto v = line.Substr(14).Trim().Split(' ');
                if (v.Num() >= 2)
                    m_Config.FlipBookGrid = TEVector2(v[0].ToFloat(), v[1].ToFloat());
            }
            else if (line.StartsWith("FlipBookMode: "))
                m_Config.FlipBookMode = static_cast<EParticleFlipBookMode>(line.Substr(14).Trim().ToInt64());
            else if (line.StartsWith("FlipBookFPS: "))
                m_Config.FlipBookFPS = line.Substr(13).Trim().ToFloat();
            else if (line.StartsWith("MaxParticles: "))
                m_Config.MaxParticles = static_cast<uint32>(line.Substr(14).Trim().ToInt64());
            else if (line.StartsWith("SpawnRate: "))
                m_Config.SpawnRate = line.Substr(11).Trim().ToFloat();
            else if (line.StartsWith("LifetimeMin: "))
                m_Config.LifetimeMin = line.Substr(13).Trim().ToFloat();
            else if (line.StartsWith("LifetimeMax: "))
                m_Config.LifetimeMax = line.Substr(13).Trim().ToFloat();
            else if (line.StartsWith("SizeStart: "))
                m_Config.SizeStart = line.Substr(11).Trim().ToFloat();
            else if (line.StartsWith("SizeEnd: "))
                m_Config.SizeEnd = line.Substr(9).Trim().ToFloat();
            else if (line.StartsWith("SizeRandom: "))
            {
                auto v = line.Substr(12).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    m_Config.SizeRandomMin = v[0].ToFloat();
                    m_Config.SizeRandomMax = v[1].ToFloat();
                }
            }
            else if (line.StartsWith("SpeedScale: "))
            {
                auto v = line.Substr(12).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    m_Config.SpeedScaleMin = v[0].ToFloat();
                    m_Config.SpeedScaleMax = v[1].ToFloat();
                }
            }
            else if (line.StartsWith("RotationStartDeg: "))
            {
                auto v = line.Substr(18).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    m_Config.RotationStartMinDeg = v[0].ToFloat();
                    m_Config.RotationStartMaxDeg = v[1].ToFloat();
                }
            }
            else if (line.StartsWith("AngularVelocityDeg: "))
            {
                auto v = line.Substr(20).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    m_Config.AngularVelocityMinDeg = v[0].ToFloat();
                    m_Config.AngularVelocityMaxDeg = v[1].ToFloat();
                }
            }
            else if (line.StartsWith("ColorVariation: "))
                m_Config.ColorVariation = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("VelocitySpread: "))
                m_Config.VelocitySpread = line.Substr(16).Trim().ToFloat();
            else if (line.StartsWith("Drag: "))
                m_Config.Drag = line.Substr(6).Trim().ToFloat();
            else if (line.StartsWith("ColorStart: "))
            {
                auto v = line.Substr(12).Trim().Split(' ');
                if (v.Num() >= 4)
                    m_Config.ColorStart = TEColor(v[0].ToFloat(), v[1].ToFloat(), v[2].ToFloat(), v[3].ToFloat());
            }
            else if (line.StartsWith("ColorEnd: "))
            {
                auto v = line.Substr(10).Trim().Split(' ');
                if (v.Num() >= 4)
                    m_Config.ColorEnd = TEColor(v[0].ToFloat(), v[1].ToFloat(), v[2].ToFloat(), v[3].ToFloat());
            }
            else if (line.StartsWith("SizeCurvePath: "))
                m_Config.SizeCurvePath = line.Substr(15).Trim();
            else if (line.StartsWith("SizeKey: "))
            {
                auto v = line.Substr(9).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    ECurveInterpMode m =
                        (v.Num() >= 3) ? static_cast<ECurveInterpMode>(v[2].ToInt64()) : ECurveInterpMode::Linear;
                    m_Config.SizeOverLife.AddKey(v[0].ToFloat(), v[1].ToFloat(), m);
                }
            }
            else if (line.StartsWith("AlphaCurvePath: "))
                m_Config.AlphaCurvePath = line.Substr(16).Trim();
            else if (line.StartsWith("AlphaKey: "))
            {
                auto v = line.Substr(10).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    ECurveInterpMode m =
                        (v.Num() >= 3) ? static_cast<ECurveInterpMode>(v[2].ToInt64()) : ECurveInterpMode::Linear;
                    m_Config.AlphaOverLife.AddKey(v[0].ToFloat(), v[1].ToFloat(), m);
                }
            }
            else if (line.StartsWith("DragCurvePath: "))
                m_Config.DragCurvePath = line.Substr(15).Trim();
            else if (line.StartsWith("DragKey: "))
            {
                auto v = line.Substr(9).Trim().Split(' ');
                if (v.Num() >= 2)
                {
                    ECurveInterpMode m =
                        (v.Num() >= 3) ? static_cast<ECurveInterpMode>(v[2].ToInt64()) : ECurveInterpMode::Linear;
                    m_Config.DragOverLife.AddKey(v[0].ToFloat(), v[1].ToFloat(), m);
                }
            }
            else if (line.StartsWith("ColorCurvePath: "))
                m_Config.ColorCurvePath = line.Substr(16).Trim();
            else if (line.StartsWith("ColorKey: "))
            {
                auto v = line.Substr(10).Trim().Split(' ');
                if (v.Num() >= 5)
                    m_Config.ColorOverLife.AddKey(
                        v[0].ToFloat(), TEColor(v[1].ToFloat(), v[2].ToFloat(), v[3].ToFloat(), v[4].ToFloat()));
            }
            else if (line.StartsWith("Attractor: "))
            {
                auto v = line.Substr(11).Trim().Split(' ');
                if (v.Num() >= 4)
                {
                    ParticleForcePoint fp;
                    fp.Position = TEVector2(v[0].ToFloat(), v[1].ToFloat());
                    fp.Strength = v[2].ToFloat();
                    fp.Radius = v[3].ToFloat();
                    if (v.Num() >= 5)
                        fp.Falloff = v[4].ToFloat();
                    m_Config.Attractors.Add(fp);
                }
            }
            else if (line.StartsWith("PhysicsMode: "))
                m_Config.PhysicsMode = static_cast<EParticlePhysicsMode>(line.Substr(13).Trim().ToInt64());
            else if (line.StartsWith("EnableCollision: "))
                m_Config.EnableCollision = (line.Substr(17).Trim().ToInt64() != 0);
            else if (line.StartsWith("CollisionFloorY: "))
                m_Config.CollisionFloorY = line.Substr(17).Trim().ToFloat();
            else if (line.StartsWith("Restitution: "))
                m_Config.Restitution = line.Substr(13).Trim().ToFloat();
            else if (line.StartsWith("ParticleCollisionRadius: "))
                m_Config.ParticleCollisionRadius = line.Substr(25).Trim().ToFloat();
            else if (line.StartsWith("ParticleMass: "))
                m_Config.ParticleMass = line.Substr(14).Trim().ToFloat();
            else if (line.StartsWith("ParticleFriction: "))
                m_Config.ParticleFriction = line.Substr(18).Trim().ToFloat();
            else if (line.StartsWith("EmitCollisionEvents: "))
                m_Config.EmitCollisionEvents = (line.Substr(21).Trim().ToInt64() != 0);
            else if (line.StartsWith("Module: "))
                m_Config.ModulePaths.Add(line.Substr(8).Trim());
            else if (line.StartsWith("ParamCollection: "))
                m_Config.ParamCollectionPath = line.Substr(17).Trim();
            else if (line.StartsWith("SubEmitterOnSpawn: "))
            {
                auto v = line.Substr(19).Trim().Split(' ');
                if (v.Num() >= 1)
                {
                    ParticleSubEmitterEntry se;
                    se.Path = v[0];
                    se.BurstCount = v.Num() >= 2 ? static_cast<int32>(v[1].ToInt64()) : 1;
                    se.SpawnChance = v.Num() >= 3 ? v[2].ToFloat() : 1.0f;
                    se.VelocityInherit = v.Num() >= 4 ? v[3].ToFloat() : 0.0f;
                    if (v.Num() >= 6)
                        se.PositionOffset = TEVector2(v[4].ToFloat(), v[5].ToFloat());
                    if (v.Num() >= 7)
                        se.bUseEmitterOrigin = (v[6].ToInt64() != 0);
                    m_Config.SubEmittersOnSpawn.Add(se);
                }
            }
            else if (line.StartsWith("SubEmitterOnDeathEntry: "))
            {
                auto v = line.Substr(24).Trim().Split(' ');
                if (v.Num() >= 1)
                {
                    ParticleSubEmitterEntry se;
                    se.Path = v[0];
                    se.BurstCount = v.Num() >= 2 ? static_cast<int32>(v[1].ToInt64()) : 1;
                    se.SpawnChance = v.Num() >= 3 ? v[2].ToFloat() : 1.0f;
                    se.VelocityInherit = v.Num() >= 4 ? v[3].ToFloat() : 0.0f;
                    if (v.Num() >= 6)
                        se.PositionOffset = TEVector2(v[4].ToFloat(), v[5].ToFloat());
                    if (v.Num() >= 7)
                        se.bUseEmitterOrigin = (v[6].ToInt64() != 0);
                    m_Config.SubEmittersOnDeath.Add(se);
                }
            }
            else if (line.StartsWith("SubEmitterOnCollisionEntry: "))
            {
                auto v = line.Substr(28).Trim().Split(' ');
                if (v.Num() >= 1)
                {
                    ParticleSubEmitterEntry se;
                    se.Path = v[0];
                    se.BurstCount = v.Num() >= 2 ? static_cast<int32>(v[1].ToInt64()) : 2;
                    se.SpawnChance = v.Num() >= 3 ? v[2].ToFloat() : 1.0f;
                    se.VelocityInherit = v.Num() >= 4 ? v[3].ToFloat() : 0.0f;
                    if (v.Num() >= 6)
                        se.PositionOffset = TEVector2(v[4].ToFloat(), v[5].ToFloat());
                    if (v.Num() >= 7)
                        se.bUseEmitterOrigin = (v[6].ToInt64() != 0);
                    m_Config.SubEmittersOnCollision.Add(se);
                }
            }
            else if (line.StartsWith("CustomEvent: "))
            {
                auto v = line.Substr(13).Trim().Split('|');
                if (v.Num() >= 1)
                {
                    ParticleCustomEventEntry ev;
                    ev.EventName = v[0].Trim();
                    if (v.Num() >= 2)
                        ev.SubEmitterPath = v[1].Trim();
                    if (v.Num() >= 3)
                        ev.BurstCount = static_cast<int32>(v[2].Trim().ToInt64());
                    if (v.Num() >= 4)
                        ev.bUseEventPosition = (v[3].Trim().ToInt64() != 0);
                    m_Config.CustomEvents.Add(ev);
                }
            }
            else if (line.StartsWith("SubEmitterOnDeath: "))
                legacyDeathPath = line.Substr(19).Trim();
            else if (line.StartsWith("SubEmitterOnDeathBurst: "))
                legacyDeathBurst = static_cast<int32>(line.Substr(24).Trim().ToInt64());
            else if (line.StartsWith("SubEmitterOnCollision: "))
                legacyColPath = line.Substr(23).Trim();
            else if (line.StartsWith("SubEmitterOnCollisionBurst: "))
                legacyColBurst = static_cast<int32>(line.Substr(28).Trim().ToInt64());
            else if (line.StartsWith("Gravity: "))
            {
                auto v = line.Substr(9).Trim().Split(' ');
                if (v.Num() >= 2)
                    m_Config.Gravity = TEVector2(v[0].ToFloat(), v[1].ToFloat());
            }
            else if (line.StartsWith("InitialVelocity: "))
            {
                auto v = line.Substr(17).Trim().Split(' ');
                if (v.Num() >= 2)
                    m_Config.InitialVelocity = TEVector2(v[0].ToFloat(), v[1].ToFloat());
            }
            return true;
        });

    if (m_Config.SubEmittersOnDeath.IsEmpty() && !legacyDeathPath.IsEmpty())
        m_Config.SubEmittersOnDeath.Add({legacyDeathPath, legacyDeathBurst});
    if (m_Config.SubEmittersOnCollision.IsEmpty() && !legacyColPath.IsEmpty())
        m_Config.SubEmittersOnCollision.Add({legacyColPath, legacyColBurst});
    SyncLegacySubEmitterFields();

    m_Config.TScriptSource = scriptBuf;
    if (!scriptBuf.IsEmpty())
    {
        auto parseColorParam = [&](const TEString &key, TEColor &outColor)
        {
            TEString needle = TEString("SetParam(\"") + key + "\", \"";
            int start = scriptBuf.Find(needle);
            if (start < 0)
                return;
            int valStart = start + static_cast<int>(needle.Length());
            int valEnd = scriptBuf.Find("\"", valStart);
            if (valEnd <= valStart)
                return;
            auto parts = scriptBuf.Mid(static_cast<size_t>(valStart), static_cast<size_t>(valEnd - valStart))
                             .Trim()
                             .Split(' ');
            if (parts.Num() >= 4)
            {
                outColor = TEColor(parts[0].ToFloat(), parts[1].ToFloat(), parts[2].ToFloat(), parts[3].ToFloat());
            }
        };
        parseColorParam("ColorStart", m_Config.ColorStart);
        parseColorParam("ColorEnd", m_Config.ColorEnd);
    }
    Configure(m_Config);
    ReloadDependencies();
    CompileScripts();
    return true;
}

void ParticleEmitter::SetGlobalQualityTier(EParticleQualityTier tier)
{
    s_GlobalScalability = ParticleScalabilityProfile::ForTier(tier);
}

EParticleQualityTier ParticleEmitter::GetGlobalQualityTier() { return s_GlobalScalability.Tier; }

const ParticleScalabilityProfile &ParticleEmitter::GetGlobalScalability() { return s_GlobalScalability; }
