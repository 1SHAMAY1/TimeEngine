#pragma once

#include "AssetRegistry.hpp"
#include "DataAsset.hpp"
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
    void SetParam(const TEString &name, const DataPropertyValue &val)
    {
        m_Params[name] = val;
        if (val.Type == EDataPropertyType::Float)
            m_FloatCache[name] = val.FloatVal;
        else
            m_FloatCache.Remove(name);
    }

    bool TryGetParam(const TEString &name, DataPropertyValue &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name))
        {
            outVal = *found;
            return true;
        }
        return false;
    }

    bool HasParam(const TEString &name) const { return m_Params.Find(name) != nullptr; }

    void SetFloat(const TEString &name, float32 value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Float;
        v.FloatVal = value;
        m_Params[name] = v;
        m_FloatCache[name] = value;
    }
    bool TryGetFloat(const TEString &name, float32 &outVal) const
    {
        if (const float32 *found = m_FloatCache.Find(name))
        {
            outVal = *found;
            return true;
        }
        return false;
    }

    void SetInt(const TEString &name, int32 value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Int;
        v.IntVal = value;
        SetParam(name, v);
    }
    bool TryGetInt(const TEString &name, int32 &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name); found && found->Type == EDataPropertyType::Int)
        {
            outVal = found->IntVal;
            return true;
        }
        return false;
    }

    void SetBool(const TEString &name, bool value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Bool;
        v.BoolVal = value;
        SetParam(name, v);
    }
    bool TryGetBool(const TEString &name, bool &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name); found && found->Type == EDataPropertyType::Bool)
        {
            outVal = found->BoolVal;
            return true;
        }
        return false;
    }

    void SetVec2(const TEString &name, const TEVector2 &value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Vector2;
        v.Vec2Val = value;
        SetParam(name, v);
    }
    bool TryGetVec2(const TEString &name, TEVector2 &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name); found && found->Type == EDataPropertyType::Vector2)
        {
            outVal = found->Vec2Val;
            return true;
        }
        return false;
    }

    void SetVec3(const TEString &name, const TEVector &value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Vector3;
        v.Vec3Val = value;
        SetParam(name, v);
    }
    bool TryGetVec3(const TEString &name, TEVector &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name); found && found->Type == EDataPropertyType::Vector3)
        {
            outVal = found->Vec3Val;
            return true;
        }
        return false;
    }

    void SetVec4(const TEString &name, const TEVector4 &value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Vector4;
        v.Vec4Val = value;
        SetParam(name, v);
    }
    bool TryGetVec4(const TEString &name, TEVector4 &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name); found && found->Type == EDataPropertyType::Vector4)
        {
            outVal = found->Vec4Val;
            return true;
        }
        return false;
    }

    void SetColor(const TEString &name, const TEColor &value)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::Color;
        v.ColorVal = value;
        SetParam(name, v);
    }
    bool TryGetColor(const TEString &name, TEColor &outVal) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name); found && found->Type == EDataPropertyType::Color)
        {
            outVal = found->ColorVal;
            return true;
        }
        return false;
    }

    void SetAssetPath(const TEString &name, const TEString &assetTypeName, const TEString &assetPath)
    {
        DataPropertyValue v;
        v.Type = EDataPropertyType::AssetHandle;
        v.SetTypeName(assetTypeName);
        v.HandleVal = assetPath.IsEmpty() ? 0 : AssetRegistry::RegisterPath(assetPath);
        SetParam(name, v);
    }
    bool TryGetAssetPath(const TEString &name, TEString &outPath) const
    {
        if (const DataPropertyValue *found = m_Params.Find(name);
            found && found->Type == EDataPropertyType::AssetHandle)
        {
            outPath = (found->HandleVal != 0) ? AssetRegistry::GetPath(found->HandleVal) : TEString("");
            return true;
        }
        return false;
    }

    const TEMap<TEString, DataPropertyValue> &GetParams() const { return m_Params; }
    const TEMap<TEString, float32> &GetFloatParams() const { return m_FloatCache; }

    void Clear()
    {
        m_Params.Clear();
        m_FloatCache.Clear();
    }

    static uint64 GetGlobalVersion() { return s_GlobalVersion; }
    static void NotifyModified() { ++s_GlobalVersion; }

    bool SaveToFile(const TEString &path) const
    {
        DataAsset dataAsset(m_Name, "ParticleParamCollection");
        for (const auto &[key, val] : m_Params)
            dataAsset.SetProperty(key, val);
        if (dataAsset.SaveToFile(path))
        {
            NotifyModified();
            return true;
        }
        return false;
    }

    bool LoadFromFile(const TEString &path)
    {
        DataAsset dataAsset;
        if (!dataAsset.LoadFromFile(path))
            return false;
        Clear();
        if (!dataAsset.GetName().IsEmpty())
            m_Name = dataAsset.GetName();
        for (const auto &[key, val] : dataAsset.GetAllProperties())
            SetParam(key, val);
        return true;
    }

    TEString m_Name = "NewParticleParamCollection";

private:
    TEMap<TEString, DataPropertyValue> m_Params;
    TEMap<TEString, float32> m_FloatCache;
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
