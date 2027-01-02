#pragma once

#include "Utils/TEFileSystem.hpp"

// ============================================================================
// ParticleModuleAsset — Pure-Data ECS Particle Module Asset in AssetWorld
// ============================================================================

TE_STRUCT()
struct ParticleModuleAsset
{
    GENERATED_BODY(ParticleModuleAsset)

    TEString Name = "NewParticleModule";
    int32 Stage = 1; // 0=Spawn, 1=Update, 2=Collision, 3=Render
    TEString TScriptCode;

    const TEString &GetType() const
    {
        static const TEString s_Type = "ParticleModule";
        return s_Type;
    }
    const TEString &GetName() const { return Name; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Pure-Data ECS TScript Particle Module Asset (.teasset)";
        return s_Desc;
    }

    static bool LoadFromFile(ParticleModuleAsset &outAsset, const TEString &path)
    {
        if (!TEFileSystem::Exists(path))
            return false;
        TEString content = TEFileSystem::ReadAllText(path);
        int32 sep = content.Find("---TSCRIPT---");
        TEString header = (sep >= 0) ? content.Left(static_cast<size_t>(sep)) : content;
        outAsset.TScriptCode = (sep >= 0) ? content.Mid(static_cast<size_t>(sep + 13)) : TEString("");
        outAsset.Name = path.GetStem();
        TEArray<TEString> lines = header.Split('\n');
        for (size_t i = 0; i < lines.Num(); ++i)
        {
            TEString line = lines[i].Trim();
            if (line.StartsWith("ParticleModule: "))
                outAsset.Name = line.Substr(16).Trim();
            else if (line.StartsWith("Stage: "))
                outAsset.Stage = static_cast<int32>(line.Substr(7).Trim().ToInt64());
        }
        return true;
    }

    static bool SaveToFile(const ParticleModuleAsset &asset, const TEString &path)
    {
        TEString out = "ParticleModule: " + asset.Name + "\nStage: " + TEString::FromInt(asset.Stage) +
                       "\n---TSCRIPT---\n" + asset.TScriptCode;
        return TEFileSystem::WriteAllText(path, out);
    }

    bool SaveToFile(const TEString &path) const { return SaveToFile(*this, path); }
};
