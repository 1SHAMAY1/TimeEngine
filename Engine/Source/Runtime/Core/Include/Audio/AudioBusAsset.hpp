#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

// Pure-data AudioBus asset component stored directly in AssetWorld ECS chunks.
TE_STRUCT()
struct TE_API AudioBusAsset
{
    GENERATED_BODY(AudioBusAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewAudioBus";
    TE_PROPERTY(DisplayName = "Bus Name")
    TEString BusName = "SFX";
    TE_PROPERTY(DisplayName = "Parent Bus")
    TEString ParentBusName = "Master";
    TE_PROPERTY(DisplayName = "Parent Bus Path")
    TEString ParentBusPath = "";
    TE_PROPERTY(DisplayName = "Volume")
    float32 Volume = 1.0f;
    TE_PROPERTY(DisplayName = "Pitch")
    float32 Pitch = 1.0f;
    TE_PROPERTY(DisplayName = "Muted")
    bool bMuted = false;
    TE_PROPERTY(DisplayName = "Solo")
    bool bSolo = false;
    TE_PROPERTY(DisplayName = "Max Concurrent Voices")
    int32 MaxConcurrentVoices = 0;
    TE_PROPERTY(DisplayName = "Ducking Target Bus")
    TEString DuckingTargetBus = "";
    TE_PROPERTY(DisplayName = "Ducking Amount")
    float32 DuckingAmount = 0.0f;

    static bool LoadFromFile(AudioBusAsset &outAsset, const TEString &path);
    static bool SaveToFile(const AudioBusAsset &asset, const TEString &path);
};
