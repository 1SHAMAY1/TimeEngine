#pragma once

#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"
#include "Utils/TEFileSystem.hpp"

// ============================================================================
// ParticleParamCollection — Shared Global Particle Parameters (.teasset)
// ============================================================================

class ParticleParamCollection
{
public:
    void SetFloat(const TEString &name, float32 value) { m_FloatParams.Add(name, value); }
    bool TryGetFloat(const TEString &name, float32 &outVal) const
    {
        if (const float32 *found = m_FloatParams.Find(name))
        {
            outVal = *found;
            return true;
        }
        return false;
    }

    const TEMap<TEString, float32> &GetFloatParams() const { return m_FloatParams; }
    TEMap<TEString, float32> &GetFloatParams() { return m_FloatParams; }

    void Clear() { m_FloatParams.Empty(); }

    bool SaveToFile(const TEString &path) const
    {
        TEString out;
        out += "ParticleParamCollection: " + m_Name + "\n";
        for (const auto &kv : m_FloatParams)
            out += "Param: " + kv.first + "|float|" + TEString::FromFloat(kv.second) + "\n";
        return TEFileSystem::WriteAllText(path, out);
    }

    bool LoadFromFile(const TEString &path)
    {
        if (!TEFileSystem::Exists(path))
            return false;
        Clear();
        TEFileSystem::ForEachLine(path,
                                  [&](const TEString &raw) -> bool
                                  {
                                      TEString line = raw.Trim();
                                      if (line.IsEmpty() || line.StartsWith("//"))
                                          return true;
                                      if (line.StartsWith("ParticleParamCollection: "))
                                      {
                                          m_Name = line.Substr(25).Trim();
                                      }
                                      else if (line.StartsWith("Param: "))
                                      {
                                          auto parts = line.Substr(7).Trim().Split('|');
                                          if (parts.Num() >= 3)
                                              m_FloatParams.Add(parts[0].Trim(), parts[2].Trim().ToFloat());
                                      }
                                      return true;
                                  });
        return true;
    }

    TEString m_Name = "NewParticleParamCollection";

private:
    TEMap<TEString, float32> m_FloatParams;
};

// ============================================================================
// ParticleParamCollectionAsset — First-Class Asset Wrapper (.teasset)
// ============================================================================

TE_CLASS()
class ParticleParamCollectionAsset
{
public:
    GENERATED_BODY(ParticleParamCollectionAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "ParticleParamCollection";
        return s_Type;
    }
    const TEString &GetName() const { return m_Collection.m_Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Shared Global Particle FX Parameter Collection (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path) { return m_Collection.LoadFromFile(path); }
    bool SaveToFile(const TEString &path) const { return m_Collection.SaveToFile(path); }

    ParticleParamCollection &GetCollection() { return m_Collection; }
    const ParticleParamCollection &GetCollection() const { return m_Collection; }

private:
    ParticleParamCollection m_Collection;
};
