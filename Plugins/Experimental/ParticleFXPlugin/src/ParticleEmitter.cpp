#include "PreRequisites.h"
#include "ParticleEmitter.hpp"
#include "TScriptAsset.hpp"
#include "TScriptInstance.hpp"
#include "Utils/TEFileSystem.hpp"

ParticleScalabilityProfile ParticleEmitter::s_GlobalScalability =
    ParticleScalabilityProfile::ForTier(EParticleQualityTier::High);

ParticleEmitter::ParticleEmitter()
{
    m_Pool.Reserve(m_Config.MaxParticles);
    m_Events.Reserve(256);
}

ParticleEmitter::ParticleEmitter(const ParticleEmitterConfig &cfg) : m_Config(cfg)
{
    uint32 cap = cfg.MaxParticles < s_GlobalScalability.MaxParticlesPerEmitter
                     ? cfg.MaxParticles
                     : s_GlobalScalability.MaxParticlesPerEmitter;
    m_Pool.Reserve(cap);
    m_Events.Reserve(256);
}

void ParticleEmitter::Configure(const ParticleEmitterConfig &cfg)
{
    m_Config = cfg;
    uint32 cap = cfg.MaxParticles < s_GlobalScalability.MaxParticlesPerEmitter
                     ? cfg.MaxParticles
                     : s_GlobalScalability.MaxParticlesPerEmitter;
    m_Pool.Reserve(cap);
}

void ParticleEmitter::Reset()
{
    m_Pool.Clear();
    m_Events.Clear();
    m_SpawnAccum = 0.0f;
    if (m_DeathSubEmitter)
        m_DeathSubEmitter->Reset();
    if (m_CollisionSubEmitter)
        m_CollisionSubEmitter->Reset();
    CompileScripts();
}

static TEString StripTrailingEditorSections(const TEString &src)
{
    TEString clean = src;
    int32 varsSep = clean.Find("---VARIABLES---");
    if (varsSep != -1)
        clean = clean.Left(static_cast<size_t>(varsSep));
    int32 layoutSep = clean.Find("---GRAPH_LAYOUT---");
    if (layoutSep != -1)
        clean = clean.Left(static_cast<size_t>(layoutSep));
    return clean.Trim();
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
    for (const auto &kv : m_ParamCollection.GetFloatParams())
        inst.SetPropertyValue(kv.first, TScriptValue(static_cast<double>(kv.second)));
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
}

TEString ParticleEmitter::ResolveAssetPath(const TEString &relOrAbs) const
{
    if (relOrAbs.IsEmpty() || TEFileSystem::Exists(relOrAbs))
        return relOrAbs;
    if (!m_SourceDir.IsEmpty())
    {
        TEString candidate = m_SourceDir + "/" + relOrAbs;
        if (TEFileSystem::Exists(candidate))
            return candidate;
    }
    return relOrAbs;
}

void ParticleEmitter::ReloadDependencies()
{
    m_ParamCollection.Clear();
    if (!m_Config.ParamCollectionPath.IsEmpty())
    {
        TEString resolved = ResolveAssetPath(m_Config.ParamCollectionPath);
        if (TEFileSystem::Exists(resolved))
            m_ParamCollection.LoadFromFile(resolved);
    }

    auto loadSubEmitter = [&](const TEString &path, TERef<ParticleEmitter> &outSub)
    {
        outSub.Reset();
        if (path.IsEmpty())
            return;
        TEString resolved = ResolveAssetPath(path);
        if (!TEFileSystem::Exists(resolved))
            return;
        if (resolved.GetStem() == m_Config.Name)
            return;
        auto sub = CreateRef<ParticleEmitter>();
        if (sub->LoadFromFile(resolved))
            outSub = TEMove(sub);
    };

    loadSubEmitter(m_Config.SubEmitterOnDeathPath, m_DeathSubEmitter);
    loadSubEmitter(m_Config.SubEmitterOnCollisionPath, m_CollisionSubEmitter);
}

void ParticleEmitter::CompileScripts()
{
    m_ScriptInstance.Reset();
    m_ModuleInstances.Clear();

    TEString cleanMain = StripTrailingEditorSections(m_Config.TScriptSource);
    if (!cleanMain.IsEmpty())
    {
        TScriptAsset asset(cleanMain);
        if (asset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->Interpreter.LoadProgram(asset.CachedAST);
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
        TEString modSrc = StripTrailingEditorSections(content.Mid(static_cast<size_t>(sep + 13)));
        if (modSrc.IsEmpty())
            continue;
        TScriptAsset modAsset(modSrc);
        if (modAsset.ASTValid)
        {
            auto inst = CreateRef<TScriptInstance>();
            inst->Interpreter.LoadProgram(modAsset.CachedAST);
            SyncConfigToScript(*inst);
            inst->DispatchReady();
            SyncScriptToConfig(*inst);
            m_ModuleInstances.Add(TEMove(inst));
        }
    }
}

void ParticleEmitter::SpawnParticleAt(const TEVector2 &origin)
{
    int32 idx = m_Pool.SpawnOne();
    if (idx < 0)
        return;

    uint32 i = static_cast<uint32>(idx);
    m_Pool.PosX[i] = origin.x;
    m_Pool.PosY[i] = origin.y;

    float32 spreadX = m_Rng.Range(-m_Config.VelocitySpread, m_Config.VelocitySpread);
    float32 spreadY = m_Rng.Range(-m_Config.VelocitySpread * 0.5f, m_Config.VelocitySpread * 0.5f);
    m_Pool.VelX[i] = m_Config.InitialVelocity.x + spreadX;
    m_Pool.VelY[i] = m_Config.InitialVelocity.y + spreadY;

    m_Pool.Age[i] = 0.0f;
    m_Pool.MaxAge[i] = m_Rng.Range(m_Config.LifetimeMin, m_Config.LifetimeMax);
    if (m_Pool.MaxAge[i] < 0.05f)
        m_Pool.MaxAge[i] = 0.05f;

    m_Pool.Size[i] = m_Config.SizeStart;
    auto c = m_Config.ColorStart.GetValue();
    m_Pool.ColorR[i] = c.r;
    m_Pool.ColorG[i] = c.g;
    m_Pool.ColorB[i] = c.b;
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
}

void ParticleEmitter::EmitBurst(int32 count, const TEVector2 &origin)
{
    for (int32 i = 0; i < count; ++i)
        SpawnParticleAt(origin);
}

void ParticleEmitter::Tick(float32 dt, const TEVector2 &origin)
{
    if (dt <= 0.0f)
        return;

    m_Events.Clear();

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

    // 1. Spawn new particles respecting global scalability multiplier
    float32 effectiveRate = m_Config.SpawnRate * s_GlobalScalability.SpawnRateMultiplier;
    m_SpawnAccum += effectiveRate * dt;
    int32 toSpawn = static_cast<int32>(m_SpawnAccum);
    if (toSpawn > 0)
    {
        m_SpawnAccum -= static_cast<float32>(toSpawn);
        for (int32 s = 0; s < toSpawn; ++s)
            SpawnParticleAt(origin);
    }

    // 2. DOD SoA Update Loop (zero heap allocations)
    auto cStart = m_Config.ColorStart.GetValue();
    auto cEnd = m_Config.ColorEnd.GetValue();
    float32 dragFactor = 1.0f - (m_Config.Drag * dt);
    if (dragFactor < 0.0f)
        dragFactor = 0.0f;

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
            m_Events.Push(deathEvt);

            m_Pool.Kill(i);
            continue;
        }

        // Integrate velocity & position
        m_Pool.VelX[i] = (m_Pool.VelX[i] + m_Config.Gravity.x * dt) * dragFactor;
        m_Pool.VelY[i] = (m_Pool.VelY[i] + m_Config.Gravity.y * dt) * dragFactor;
        m_Pool.PosX[i] += m_Pool.VelX[i] * dt;
        m_Pool.PosY[i] += m_Pool.VelY[i] * dt;

        // Optional floor collision + OnCollision event
        if (m_Config.EnableCollision && s_GlobalScalability.EnablePhysicsCollision &&
            m_Pool.PosY[i] < m_Config.CollisionFloorY)
        {
            m_Pool.PosY[i] = m_Config.CollisionFloorY;
            m_Pool.VelY[i] = -m_Pool.VelY[i] * m_Config.Restitution;
            if (m_Config.EmitCollisionEvents)
            {
                ParticleEvent colEvt;
                colEvt.Type = EParticleEventType::OnCollision;
                colEvt.Position = TEVector2(m_Pool.PosX[i], m_Pool.PosY[i]);
                colEvt.Velocity = TEVector2(m_Pool.VelX[i], m_Pool.VelY[i]);
                colEvt.Normal = TEVector2(0.0f, 1.0f);
                m_Events.Push(colEvt);
            }
        }

        // Interpolate size & color over life
        float32 t = m_Pool.Age[i] / m_Pool.MaxAge[i];
        m_Pool.Size[i] = m_Config.SizeStart + (m_Config.SizeEnd - m_Config.SizeStart) * t;
        m_Pool.ColorR[i] = cStart.r + (cEnd.r - cStart.r) * t;
        m_Pool.ColorG[i] = cStart.g + (cEnd.g - cStart.g) * t;
        m_Pool.ColorB[i] = cStart.b + (cEnd.b - cStart.b) * t;
        m_Pool.ColorA[i] = cStart.a + (cEnd.a - cStart.a) * t;

        // FlipBook frame update
        if (m_Config.FlipBookMode == EParticleFlipBookMode::PlayOverLife)
        {
            float32 total = m_Config.FlipBookGrid.x * m_Config.FlipBookGrid.y;
            m_Pool.FlipBookFrame[i] = t * total;
        }
        else if (m_Config.FlipBookMode == EParticleFlipBookMode::PlayByFPS)
        {
            m_Pool.FlipBookFrame[i] += m_Config.FlipBookFPS * dt;
        }

        ++i;
    }

    // 3. Drive chained sub-emitters from emitted lifecycle events
    if (m_DeathSubEmitter || m_CollisionSubEmitter)
    {
        const auto &evts = m_Events.GetEvents();
        for (size_t e = 0; e < evts.Num(); ++e)
        {
            const ParticleEvent &evt = evts[e];
            if (evt.Type == EParticleEventType::OnDeath && m_DeathSubEmitter && m_Config.SubEmitterOnDeathBurst > 0)
            {
                m_DeathSubEmitter->EmitBurst(m_Config.SubEmitterOnDeathBurst, evt.Position);
            }
            else if (evt.Type == EParticleEventType::OnCollision && m_CollisionSubEmitter &&
                     m_Config.SubEmitterOnCollisionBurst > 0)
            {
                m_CollisionSubEmitter->EmitBurst(m_Config.SubEmitterOnCollisionBurst, evt.Position);
            }
        }
        if (m_DeathSubEmitter)
            m_DeathSubEmitter->Tick(dt, origin);
        if (m_CollisionSubEmitter)
            m_CollisionSubEmitter->Tick(dt, origin);
    }
}

bool ParticleEmitter::SaveToFile(const TEString &path) const
{
    TEString out;
    out += "ParticleFX: " + m_Config.Name + "\n";
    out += "BlendMode: " + TEString::FromInt(static_cast<int32>(m_Config.BlendMode)) + "\n";
    out += "MaxParticles: " + TEString::FromInt(static_cast<int32>(m_Config.MaxParticles)) + "\n";
    out += "SpawnRate: " + TEString::FromFloat(m_Config.SpawnRate) + "\n";
    out += "LifetimeMin: " + TEString::FromFloat(m_Config.LifetimeMin) + "\n";
    out += "LifetimeMax: " + TEString::FromFloat(m_Config.LifetimeMax) + "\n";
    out += "SizeStart: " + TEString::FromFloat(m_Config.SizeStart) + "\n";
    out += "SizeEnd: " + TEString::FromFloat(m_Config.SizeEnd) + "\n";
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
    for (size_t i = 0; i < m_Config.ModulePaths.Num(); ++i)
        out += "Module: " + m_Config.ModulePaths[i] + "\n";
    if (!m_Config.ParamCollectionPath.IsEmpty())
        out += "ParamCollection: " + m_Config.ParamCollectionPath + "\n";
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
    m_Config.ParamCollectionPath = "";
    m_Config.SubEmitterOnDeathPath = "";
    m_Config.SubEmitterOnCollisionPath = "";

    bool inScript = false;
    TEString scriptBuf;
    TEFileSystem::ForEachLine(path,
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
                                  else if (line.StartsWith("VelocitySpread: "))
                                      m_Config.VelocitySpread = line.Substr(16).Trim().ToFloat();
                                  else if (line.StartsWith("Drag: "))
                                      m_Config.Drag = line.Substr(6).Trim().ToFloat();
                                  else if (line.StartsWith("ColorStart: "))
                                  {
                                      auto v = line.Substr(12).Trim().Split(' ');
                                      if (v.Num() >= 4)
                                          m_Config.ColorStart =
                                              TEColor(v[0].ToFloat(), v[1].ToFloat(), v[2].ToFloat(), v[3].ToFloat());
                                  }
                                  else if (line.StartsWith("ColorEnd: "))
                                  {
                                      auto v = line.Substr(10).Trim().Split(' ');
                                      if (v.Num() >= 4)
                                          m_Config.ColorEnd =
                                              TEColor(v[0].ToFloat(), v[1].ToFloat(), v[2].ToFloat(), v[3].ToFloat());
                                  }
                                  else if (line.StartsWith("Module: "))
                                      m_Config.ModulePaths.Add(line.Substr(8).Trim());
                                  else if (line.StartsWith("ParamCollection: "))
                                      m_Config.ParamCollectionPath = line.Substr(17).Trim();
                                  else if (line.StartsWith("SubEmitterOnDeath: "))
                                      m_Config.SubEmitterOnDeathPath = line.Substr(19).Trim();
                                  else if (line.StartsWith("SubEmitterOnDeathBurst: "))
                                      m_Config.SubEmitterOnDeathBurst =
                                          static_cast<int32>(line.Substr(24).Trim().ToInt64());
                                  else if (line.StartsWith("SubEmitterOnCollision: "))
                                      m_Config.SubEmitterOnCollisionPath = line.Substr(23).Trim();
                                  else if (line.StartsWith("SubEmitterOnCollisionBurst: "))
                                      m_Config.SubEmitterOnCollisionBurst =
                                          static_cast<int32>(line.Substr(28).Trim().ToInt64());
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
