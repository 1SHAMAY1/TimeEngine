#pragma once

#include "../Graph/SoundGraphEvaluator.hpp"
#include "../Preprocessors/SoundGameplayTagFilter.hpp"
#include "Audio/AudioEngine.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEString.hpp"

class SoundGraphComponent : public TComponent
{
public:
    GENERATED_BODY(SoundGraphComponent)

    TE_PROPERTY(TEString, GraphAssetPath, "Sound Graph Asset", "")
    TE_PROPERTY(float, Volume, "Volume", 1.0f)
    TE_PROPERTY(bool, AutoPlay, "Auto Play", true)
    TE_PROPERTY(bool, Spatial, "2D Spatial Audio", true)

    SoundGraphComponent() = default;
    virtual ~SoundGraphComponent() = default;

    void OnInitialize() override
    {
        TComponent::OnInitialize();
        m_Evaluator = CreateRef<SoundGraphEvaluator>();
    }

    void Tick(float deltaTime) override
    {
        if (AutoPlay && m_Evaluator && m_Evaluator->GetGraph())
        {
            if (!SoundGameplayTagFilter::ShouldSynthesize())
                return;

            StereoAudioBlock stereo;
            m_Evaluator->ProcessBlock(stereo);

            float tagVol = SoundGameplayTagFilter::GetTagVolumeMultiplier();
            for (uint32_t i = 0; i < AUDIO_BLOCK_SIZE; ++i)
            {
                stereo.Left.Samples[i] *= Volume * tagVol;
            }

            // Stream to audio engine
            AudioEngine::SubmitPCMFrames(stereo.Left.Samples, AUDIO_BLOCK_SIZE,
                                         DEFAULT_SAMPLE_RATE, 1);
        }
    }

    void SetParameter(const TEString &paramName, float value)
    {
        if (m_Evaluator && m_Evaluator->GetGraph())
        {
            m_Evaluator->GetGraph()->SetParameterFloat(paramName, value);
        }
    }

    void TriggerNote(int midiNote, float velocity = 1.0f)
    {
        if (m_Evaluator)
            m_Evaluator->TriggerNote(midiNote, velocity);
    }

    void TriggerNoteOff()
    {
        if (m_Evaluator)
            m_Evaluator->TriggerNoteOff();
    }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TERef<SoundGraphEvaluator> m_Evaluator;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(SoundGraphComponent, "Sound Graph Component")
TE_REGISTER_PROPERTY(SoundGraphComponent, TEString, GraphAssetPath, "Sound Graph Asset")
TE_REGISTER_PROPERTY(SoundGraphComponent, float, Volume, "Volume")
TE_REGISTER_PROPERTY(SoundGraphComponent, bool, AutoPlay, "Auto Play")
TE_REGISTER_PROPERTY(SoundGraphComponent, bool, Spatial, "2D Spatial Audio")
#endif
