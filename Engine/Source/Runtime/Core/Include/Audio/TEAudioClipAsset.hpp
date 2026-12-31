#pragma once

#include "PreRequisites.h"
#include "Audio/AudioEngine.hpp"
#include "EngineTypes/TEString.hpp"

// Pure-data AudioClip asset component stored directly in AssetWorld ECS chunks.
// Heavy PCM audio buffers stay in AudioEngine's handle-backed pool.
TE_STRUCT()
struct TE_API TEAudioClipAsset
{
    GENERATED_BODY(TEAudioClipAsset)

    TE_PROPERTY(DisplayName = "Name")
    TEString Name = "NewAudioClip";
    TE_PROPERTY(DisplayName = "Source File Path")
    TEString SourceFilePath = "";
    TE_PROPERTY(DisplayName = "Audio Bus")
    TEString BusName = "";
    TE_PROPERTY(DisplayName = "Duration")
    float32 Duration = 0.0f;
    TE_PROPERTY(DisplayName = "Sample Rate")
    uint32 SampleRate = 44100;
    TE_PROPERTY(DisplayName = "Channels")
    uint32 Channels = 2;
    TE_PROPERTY(DisplayName = "Volume", ClampMin = "0.0", ClampMax = "2.0")
    float32 Volume = 1.0f;
    TE_PROPERTY(DisplayName = "Pitch", ClampMin = "0.2", ClampMax = "3.0")
    float32 Pitch = 1.0f;
    TE_PROPERTY(DisplayName = "Loop")
    bool Loop = false;
    TE_PROPERTY(DisplayName = "Spatial")
    bool Spatial = false;
    TE_PROPERTY(DisplayName = "Stream")
    bool Stream = false;
    TE_PROPERTY(DisplayName = "Normalize")
    bool Normalize = false;

    AudioClipHandle ClipHandle = InvalidAudioClip;

    static bool LoadFromFile(TEAudioClipAsset &outAsset, const TEString &path);
    static bool SaveToFile(const TEAudioClipAsset &asset, const TEString &path);
};
