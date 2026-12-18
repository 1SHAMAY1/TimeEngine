#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "MathUtils.hpp"
#include "Audio/AudioEngine.hpp"

class TopDownAudio
{
public:
    // Audio trigger entrypoints
    static void PlayDashSound(float volume = 0.8f);
    static void PlayImpactSound(float volume = 0.9f);
    static void PlayFootstepSound(float volume = 0.4f);
    static void PlayPickupSound(float volume = 0.85f);
    static void PlayHazardSound(float volume = 0.9f);

private:
    // Procedural DSP waveform generators (Stereo 44.1kHz Float PCM)
    static void GenerateDashPCM(TEArray<float> &outBuffer, uint32_t sampleRate = 44100);
    static void GenerateImpactPCM(TEArray<float> &outBuffer, uint32_t sampleRate = 44100);
    static void GenerateFootstepPCM(TEArray<float> &outBuffer, uint32_t sampleRate = 44100);
    static void GeneratePickupPCM(TEArray<float> &outBuffer, uint32_t sampleRate = 44100);
    static void GenerateHazardPCM(TEArray<float> &outBuffer, uint32_t sampleRate = 44100);
};
