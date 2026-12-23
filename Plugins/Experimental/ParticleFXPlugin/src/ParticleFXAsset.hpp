#pragma once

#include "Asset.hpp"
#include "ParticleEmitter.hpp"

// ============================================================================
// ParticleFXAsset — First-Class Asset Subclass for Particle FX (.teasset)
// ============================================================================

TE_CLASS()
class ParticleFXAsset : public Asset
{
public:
    GENERATED_BODY(ParticleFXAsset)

    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "ParticleFX";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "DOD Particle FX Emitter Asset (.teasset)";
        return s_Desc;
    }

    ParticleEmitter &GetEmitter() { return m_Emitter; }
    const ParticleEmitter &GetEmitter() const { return m_Emitter; }

    TEString m_Name = "NewParticleFX";

private:
    AssetHandle m_Handle = 0;
    ParticleEmitter m_Emitter;
};
