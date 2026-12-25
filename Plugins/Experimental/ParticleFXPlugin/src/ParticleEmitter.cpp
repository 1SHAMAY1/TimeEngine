#include "PreRequisites.h"
#include "ParticleEmitter.hpp"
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
}

bool ParticleEmitter::SaveToFile(const TEString &path) const
{
    TEString out;
    out += "ParticleFX: " + m_Config.Name + "\n";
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
    return true;
}

void ParticleEmitter::SetGlobalQualityTier(EParticleQualityTier tier)
{
    s_GlobalScalability = ParticleScalabilityProfile::ForTier(tier);
}

EParticleQualityTier ParticleEmitter::GetGlobalQualityTier() { return s_GlobalScalability.Tier; }

const ParticleScalabilityProfile &ParticleEmitter::GetGlobalScalability() { return s_GlobalScalability; }
