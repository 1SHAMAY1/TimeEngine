#pragma once

#include "Utils/TEFileSystem.hpp"

// ============================================================================
// PCGModuleAsset — Reusable TScript PCG Filter/Topology Rule Asset
// ============================================================================

TE_CLASS()
class PCGModuleAsset
{
public:
    GENERATED_BODY(PCGModuleAsset)

    const TEString &GetType() const
    {
        static const TEString s_Type = "PCGModule";
        return s_Type;
    }
    const TEString &GetName() const { return m_Name; }
    const TEString &GetCategory() const { return m_Category; }
    const TEString &GetDescription() const { return m_Description; }
    const TEString &GetTScriptCode() const { return m_TScriptCode; }
    const TEString &GetHoverDescription() const
    {
        static const TEString s_Desc = "Reusable TScript PCG Module Asset (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path)
    {
        if (!TEFileSystem::Exists(path))
            return false;
        m_TScriptCode = "";
        bool inScript = false;
        TEFileSystem::ForEachLine(path,
                                  [this, &inScript](const TEString &line) -> bool
                                  {
                                      const TEString t = line.Trim();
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
                                      else if (t.StartsWith("Category:"))
                                          m_Category = t.Substr(9).Trim();
                                      else if (t.StartsWith("Description:"))
                                          m_Description = t.Substr(12).Trim();
                                      return true;
                                  });
        return true;
    }

    bool SaveToFile(const TEString &path)
    {
        TEString out = "PCGModule: " + m_Name + "\nCategory: " + m_Category + "\nDescription: " + m_Description +
                       "\n---TSCRIPT---\n" + m_TScriptCode;
        return TEFileSystem::WriteAllText(path, out);
    }

    TEString m_Name = "NewPCGModule";
    TEString m_Category = "Filter";
    TEString m_Description;
    TEString m_TScriptCode;
};
