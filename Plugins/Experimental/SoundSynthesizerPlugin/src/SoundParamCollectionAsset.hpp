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

    SoundParamCollection &GetCollection() { return m_Collection; }
    const SoundParamCollection &GetCollection() const { return m_Collection; }

private:
    SoundParamCollection m_Collection;
};
