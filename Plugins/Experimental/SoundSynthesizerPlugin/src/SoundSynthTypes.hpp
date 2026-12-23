#pragma once

#include "PreRequisites.h"

    enum class ESynthEngineMode : uint8
    {
        Unison = 0,
        FM,
        Additive,
        KarplusStrong
    };

    enum class EOscWaveform : uint8
    {
        Sine = 0,
        Square,
        Sawtooth,
        Triangle,
        WhiteNoise,
        PinkNoise
    };

    enum class EFilterType : uint8
    {
        LowPass = 0,
        HighPass,
        BandPass,
        Notch
    };

    enum class ESynthQualityTier : uint8
    {
        Low = 0, // Potato PC
        Medium,
        High,
        Ultra,
        Auto
    };

    enum class ESoundParamType : uint8
    {
        Float = 0,
        Int,
        Bool,
        String,
        Trigger
    };

    struct SynthScalabilityProfile
    {
        uint32 SampleRate = 44100;
        uint32 MaxVoices = 16;
        uint32 MaxUnisonVoices = 3;
        bool EnableChorus = true;
        bool EnableDelay = true;
        bool EnableReverb = true;
        uint32 ReverbCombTaps = 4;

        static SynthScalabilityProfile ForTier(ESynthQualityTier tier)
        {
            SynthScalabilityProfile p;
            if (tier == ESynthQualityTier::Auto)
            {
                tier = ESynthQualityTier::High;
            }
            switch (tier)
            {
            case ESynthQualityTier::Low:
                p.SampleRate = 22050;
                p.MaxVoices = 8;
                p.MaxUnisonVoices = 1;
                p.EnableChorus = false;
                p.EnableDelay = false;
                p.EnableReverb = true;
                p.ReverbCombTaps = 2;
                break;
            case ESynthQualityTier::Medium:
                p.SampleRate = 44100;
                p.MaxVoices = 16;
                p.MaxUnisonVoices = 3;
                p.EnableChorus = false;
                p.EnableDelay = true;
                p.EnableReverb = true;
                p.ReverbCombTaps = 3;
                break;
            case ESynthQualityTier::High:
                p.SampleRate = 44100;
                p.MaxVoices = 32;
                p.MaxUnisonVoices = 5;
                p.EnableChorus = true;
                p.EnableDelay = true;
                p.EnableReverb = true;
                p.ReverbCombTaps = 4;
                break;
            case ESynthQualityTier::Ultra:
            default:
                p.SampleRate = 48000;
                p.MaxVoices = 64;
                p.MaxUnisonVoices = 7;
                p.EnableChorus = true;
                p.EnableDelay = true;
                p.EnableReverb = true;
                p.ReverbCombTaps = 4;
                break;
            }
            return p;
        }
    };

    struct SoundParamEntry
    {
        TEString Name;
        ESoundParamType Type = ESoundParamType::Float;
        float32 FloatValue = 0.0f;
        int32 IntValue = 0;
        bool BoolValue = false;
        TEString StringValue;
        bool TriggerFired = false;
        uint32 TriggerCount = 0;
    };

    struct SoundParamBinding
    {
        TEString SourceParam;
        TEString TargetPath; // e.g., "FilterCutoff" or "Brass.Gain"
        float32 OutMin = 0.0f;
        float32 OutMax = 1.0f;
    };

    struct SoundSynthConfig
    {
        TEString Name = "UntitledSynth";
        ESynthEngineMode EngineMode = ESynthEngineMode::Unison;
        EOscWaveform Waveform = EOscWaveform::Sawtooth;
        ESynthQualityTier QualityTier = ESynthQualityTier::High;

        // Unison / SuperSaw
        uint32 UnisonVoices = 5;
        float32 UnisonDetuneCents = 14.0f;
        float32 StereoSpread = 0.75f;

        // FM Synthesis
        float32 FMRatio = 2.0f;
        float32 FMIndex = 2.5f;

        // Additive Pipe Organ (8 harmonic drawbars: 16', 8', 5-1/3', 4', 2-2/3', 2', 1-3/5', 1')
        float32 Drawbars[8] = { 0.8f, 1.0f, 0.4f, 0.7f, 0.25f, 0.45f, 0.15f, 0.3f };

        // Sub-Oscillator & Noise
        float32 SubOscMix = 0.25f;
        int32 SubOscOctaveOffset = -1;
        float32 NoiseMix = 0.02f;

        // Amp ADSR (seconds)
        float32 Attack = 0.08f;
        float32 Decay = 0.25f;
        float32 Sustain = 0.80f;
        float32 Release = 0.45f;

        // Filter & Saturation
        EFilterType FilterType = EFilterType::LowPass;
        float32 FilterCutoff = 3200.0f;
        float32 FilterResonance = 0.75f;
        float32 FilterEnvAmount = 1200.0f;
        float32 Drive = 0.15f;

        // LFO Modulation
        float32 LFORateHz = 4.5f;
        float32 LFOPitchDepthCents = 0.0f;
        float32 LFOFilterDepthHz = 0.0f;

        // Stereo Insert FX
        float32 ChorusMix = 0.20f;
        float32 DelayTimeSec = 0.28f;
        float32 DelayFeedback = 0.30f;
        float32 DelayMix = 0.15f;
        float32 ReverbRoomSize = 0.82f;
        float32 ReverbDamping = 0.35f;
        float32 ReverbMix = 0.35f;
        float32 MasterGain = 0.80f;

        TEString TScriptSource;
    };

    struct SoundTrackConfig
    {
        TEString TrackName = "Track1";
        TEString InstrumentAssetPath;
        float32 Gain = 0.85f;
        float32 Pan = 0.0f; // -1.0 Left .. +1.0 Right
        float32 ReverbSend = 0.35f;
        bool Muted = false;
        bool Solo = false;
    };

    struct SoundScoreEvent
    {
        TEString TrackName;
        int32 MidiNote = 60;
        float32 StartBeat = 0.0f;
        float32 DurationBeats = 1.0f;
        float32 Velocity = 0.8f;
    };

    struct SoundScoreAutomation
    {
        TEString TrackName;
        TEString ParamName;
        float32 StartBeat = 0.0f;
        float32 EndBeat = 4.0f;
        float32 StartValue = 0.0f;
        float32 EndValue = 1.0f;
    };

    struct SoundScoreConfig
    {
        TEString Name = "UntitledScore";
        float32 BPM = 72.0f;
        int32 TimeSigNumerator = 4;
        int32 TimeSigDenominator = 4;
        TEString MusicalKey = "A Minor";
        float32 DurationBeats = 32.0f;
        ESynthQualityTier QualityTier = ESynthQualityTier::High;
        TEArray<SoundTrackConfig> Tracks;
        TEArray<SoundScoreEvent> Events;
        TEArray<SoundScoreAutomation> Automations;
        TEString TScriptSource;
    };

    inline const char *SynthEngineModeToString(ESynthEngineMode mode)
    {
        switch (mode)
        {
        case ESynthEngineMode::Unison:
            return "Unison";
        case ESynthEngineMode::FM:
            return "FM";
        case ESynthEngineMode::Additive:
            return "Additive";
        case ESynthEngineMode::KarplusStrong:
            return "KarplusStrong";
        default:
            return "Unison";
        }
    }

    inline ESynthEngineMode StringToSynthEngineMode(const TEString &s)
    {
        if (s == "FM")
            return ESynthEngineMode::FM;
        if (s == "Additive")
            return ESynthEngineMode::Additive;
        if (s == "KarplusStrong")
            return ESynthEngineMode::KarplusStrong;
        return ESynthEngineMode::Unison;
    }

    inline const char *OscWaveformToString(EOscWaveform w)
    {
        switch (w)
        {
        case EOscWaveform::Sine:
            return "Sine";
        case EOscWaveform::Square:
            return "Square";
        case EOscWaveform::Sawtooth:
            return "Sawtooth";
        case EOscWaveform::Triangle:
            return "Triangle";
        case EOscWaveform::WhiteNoise:
            return "WhiteNoise";
        case EOscWaveform::PinkNoise:
            return "PinkNoise";
        default:
            return "Sawtooth";
        }
    }

    inline EOscWaveform StringToOscWaveform(const TEString &s)
    {
        if (s == "Sine")
            return EOscWaveform::Sine;
        if (s == "Square")
            return EOscWaveform::Square;
        if (s == "Triangle")
            return EOscWaveform::Triangle;
        if (s == "WhiteNoise")
            return EOscWaveform::WhiteNoise;
        if (s == "PinkNoise")
            return EOscWaveform::PinkNoise;
        return EOscWaveform::Sawtooth;
    }

    inline const char *FilterTypeToString(EFilterType f)
    {
        switch (f)
        {
        case EFilterType::LowPass:
            return "LowPass";
        case EFilterType::HighPass:
            return "HighPass";
        case EFilterType::BandPass:
            return "BandPass";
        case EFilterType::Notch:
            return "Notch";
        default:
            return "LowPass";
        }
    }

    inline EFilterType StringToFilterType(const TEString &s)
    {
        if (s == "HighPass")
            return EFilterType::HighPass;
        if (s == "BandPass")
            return EFilterType::BandPass;
        if (s == "Notch")
            return EFilterType::Notch;
        return EFilterType::LowPass;
    }

    inline const char *SoundParamTypeToString(ESoundParamType t)
    {
        switch (t)
        {
        case ESoundParamType::Float:
            return "Float";
        case ESoundParamType::Int:
            return "Int";
        case ESoundParamType::Bool:
            return "Bool";
        case ESoundParamType::String:
            return "String";
        case ESoundParamType::Trigger:
            return "Trigger";
        default:
            return "Float";
        }
    }

    inline ESoundParamType StringToSoundParamType(const TEString &s)
    {
        if (s == "Int")
            return ESoundParamType::Int;
        if (s == "Bool")
            return ESoundParamType::Bool;
        if (s == "String")
            return ESoundParamType::String;
        if (s == "Trigger")
            return ESoundParamType::Trigger;
        return ESoundParamType::Float;
    }
