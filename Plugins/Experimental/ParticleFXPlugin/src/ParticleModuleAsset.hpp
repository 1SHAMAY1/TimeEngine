#pragma once

#include "Utils/TEFileSystem.hpp"

// ============================================================================
// ParticleModuleAsset — Reusable TScript Particle Module Asset (.teasset)
// ============================================================================

TE_CLASS()
class ParticleModuleAsset
{
public:
    GENERATED_BODY(ParticleModuleAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "ParticleModule";
        return s_Type;
    }
    const TEString &GetName() const { return m_Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Reusable TScript Particle Module Asset (.teasset)";
        return s_Desc;
    }

    bool SaveToFile(const TEString &path)
    {
        return TEFileSystem::WriteAllText(path, "ParticleModule: " + m_Name + "\n---TSCRIPT---\n" + m_TScriptCode);
    }

    TEString m_Name = "NewParticleModule";
    TEString m_TScriptCode;
};
