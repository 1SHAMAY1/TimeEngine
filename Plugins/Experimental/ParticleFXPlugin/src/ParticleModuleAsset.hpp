#pragma once

#include "Asset.hpp"
#include "Utils/TEFileSystem.hpp"

// ============================================================================
// ParticleModuleAsset — Reusable TScript Particle Module Asset (.teasset)
// ============================================================================

TE_CLASS()
class ParticleModuleAsset : public Asset
{
public:
    GENERATED_BODY(ParticleModuleAsset)

    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "ParticleModule";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Reusable TScript Particle Module Asset (.teasset)";
        return s_Desc;
    }

    bool SaveToFile(const TEString &path) override
    {
        SetAssetPath(path);
        return TEFileSystem::WriteAllText(path, "ParticleModule: " + m_Name + "\n---TSCRIPT---\n" + m_TScriptCode);
    }

    TEString m_Name = "NewParticleModule";
    TEString m_TScriptCode;

private:
    AssetHandle m_Handle = 0;
};
