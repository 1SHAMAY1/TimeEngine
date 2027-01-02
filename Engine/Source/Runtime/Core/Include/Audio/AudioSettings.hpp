#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

// Voice stealing policy enforced when a bus or the global voice budget is full
enum class EAudioVoiceStealingPolicy : uint8
{
    Quietest = 0,
    Oldest = 1,
    RejectNew = 2
};

inline const char *AudioVoiceStealingPolicyToString(EAudioVoiceStealingPolicy policy)
{
    switch (policy)
    {
    case EAudioVoiceStealingPolicy::Oldest:
        return "Oldest";
    case EAudioVoiceStealingPolicy::RejectNew:
        return "RejectNew";
    case EAudioVoiceStealingPolicy::Quietest:
    default:
        return "Quietest";
    }
}

inline EAudioVoiceStealingPolicy StringToAudioVoiceStealingPolicy(const TEString &value)
{
    if (value.Equals("Oldest", ESearchCase::IgnoreCase))
        return EAudioVoiceStealingPolicy::Oldest;
    if (value.Equals("RejectNew", ESearchCase::IgnoreCase))
        return EAudioVoiceStealingPolicy::RejectNew;
    return EAudioVoiceStealingPolicy::Quietest;
}

// Per-project Audio configuration persisted under [Audio] in Config/ProjectSettings.ini
struct TE_API AudioSettingsConfig
{
    bool bEnabled = true;
    float32 MasterVolume = 1.0f;
    uint32 SampleRate = 44100;
    uint32 Channels = 2;
    int32 GlobalMaxVoices = 32; // 0 = unlimited
    EAudioVoiceStealingPolicy VoiceStealingPolicy = EAudioVoiceStealingPolicy::Quietest;
    TEString DefaultBus = "SFX";
    float32 DuckingAttackSec = 0.05f;
    float32 DuckingReleaseSec = 0.25f;
    TEArray<TEString> StartupBusAssets;

    static AudioSettingsConfig &Get()
    {
        static AudioSettingsConfig s_Config;
        return s_Config;
    }

    static void ResetToDefaults() { Get() = AudioSettingsConfig{}; }
};
