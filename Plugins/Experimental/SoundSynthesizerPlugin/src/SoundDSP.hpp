#pragma once

#include "SoundParamContainer.hpp"
#include "SoundSynthTypes.hpp"

    struct StereoFrame
    {
        float32 L = 0.0f;
        float32 R = 0.0f;
    };

    class ADSREnvelope
    {
    public:
        enum class Stage : uint8
        {
            Idle = 0,
            Attack,
            Decay,
            Sustain,
            Release
        };

        void Trigger(float32 attackSec, float32 decaySec, float32 sustainLevel, float32 releaseSec, uint32 sampleRate);
        void ReleaseNote();
        void Reset();
        float32 Process();
        bool IsActive() const { return m_Stage != Stage::Idle; }

    private:
        Stage m_Stage = Stage::Idle;
        float32 m_Value = 0.0f;
        float32 m_AttackRate = 0.01f;
        float32 m_DecayRate = 0.01f;
        float32 m_SustainLevel = 0.8f;
        float32 m_ReleaseRate = 0.01f;
    };

    class BiquadFilter
    {
    public:
        void Reset();
        void Configure(EFilterType type, float32 cutoffHz, float32 q, uint32 sampleRate);
        float32 Process(float32 x);

    private:
        float32 m_B0 = 1.0f, m_B1 = 0.0f, m_B2 = 0.0f;
        float32 m_A1 = 0.0f, m_A2 = 0.0f;
        float32 m_Z1 = 0.0f, m_Z2 = 0.0f;
    };

    class StereoDelayLine
    {
    public:
        void Allocate(uint32 maxSamples);
        void Clear();
        StereoFrame Process(StereoFrame in, float32 delaySamples, float32 feedback, float32 mix);

    private:
        TEArray<float32> m_BufL;
        TEArray<float32> m_BufR;
        uint32 m_WritePos = 0;
    };

    class CathedralReverb
    {
    public:
        void Allocate(uint32 sampleRate);
        void Clear();
        StereoFrame Process(StereoFrame in, float32 roomSize, float32 damping, float32 mix, uint32 activeTaps);

    private:
        static constexpr uint32 kNumCombs = 4;
        TEArray<float32> m_CombL[kNumCombs];
        TEArray<float32> m_CombR[kNumCombs];
        uint32 m_CombPos[kNumCombs] = { 0, 0, 0, 0 };
        float32 m_CombFilterStoreL[kNumCombs] = { 0.0f, 0.0f, 0.0f, 0.0f };
        float32 m_CombFilterStoreR[kNumCombs] = { 0.0f, 0.0f, 0.0f, 0.0f };
    };

    struct SynthVoice
    {
        bool Active = false;
        int32 MidiNote = 60;
        float32 BaseFreq = 261.63f;
        float32 Velocity = 0.8f;
        float32 Phases[7] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        float32 ModPhase = 0.0f;
        float32 SubPhase = 0.0f;
        float32 LFOPhase = 0.0f;
        uint32 NoiseSeed = 0x12345678u;
        float32 PinkState = 0.0f;
        TEArray<float32> KarplusBuf;
        uint32 KarplusPos = 0;
        ADSREnvelope AmpEnv;
        ADSREnvelope FilterEnv;
        BiquadFilter FilterL;
        BiquadFilter FilterR;
    };

    class SoundSynthEngine
    {
    public:
        SoundSynthConfig Config;
        SoundParamContainer Params;

        SoundSynthEngine();

        void Prepare(ESynthQualityTier tier);
        void NoteOn(int32 midiNote, float32 velocity = 0.85f);
        void NoteOff(int32 midiNote);
        void AllNotesOff();

        // Zero-allocation stereo render into pre-sized interleaved L/R buffer (size = numFrames * 2)
        void RenderStereoInterleaved(TEArray<float32> &outInterleaved, uint32 numFrames);

        uint32 GetActiveVoiceCount() const;
        uint32 GetSampleRate() const { return m_Profile.SampleRate; }
        const SynthScalabilityProfile &GetProfile() const { return m_Profile; }

        bool SaveToFile(const TEString &filePath) const;
        bool LoadFromFile(const TEString &filePath);

        static bool WriteStereoWav16(const TEString &filePath, const TEArray<float32> &interleaved, uint32 sampleRate);
        bool BakeNoteToWav(const TEString &filePath, int32 midiNote, float32 durationSec);

    private:
        float32 EvaluateWaveform(EOscWaveform wf, float32 phase, uint32 &noiseSeed, float32 &pinkState) const;
        float32 SoftLimit(float32 x) const;

        SynthScalabilityProfile m_Profile;
        TEArray<SynthVoice> m_Voices;
        StereoDelayLine m_Delay;
        CathedralReverb m_Reverb;
        float32 m_ChorusPhase = 0.0f;
    };
