#pragma once

#include "DataAsset.hpp"
#include "PCGEngine.hpp"

// ============================================================================
// PCGParamCollectionAsset — Shared Global PCG Parameters & Triggers (DataAsset)
// ============================================================================

TE_CLASS()
class PCGParamCollectionAsset : public DataAsset
{
public:
    GENERATED_BODY(PCGParamCollectionAsset)

    const TEString &GetType() const override
    {
        static const TEString s_Type = "PCGParamCollection";
        return s_Type;
    }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Shared Global PCG Parameter & Trigger Collection (.teasset)";
        return s_Desc;
    }

    bool LoadFromFile(const TEString &path) override
    {
        SetAssetPath(path);
        return m_Collection.LoadFromFile(path);
    }

    bool SaveToFile(const TEString &path) override
    {
        SetAssetPath(path);
        return m_Collection.SaveToFile(path);
    }

    PCGParamCollection &GetCollection() { return m_Collection; }
    const PCGParamCollection &GetCollection() const { return m_Collection; }

private:
    PCGParamCollection m_Collection;
};
