#pragma once

#include "../TTSAudioEngine.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS(Component, DisplayName = "TTS Audio Component")
class TTSAudioComponent : public TComponent
{
public:
    GENERATED_BODY(TTSAudioComponent)

    TE_PROPERTY(TEString, DefaultText, "Default Text", "Hello from TimeEngine!")
    TE_PROPERTY(float, Volume, "Volume", 1.0f)
    TE_PROPERTY(float, Pitch, "Pitch", 1.0f)
    TE_PROPERTY(float, Rate, "Speed / Rate", 1.0f)
    TE_PROPERTY(bool, AutoSpeakOnStart, "Auto Speak On Start", false)
    TE_PROPERTY(bool, EnableRichTextAcoustics, "Enable RichText Acoustics", true)
    TE_PROPERTY(TEString, VoiceOverride, "Voice Override", "")

    TTSAudioComponent() = default;
    virtual ~TTSAudioComponent() = default;

    void OnInitialize() override { TComponent::OnInitialize(); }

    void OnAttach() override
    {
        TComponent::OnAttach();
        if (AutoSpeakOnStart && !DefaultText.empty())
        {
            Speak(DefaultText);
        }
    }

    void Speak(const TEString &text = "")
    {
        TTSSpeakRequest req;
        req.Text = text.empty() ? DefaultText : text;
        req.Volume = Volume;
        req.Pitch = Pitch;
        req.Rate = Rate;
        req.EnableRichTextAcoustics = EnableRichTextAcoustics;
        req.VoiceOverride = VoiceOverride;
        req.Mode = TTSSpeakMode::Async;

        TTSAudioEngine::Get().Speak(req);
    }

    void Stop() { TTSAudioEngine::Get().StopAll(); }

    const char *GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_PRESET(TTSAudioComponent, "TTS Speaker", "Audio",
                   [](EntityID id, EntityManager *em) { em->AddComponent<TTSAudioComponent>(id); })
#endif
