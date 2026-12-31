#pragma once

#include "../TTSAudioEngine.hpp"
#include "ComponentRegistry.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS(Component, DisplayName = "TTS Audio Component", Category = "Audio", IconKey = "Assets/Core/AudioIcon")
class TTSAudioComponent
{
public:
    GENERATED_BODY(TTSAudioComponent)

    TE_PROPERTY(DisplayName = "Default Text")
    TEString DefaultText = "Hello from TimeEngine!";
    TE_PROPERTY(DisplayName = "Volume")
    float Volume = 1.0f;
    TE_PROPERTY(DisplayName = "Pitch")
    float Pitch = 1.0f;
    TE_PROPERTY(DisplayName = "Speed / Rate")
    float Rate = 1.0f;
    TE_PROPERTY(DisplayName = "Auto Speak On Start")
    bool AutoSpeakOnStart = false;
    TE_PROPERTY(DisplayName = "Enable RichText Acoustics")
    bool EnableRichTextAcoustics = true;
    TE_PROPERTY(DisplayName = "Voice Override")
    TEString VoiceOverride = "";

    TTSAudioComponent() = default;
    ~TTSAudioComponent() = default;

    void OnInitialize() {}

    void OnAttach()
    {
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
};

