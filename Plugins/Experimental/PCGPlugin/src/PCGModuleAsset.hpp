#pragma once

#include "Asset.hpp"
#include "Utils/TEFileSystem.hpp"

// ============================================================================
// PCGModuleAsset — Reusable TScript PCG Filter/Topology Rule Asset
// ============================================================================

TE_CLASS()
class PCGModuleAsset : public Asset
{
public:
    GENERATED_BODY(PCGModuleAsset)

    AssetHandle GetHandle() const override { return m_Handle; }
    void SetHandle(AssetHandle handle) override { m_Handle = handle; }
    const TEString &GetType() const override
    {
        static const TEString s_Type = "PCGModule";
        return s_Type;
    }
    const TEString &GetName() const override { return m_Name; }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Reusable TScript PCG Module Asset (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path) override
    {
        if (!TEFileSystem::Exists(path))
            return false;
        SetAssetPath(path);
        m_TScriptCode = "";
        bool inScript = false;
        TEFileSystem::ForEachLine(path,
                                  [this, &inScript](const TEString &line) -> bool
                                  {
                                      TEString t = line.Trim();
                                      if (t == "---TSCRIPT---")
                                      {
                                          inScript = true;
                                          return true;
                                      }
                                      if (inScript)
                                      {
                                          m_TScriptCode += line + "\n";
                                          return true;
                                      }
                                      if (t.StartsWith("PCGModule:"))
                                          m_Name = t.Substr(10).Trim();
                                      else if (t.StartsWith("Description:"))
                                          m_Description = t.Substr(12).Trim();
                                      return true;
                                  });
        return true;
    }

    bool SaveToFile(const TEString &path) override
    {
        SetAssetPath(path);
        TEString out = "PCGModule: " + m_Name + "\nDescription: " + m_Description + "\n---TSCRIPT---\n" + m_TScriptCode;
        return TEFileSystem::WriteAllText(path, out);
    }

    TEString m_Name = "NewPCGModule";
    TEString m_Description;
    TEString m_TScriptCode;

private:
    AssetHandle m_Handle = 0;
};
