#include "PreRequisites.h"
#include "TopDownAudio.hpp"
#include "Audio/AudioEngine.hpp"
#include "MathUtils.hpp"

void TopDownAudio::GenerateDashPCM(TEArray<float> &outBuffer, uint32_t sampleRate)
{
    const float duration = 0.18f; // 180ms whoosh
    const uint32_t totalFrames = static_cast<uint32_t>(duration * sampleRate);
    outBuffer.Resize(totalFrames * 2); // Stereo (L/R interleaved)

    const float startFreq = 700.0f;
    const float endFreq = 120.0f;
    float phase = 0.0f;

    for (uint32_t i = 0; i < totalFrames; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(totalFrames);
        float currentFreq = Lerp(startFreq, endFreq, t * t);
        float envelope = (1.0f - t) * (1.0f - t);
        
        phase += 6.2831853f * currentFreq / static_cast<float>(sampleRate);
        float sineSample = Sin(phase);
        float noiseSample = RandomFloat(-1.0f, 1.0f);
        
        float sample = (sineSample * 0.6f + noiseSample * 0.4f) * envelope * 0.75f;
        sample = Clamp(sample, -1.0f, 1.0f);

        outBuffer[i * 2 + 0] = sample;
        outBuffer[i * 2 + 1] = sample;
    }
}

void TopDownAudio::GenerateImpactPCM(TEArray<float> &outBuffer, uint32_t sampleRate)
{
    const float duration = 0.12f; // 120ms thud
    const uint32_t totalFrames = static_cast<uint32_t>(duration * sampleRate);
    outBuffer.Resize(totalFrames * 2);

    const float startFreq = 150.0f;
    const float endFreq = 40.0f;
    float phase = 0.0f;

    for (uint32_t i = 0; i < totalFrames; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(totalFrames);
        float currentFreq = Lerp(startFreq, endFreq, t);
        float envelope = Exp(-t * 18.0f);
        
        phase += 6.2831853f * currentFreq / static_cast<float>(sampleRate);
        float sineSample = Sin(phase);
        float noiseClick = (i < sampleRate * 0.01f) ? RandomFloat(-0.8f, 0.8f) : 0.0f;
        
        float sample = (sineSample * 0.8f + noiseClick * 0.3f) * envelope * 0.9f;
        sample = Clamp(sample, -1.0f, 1.0f);

        outBuffer[i * 2 + 0] = sample;
        outBuffer[i * 2 + 1] = sample;
    }
}

void TopDownAudio::GenerateFootstepPCM(TEArray<float> &outBuffer, uint32_t sampleRate)
{
    const float duration = 0.04f; // 40ms light click
    const uint32_t totalFrames = static_cast<uint32_t>(duration * sampleRate);
    outBuffer.Resize(totalFrames * 2);

    for (uint32_t i = 0; i < totalFrames; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(totalFrames);
        float envelope = (1.0f - t);
        float sample = RandomFloat(-0.5f, 0.5f) * envelope * 0.25f;
        sample = Clamp(sample, -1.0f, 1.0f);

        outBuffer[i * 2 + 0] = sample;
        outBuffer[i * 2 + 1] = sample;
    }
}

void TopDownAudio::GeneratePickupPCM(TEArray<float> &outBuffer, uint32_t sampleRate)
{
    const float duration = 0.22f; // 220ms harmonic chime
    const uint32_t totalFrames = static_cast<uint32_t>(duration * sampleRate);
    outBuffer.Resize(totalFrames * 2);

    float phase1 = 0.0f;
    float phase2 = 0.0f;

    for (uint32_t i = 0; i < totalFrames; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(totalFrames);
        float envelope = Exp(-t * 10.0f);
        
        // Two-tone rising major third chord (880Hz + 1108Hz)
        float freq1 = Lerp(880.0f, 1320.0f, t);
        float freq2 = Lerp(1108.0f, 1660.0f, t);

        phase1 += 6.2831853f * freq1 / static_cast<float>(sampleRate);
        phase2 += 6.2831853f * freq2 / static_cast<float>(sampleRate);

        float s1 = Sin(phase1);
        float s2 = Sin(phase2);

        float sample = (s1 * 0.5f + s2 * 0.5f) * envelope * 0.8f;
        sample = Clamp(sample, -1.0f, 1.0f);

        outBuffer[i * 2 + 0] = sample;
        outBuffer[i * 2 + 1] = sample;
    }
}

void TopDownAudio::GenerateHazardPCM(TEArray<float> &outBuffer, uint32_t sampleRate)
{
    const float duration = 0.18f; // 180ms electric pulse
    const uint32_t totalFrames = static_cast<uint32_t>(duration * sampleRate);
    outBuffer.Resize(totalFrames * 2);

    float phase = 0.0f;

    for (uint32_t i = 0; i < totalFrames; ++i)
    {
        float t = static_cast<float>(i) / static_cast<float>(totalFrames);
        float envelope = Exp(-t * 12.0f);
        float freq = 60.0f + 30.0f * Sin(t * 50.0f); // 60Hz buzzing hum with modulation

        phase += 6.2831853f * freq / static_cast<float>(sampleRate);
        float sineSample = Sin(phase);
        float buzzNoise = RandomFloat(-0.4f, 0.4f);

        float sample = (sineSample * 0.7f + buzzNoise * 0.3f) * envelope * 0.85f;
        sample = Clamp(sample, -1.0f, 1.0f);

        outBuffer[i * 2 + 0] = sample;
        outBuffer[i * 2 + 1] = sample;
    }
}

void TopDownAudio::PlayDashSound(float volume)
{
    TEArray<float> pcm;
    GenerateDashPCM(pcm);
    for (size_t i = 0; i < pcm.Num(); ++i)
        pcm[i] *= volume;
    AudioEngine::SubmitPCMFrames(pcm.Data(), pcm.Num() / 2, 44100, 2);
}

void TopDownAudio::PlayImpactSound(float volume)
{
    TEArray<float> pcm;
    GenerateImpactPCM(pcm);
    for (size_t i = 0; i < pcm.Num(); ++i)
        pcm[i] *= volume;
    AudioEngine::SubmitPCMFrames(pcm.Data(), pcm.Num() / 2, 44100, 2);
}

void TopDownAudio::PlayFootstepSound(float volume)
{
    TEArray<float> pcm;
    GenerateFootstepPCM(pcm);
    for (size_t i = 0; i < pcm.Num(); ++i)
        pcm[i] *= volume;
    AudioEngine::SubmitPCMFrames(pcm.Data(), pcm.Num() / 2, 44100, 2);
}

void TopDownAudio::PlayPickupSound(float volume)
{
    TEArray<float> pcm;
    GeneratePickupPCM(pcm);
    for (size_t i = 0; i < pcm.Num(); ++i)
        pcm[i] *= volume;
    AudioEngine::SubmitPCMFrames(pcm.Data(), pcm.Num() / 2, 44100, 2);
}

void TopDownAudio::PlayHazardSound(float volume)
{
    TEArray<float> pcm;
    GenerateHazardPCM(pcm);
    for (size_t i = 0; i < pcm.Num(); ++i)
        pcm[i] *= volume;
    AudioEngine::SubmitPCMFrames(pcm.Data(), pcm.Num() / 2, 44100, 2);
}
