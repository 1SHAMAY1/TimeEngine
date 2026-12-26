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

    bool LoadFromFile(const TEString &path) override
    {
        return m_Collection.LoadFromFile(path);
    }

    bool SaveToFile(const TEString &path) override
    {
        return m_Collection.SaveToFile(path);
    }

    PCGParamCollection &GetCollection() { return m_Collection; }
    const PCGParamCollection &GetCollection() const { return m_Collection; }

private:
    PCGParamCollection m_Collection;
};
