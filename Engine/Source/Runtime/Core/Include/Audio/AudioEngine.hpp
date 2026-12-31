#pragma once

#include "PreRequisites.h"
#include "Audio/AudioSettings.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"
#include <cstdint>

// Opaque audio clip handle (registered audio file in memory or disk stream)
using AudioClipHandle = uint64_t;
static constexpr AudioClipHandle InvalidAudioClip = 0;

// Attenuation curve models for spatial 2D/3D audio
enum class AudioAttenuationModel
{
    Inverse = 0,
    Linear,
    Exponential
};

// Playback options for a single sound instance
struct TE_API AudioPlayParams
{
    float Volume = 1.0f;               // 0.0f to 1.0f (or higher for boost)
    float Pitch = 1.0f;                // Playback speed multiplier (1.0 = normal)
    float Pan = 0.0f;                  // Stereo pan (-1.0 = Left, 0.0 = Center, +1.0 = Right)
    bool Loop = false;                 // Repeat sound continuously
    bool Spatial = false;              // Enable distance attenuation & panning based on position
    TEVector2 Position = {0.0f, 0.0f}; // 2D World space emitter position
    float MinDistance = 1.0f;          // Distance where attenuation begins
    float MaxDistance = 50.0f;         // Distance where sound becomes silent
    float RollOff = 1.0f;              // Attenuation curve steepness
    AudioAttenuationModel Attenuation = AudioAttenuationModel::Inverse;
    TEString BusName = "Master"; // AudioBus routing target
};

// Playback mode: non-blocking async or blocking sync
enum class AudioPlayMode
{
    Async = 0,
    Sync
};

class TE_API AudioEngine
{
public:
    static bool Initialize();
    static void Shutdown();
    static bool IsInitialized();

    // Clip loading & management
    static AudioClipHandle LoadClip(const TEString &filePath, bool streamFromDisk = false);
    static void UnloadClip(AudioClipHandle handle);
    static void UnloadAllClips();

    // Playback controls (sound instance level)
    static void Play(AudioClipHandle handle, const AudioPlayParams &params = AudioPlayParams{},
                     AudioPlayMode mode = AudioPlayMode::Async);
    static void Stop(AudioClipHandle handle);
    static void StopAll();
    static void Pause(AudioClipHandle handle);
    static void Resume(AudioClipHandle handle);
    static bool IsPlaying(AudioClipHandle handle);

    static void SetClipVolume(AudioClipHandle handle, float volume);
    static void SetClipPitch(AudioClipHandle handle, float pitch);
    static void SetClipPosition(AudioClipHandle handle, const TEVector2 &pos);
    static void SetClipLoop(AudioClipHandle handle, bool loop);

    // Static script reflection wrappers
    static void PlayClip(AudioClipHandle handle) { Play(handle); }
    static void PlayClipWithVolume(AudioClipHandle handle, float volume)
    {
        AudioPlayParams p;
        p.Volume = volume;
        Play(handle, p);
    }

    // Procedural PCM Submission (used by TTS, synthesized instruments, audio generators)
    static void SubmitPCMFrames(const void *pFrames, uint64_t frameCount, uint32_t sampleRate = 44100,
                                uint32_t channels = 2);
    static void SubmitPCMFramesForBus(const void *pFrames, uint64_t frameCount, uint32_t sampleRate, uint32_t channels,
                                      const TEString &busName);

    // Project Audio Settings & path resolution
    static void ApplySettings(const AudioSettingsConfig &settings);
    static const AudioSettingsConfig &GetSettings();
    static void SetProjectDirectories(const TEString &projectDir, const TEString &assetDir);
    static TEString FindExistingAudioPath(const TEString &path, const TEString &baseDir = "");
    static TEString ResolveAudioClipSourcePath(const TEString &path, const TEString &baseDir = "", int32 depth = 0);

    // Global mix & category controls (Music/SFX/Voice delegate to matching AudioBuses)
    static void SetMasterVolume(float volume);
    static float GetMasterVolume();

    static void SetMusicVolume(float volume);
    static float GetMusicVolume();

    static void SetSFXVolume(float volume);
    static float GetSFXVolume();

    static void SetVoiceVolume(float volume);
    static float GetVoiceVolume();

    // AudioBus routing & mixing
    static void RegisterBus(const TEString &busName, const TEString &parentBusName = "Master", float volume = 1.0f,
                            float pitch = 1.0f, bool muted = false, bool solo = false, int maxConcurrentVoices = 0,
                            const TEString &duckingTargetBus = "", float duckingAmount = 0.0f);
    static void SetBusVolume(const TEString &busName, float volume);
    static float GetBusVolume(const TEString &busName);
    static void SetBusMuted(const TEString &busName, bool muted);
    static bool IsBusMuted(const TEString &busName);
    static void SetBusSolo(const TEString &busName, bool solo);
    static bool IsBusSolo(const TEString &busName);
    static void SetBusPitch(const TEString &busName, float pitch);
    static float GetBusPitch(const TEString &busName);
    static float GetEffectiveBusGain(const TEString &busName);
    static float GetEffectiveBusPitch(const TEString &busName);
    static float GetBusDuckGain(const TEString &busName);
    static size_t GetActiveBusVoiceCount(const TEString &busName);
    static void ClearCustomBuses();
    static void StopBus(const TEString &busName);
    static TEArray<TEString> GetRegisteredBusNames();

    // Listener transformation (synced by AudioListenerComponent / active camera)
    static void SetListenerPosition(const TEVector2 &position);
    static TEVector2 GetListenerPosition();

    static void SetListenerVelocity(const TEVector2 &velocity);
    static TEVector2 GetListenerVelocity();

    // Hardware Audio Device enumeration and selection
    static TEArray<TEString> GetOutputDevices();
    static bool SetOutputDevice(const TEString &deviceName);
    static TEString GetCurrentOutputDevice();

    // Time Dilation factor hook (pitch modulates proportionally when time slows/speeds up)
    static void SetTimeDilationFactor(float factor);
    static float GetTimeDilationFactor();

    // Diagnostics
    static size_t GetActiveSoundCount();
    static size_t GetLoadedClipCount();

    // Per-frame tick (called from Application::Run or Application::OnUpdate)
    static void OnUpdate(float dt);
};
