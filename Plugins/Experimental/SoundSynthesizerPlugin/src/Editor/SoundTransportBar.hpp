#pragma once

#include "EngineTypes/TEFunction.hpp"

class SoundTransportBar
{
public:
    SoundTransportBar() = default;

    TEFunction<void()> OnPlay;
    TEFunction<void()> OnStop;
    TEFunction<void()> OnBake;

    void Draw(bool isPlaying, float &masterGain);
};
