#pragma once

#include "ParticleEmitter.hpp"

// ============================================================================
// ParticleFXAsset — First-Class Asset Type for Particle FX (.teasset)
// ============================================================================

TE_CLASS()
class ParticleFXAsset
{
public:
    GENERATED_BODY(ParticleFXAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "ParticleFX";
        return s_Type;
    }
    const TEString &GetName() const { return m_Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "DOD Particle FX Emitter Asset (.teasset)";
        return s_Desc;
    }

    ParticleEmitter &GetEmitter() { return m_Emitter; }
    const ParticleEmitter &GetEmitter() const { return m_Emitter; }

    TEString m_Name = "NewParticleFX";

private:
    ParticleEmitter m_Emitter;
};
