#pragma once

#include "DataAsset.hpp"
#include "SoundParamContainer.hpp"

// ============================================================================
// SoundParamCollectionAsset — Shared Audio Parameters & Triggers (DataAsset)
// ============================================================================

TE_CLASS()
class SoundParamCollectionAsset : public DataAsset
{
public:
    GENERATED_BODY(SoundParamCollectionAsset)

    const TEString &GetType() const override
    {
        static const TEString s_Type = "SoundParamCollection";
        return s_Type;
    }
    const TEString &GetHoverDescription() const override
    {
        static const TEString s_Desc = "Shared Audio Parameter & Trigger Collection (.teasset)";
        return s_Desc;
    }

    SoundParamCollection &GetCollection() { return m_Collection; }
    const SoundParamCollection &GetCollection() const { return m_Collection; }

private:
    SoundParamCollection m_Collection;
};
