#pragma once

#include "EngineTypes/TEString.hpp"

class SoundGameplayTagFilter
{
public:
    static bool ShouldSynthesize();
    static bool IsSynthMuted();
    static float GetTagVolumeMultiplier();
};
