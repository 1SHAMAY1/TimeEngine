#pragma once

#include "ParticleEmitter.hpp"

// ============================================================================
// ParticleFXAsset — Pure-Data ECS Asset stored directly in AssetWorld chunks
// (Matches TileSetAsset / CurveFloatAsset / CurveColorAsset architecture)
// ============================================================================

TE_STRUCT()
struct ParticleFXAsset
{
    GENERATED_BODY(ParticleFXAsset)

    TEString Name = "NewParticleFX";
    ParticleEmitterConfig Config;

    const TEString &GetType() const
    {
        static const TEString s_Type = "ParticleFX";
        return s_Type;
    }
    const TEString &GetName() const { return Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Pure-Data ECS Particle FX Emitter Asset (.teasset)";
        return s_Desc;
    }

    static bool LoadFromFile(ParticleFXAsset &outAsset, const TEString &path)
    {
        ParticleEmitter loader;
        if (!loader.LoadFromFile(path))
            return false;
        outAsset.Name = loader.GetConfig().Name;
        outAsset.Config = loader.GetConfig();
        return true;
    }

    static bool SaveToFile(const ParticleFXAsset &asset, const TEString &path)
    {
        ParticleEmitter saver(asset.Config);
        if (!asset.Name.IsEmpty())
            saver.GetConfig().Name = asset.Name;
        return saver.SaveToFile(path);
    }
};
