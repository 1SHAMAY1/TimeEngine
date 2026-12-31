#pragma once

#include "Audio/AudioEngine.hpp"
#include "ComponentRegistry.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS(Component, DisplayName = "Audio Source 2D Component", Category = "Audio", IconKey = "Assets/Core/AudioIcon")
class TE_API AudioSource2DComponent
{
public:
    GENERATED_BODY(AudioSource2DComponent)

    TE_PROPERTY(DisplayName = "Audio Clip Path")
    TEString ClipPath = "";
    TE_PROPERTY(DisplayName = "Audio Bus")
    TEString BusName = "SFX";
    TE_PROPERTY(DisplayName = "Volume")
    float Volume = 1.0f;
    TE_PROPERTY(DisplayName = "Pitch")
    float Pitch = 1.0f;
    TE_PROPERTY(DisplayName = "Pan")
    float Pan = 0.0f;
    TE_PROPERTY(DisplayName = "Loop")
    bool Loop = false;
    TE_PROPERTY(DisplayName = "Play On Start")
    bool PlayOnStart = false;
    TE_PROPERTY(DisplayName = "2D Spatial Audio")
    bool Spatial = true;
    TE_PROPERTY(DisplayName = "Min Distance")
    float MinDistance = 1.0f;
    TE_PROPERTY(DisplayName = "Max Distance")
    float MaxDistance = 50.0f;
    TE_PROPERTY(DisplayName = "Roll-Off Factor")
    float RollOff = 1.0f;
    TE_PROPERTY(DisplayName = "Attenuation Model (0=Inv, 1=Lin, 2=Exp)")
    int32 AttenuationModel = 0;

    AudioSource2DComponent() = default;
    ~AudioSource2DComponent();

    void OnInitialize();
    void OnAttach();
    void OnDetach();
    void OnPropertyChanged(const TEString &propertyName);
    void Tick(float deltaTime, EntityManager *em = nullptr, EntityID ownerID = NullEntity);

    // Runtime playback controls
    void Play(AudioPlayMode mode = AudioPlayMode::Async, EntityManager *em = nullptr, EntityID ownerID = NullEntity);
    void Stop();
    void Pause();
    void Resume();
    bool IsPlaying() const;

    bool HasFiredPlayOnStart() const { return m_PlayOnStartFired; }
    void MarkPlayOnStartFired() { m_PlayOnStartFired = true; }
    void ResetPlayOnStart() { m_PlayOnStartFired = false; }
    const TEString &GetResolvedClipPath() const { return m_ResolvedClipPath; }
    const TEString &GetEffectiveBusName() const;

private:
    bool EnsureClipLoaded();

    AudioClipHandle m_ClipHandle = InvalidAudioClip;
    TEString m_ResolvedClipPath;
    TEString m_CueBusName;
    float32 m_CueVolume = 1.0f;
    float32 m_CuePitch = 1.0f;
    bool m_CueLoop = false;
    bool m_LoadedStream = false;
    bool m_WasPlaying = false;
    bool m_PlayOnStartFired = false;
};

