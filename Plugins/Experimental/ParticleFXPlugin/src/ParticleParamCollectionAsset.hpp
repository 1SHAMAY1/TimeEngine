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

    static uint64 GetGlobalVersion() { return s_GlobalVersion; }
    static void NotifyModified() { ++s_GlobalVersion; }

    bool SaveToFile(const TEString &path) const
    {
        TEString out;
        out += "ParticleParamCollection: " + m_Name + "\n";
        for (const auto &kv : m_FloatParams)
            out += "Property: " + kv.first + "|Float|" + TEString::FromFloat(kv.second) + "\n";
        if (TEFileSystem::WriteAllText(path, out))
        {
            NotifyModified();
            return true;
        }
        return false;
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
                                      else if (line.StartsWith("Property: "))
                                      {
                                          auto parts = line.Substr(10).Trim().Split('|');
                                          if (parts.Num() >= 3)
                                              m_FloatParams.Add(parts[0].Trim(), parts[2].Trim().ToFloat());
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
    static inline uint64 s_GlobalVersion = 1;
};

// ============================================================================
// ParticleParamCollectionAsset — Pure-Data ECS Asset stored in AssetWorld
// ============================================================================

TE_STRUCT()
struct ParticleParamCollectionAsset
{
    GENERATED_BODY(ParticleParamCollectionAsset)

    ParticleParamCollection Collection;

    const TEString &GetType() const
    {
        static const TEString s_Type = "ParticleParamCollection";
        return s_Type;
    }
    const TEString &GetName() const { return Collection.m_Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Pure-Data ECS Global Particle FX Parameter Collection (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path) { return Collection.LoadFromFile(path); }
    bool SaveToFile(const TEString &path) const { return Collection.SaveToFile(path); }

    static bool LoadFromFile(ParticleParamCollectionAsset &outAsset, const TEString &path)
    {
        return outAsset.Collection.LoadFromFile(path);
    }
    static bool SaveToFile(const ParticleParamCollectionAsset &asset, const TEString &path)
    {
        return asset.Collection.SaveToFile(path);
    }

    ParticleParamCollection &GetCollection() { return Collection; }
    const ParticleParamCollection &GetCollection() const { return Collection; }
};
