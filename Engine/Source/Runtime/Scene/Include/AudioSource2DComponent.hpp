#pragma once

#include "Audio/AudioEngine.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEString.hpp"

class TE_API AudioSource2DComponent : public TComponent
{
public:
    GENERATED_BODY(AudioSource2DComponent)

    TE_PROPERTY(TEString, ClipPath, "Audio Clip Path", "")
    TE_PROPERTY(TEString, BusName, "Audio Bus", "SFX")
    TE_PROPERTY(float, Volume, "Volume", 1.0f)
    TE_PROPERTY(float, Pitch, "Pitch", 1.0f)
    TE_PROPERTY(float, Pan, "Pan", 0.0f)
    TE_PROPERTY(bool, Loop, "Loop", false)
    TE_PROPERTY(bool, PlayOnStart, "Play On Start", false)
    TE_PROPERTY(bool, Spatial, "2D Spatial Audio", true)
    TE_PROPERTY(float, MinDistance, "Min Distance", 1.0f)
    TE_PROPERTY(float, MaxDistance, "Max Distance", 50.0f)
    TE_PROPERTY(float, RollOff, "Roll-Off Factor", 1.0f)

    AudioSource2DComponent() = default;
    virtual ~AudioSource2DComponent();

    void OnInitialize() override;
    void OnAttach() override;
    void OnDetach() override;
    void OnPropertyChanged(const TEString &propertyName) override;
    void Tick(float deltaTime) override;

    // Runtime playback controls
    void Play(AudioPlayMode mode = AudioPlayMode::Async);
    void Stop();
    void Pause();
    void Resume();
    bool IsPlaying() const;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    AudioClipHandle m_ClipHandle = InvalidAudioClip;
    bool m_WasPlaying = false;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(AudioSource2DComponent, "Audio Source 2D Component")
TE_REGISTER_PROPERTY(AudioSource2DComponent, TEString, ClipPath, "Audio Clip Path")
TE_REGISTER_PROPERTY(AudioSource2DComponent, TEString, BusName, "Audio Bus")
TE_REGISTER_PROPERTY(AudioSource2DComponent, float, Volume, "Volume")
TE_REGISTER_PROPERTY(AudioSource2DComponent, float, Pitch, "Pitch")
TE_REGISTER_PROPERTY(AudioSource2DComponent, float, Pan, "Pan")
TE_REGISTER_PROPERTY(AudioSource2DComponent, bool, Loop, "Loop")
TE_REGISTER_PROPERTY(AudioSource2DComponent, bool, PlayOnStart, "Play On Start")
TE_REGISTER_PROPERTY(AudioSource2DComponent, bool, Spatial, "2D Spatial Audio")
TE_REGISTER_PROPERTY(AudioSource2DComponent, float, MinDistance, "Min Distance")
TE_REGISTER_PROPERTY(AudioSource2DComponent, float, MaxDistance, "Max Distance")
TE_REGISTER_PROPERTY(AudioSource2DComponent, float, RollOff, "Roll-Off Factor")
TE_REGISTER_PRESET(AudioSource2DComponent, "Audio Source 2D", "Audio",
                  [](EntityID id, EntityManager *em) { em->AddComponent<AudioSource2DComponent>(id); })
#endif
