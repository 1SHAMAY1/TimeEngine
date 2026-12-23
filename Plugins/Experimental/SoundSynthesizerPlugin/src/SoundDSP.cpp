#include "PreRequisites.h"
#include "SoundDSP.hpp"
#include "Utils/TEFileSystem.hpp"
#include <math.h>
#include <cstdio>
#include <cstdlib>

    static constexpr float32 kTwoPi = 6.28318530718f;
    static constexpr float32 kPi = 3.14159265359f;

    static TEString TrimDSP(const TEString &s)
    {
        size_t start = 0;
        while (start < s.Length() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n'))
            ++start;
        size_t end = s.Length();
        while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n'))
            --end;
        return s.Substr(start, end - start);
    }

    static float32 MidiToFreqInternal(int32 midi)
    {
        return 440.0f * powf(2.0f, static_cast<float32>(midi - 69) / 12.0f);
    }

    // ---- ADSREnvelope ----
    void ADSREnvelope::Trigger(float32 attackSec, float32 decaySec, float32 sustainLevel, float32 releaseSec,
                               uint32 sampleRate)
    {
        float32 sr = static_cast<float32>(sampleRate > 0 ? sampleRate : 44100);
        m_AttackRate = 1.0f / (sr * (attackSec > 0.001f ? attackSec : 0.001f));
        m_DecayRate = 1.0f / (sr * (decaySec > 0.001f ? decaySec : 0.001f));
        m_SustainLevel = sustainLevel < 0.0f ? 0.0f : (sustainLevel > 1.0f ? 1.0f : sustainLevel);
        m_ReleaseRate = 1.0f / (sr * (releaseSec > 0.002f ? releaseSec : 0.002f));
        m_Value = 0.0f;
        m_Stage = Stage::Attack;
    }

    void ADSREnvelope::ReleaseNote()
    {
        if (m_Stage != Stage::Idle)
            m_Stage = Stage::Release;
    }

    void ADSREnvelope::Reset()
    {
        m_Stage = Stage::Idle;
        m_Value = 0.0f;
    }

    float32 ADSREnvelope::Process()
    {
        switch (m_Stage)
        {
        case Stage::Attack:
            m_Value += m_AttackRate;
            if (m_Value >= 1.0f)
            {
                m_Value = 1.0f;
                m_Stage = Stage::Decay;
            }
            break;
        case Stage::Decay:
            m_Value -= m_DecayRate * (1.0f - m_SustainLevel);
            if (m_Value <= m_SustainLevel)
            {
                m_Value = m_SustainLevel;
                m_Stage = Stage::Sustain;
            }
            break;
        case Stage::Sustain:
            m_Value = m_SustainLevel;
            break;
        case Stage::Release:
            m_Value -= m_ReleaseRate * (m_SustainLevel > 0.05f ? m_SustainLevel : 0.25f);
            if (m_Value <= 0.0001f)
            {
                m_Value = 0.0f;
                m_Stage = Stage::Idle;
            }
            break;
        case Stage::Idle:
        default:
            m_Value = 0.0f;
            break;
        }
        return m_Value;
    }

    // ---- BiquadFilter ----
    void BiquadFilter::Reset()
    {
        m_Z1 = 0.0f;
        m_Z2 = 0.0f;
    }

    void BiquadFilter::Configure(EFilterType type, float32 cutoffHz, float32 q, uint32 sampleRate)
    {
        float32 sr = static_cast<float32>(sampleRate > 0 ? sampleRate : 44100);
        float32 fc = cutoffHz < 25.0f ? 25.0f : (cutoffHz > sr * 0.45f ? sr * 0.45f : cutoffHz);
        float32 qSafe = q < 0.2f ? 0.2f : (q > 12.0f ? 12.0f : q);
        float32 w0 = kTwoPi * fc / sr;
        float32 cosW0 = cosf(w0);
        float32 sinW0 = sinf(w0);
        float32 alpha = sinW0 / (2.0f * qSafe);

        float32 b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float32 a0 = 1.0f + alpha;
        float32 a1 = -2.0f * cosW0;
        float32 a2 = 1.0f - alpha;

        if (type == EFilterType::LowPass)
        {
            b0 = (1.0f - cosW0) * 0.5f;
            b1 = 1.0f - cosW0;
            b2 = (1.0f - cosW0) * 0.5f;
        }
        else if (type == EFilterType::HighPass)
        {
            b0 = (1.0f + cosW0) * 0.5f;
            b1 = -(1.0f + cosW0);
            b2 = (1.0f + cosW0) * 0.5f;
        }
        else if (type == EFilterType::BandPass)
        {
            b0 = alpha;
            b1 = 0.0f;
            b2 = -alpha;
        }
        else // Notch
        {
            b0 = 1.0f;
            b1 = -2.0f * cosW0;
            b2 = 1.0f;
        }

        float32 invA0 = 1.0f / a0;
        m_B0 = b0 * invA0;
        m_B1 = b1 * invA0;
        m_B2 = b2 * invA0;
        m_A1 = a1 * invA0;
        m_A2 = a2 * invA0;
    }

    float32 BiquadFilter::Process(float32 x)
    {
        float32 y = m_B0 * x + m_Z1;
        m_Z1 = m_B1 * x - m_A1 * y + m_Z2;
        m_Z2 = m_B2 * x - m_A2 * y;
        return y;
    }

    // ---- StereoDelayLine ----
    void StereoDelayLine::Allocate(uint32 maxSamples)
    {
        if (maxSamples < 64)
            maxSamples = 64;
        m_BufL.Resize(maxSamples);
        m_BufR.Resize(maxSamples);
        Clear();
    }

    void StereoDelayLine::Clear()
    {
        for (size_t i = 0; i < m_BufL.Size(); ++i)
        {
            m_BufL[i] = 0.0f;
            m_BufR[i] = 0.0f;
        }
        m_WritePos = 0;
    }

    StereoFrame StereoDelayLine::Process(StereoFrame in, float32 delaySamples, float32 feedback, float32 mix)
    {
        if (m_BufL.IsEmpty() || mix <= 0.0001f)
            return in;
        uint32 sz = static_cast<uint32>(m_BufL.Size());
        uint32 dL = static_cast<uint32>(delaySamples);
        if (dL < 1)
            dL = 1;
        if (dL >= sz)
            dL = sz - 1;
        uint32 dR = (dL * 3) / 4;
        if (dR < 1)
            dR = 1;

        uint32 readL = (m_WritePos + sz - dL) % sz;
        uint32 readR = (m_WritePos + sz - dR) % sz;
        float32 tapL = m_BufL[readL];
        float32 tapR = m_BufR[readR];

        float32 fb = feedback < 0.0f ? 0.0f : (feedback > 0.85f ? 0.85f : feedback);
        // Ping-pong cross-feedback
        m_BufL[m_WritePos] = in.L + tapR * fb;
        m_BufR[m_WritePos] = in.R + tapL * fb;
        m_WritePos = (m_WritePos + 1) % sz;

        StereoFrame out;
        out.L = in.L * (1.0f - mix) + tapL * mix;
        out.R = in.R * (1.0f - mix) + tapR * mix;
        return out;
    }

    // ---- CathedralReverb ----
    void CathedralReverb::Allocate(uint32 sampleRate)
    {
        float32 scale = static_cast<float32>(sampleRate) / 44100.0f;
        const uint32 baseLengths[kNumCombs] = { 1557, 1617, 1491, 1422 };
        for (uint32 i = 0; i < kNumCombs; ++i)
        {
            uint32 lenL = static_cast<uint32>(static_cast<float32>(baseLengths[i]) * scale);
            uint32 lenR = lenL + 23; // Stereo decorrelation offset
            if (lenL < 32)
                lenL = 32;
            if (lenR < 32)
                lenR = 32;
            m_CombL[i].Resize(lenL);
            m_CombR[i].Resize(lenR);
        }
        Clear();
    }

    void CathedralReverb::Clear()
    {
        for (uint32 i = 0; i < kNumCombs; ++i)
        {
            for (size_t j = 0; j < m_CombL[i].Size(); ++j)
                m_CombL[i][j] = 0.0f;
            for (size_t j = 0; j < m_CombR[i].Size(); ++j)
                m_CombR[i][j] = 0.0f;
            m_CombPos[i] = 0;
            m_CombFilterStoreL[i] = 0.0f;
            m_CombFilterStoreR[i] = 0.0f;
        }
    }

    StereoFrame CathedralReverb::Process(StereoFrame in, float32 roomSize, float32 damping, float32 mix,
                                         uint32 activeTaps)
    {
        if (mix <= 0.0001f || activeTaps == 0)
            return in;
        if (activeTaps > kNumCombs)
            activeTaps = kNumCombs;
        float32 fb = 0.70f + (roomSize < 0.0f ? 0.0f : (roomSize > 1.0f ? 1.0f : roomSize)) * 0.25f;
        float32 damp = damping < 0.0f ? 0.0f : (damping > 0.9f ? 0.9f : damping);
        float32 damp2 = 1.0f - damp;

        float32 wetL = 0.0f;
        float32 wetR = 0.0f;
        float32 inMono = (in.L + in.R) * 0.5f;

        for (uint32 i = 0; i < activeTaps; ++i)
        {
            uint32 szL = static_cast<uint32>(m_CombL[i].Size());
            uint32 szR = static_cast<uint32>(m_CombR[i].Size());
            if (szL == 0 || szR == 0)
                continue;
            uint32 pL = m_CombPos[i] % szL;
            uint32 pR = m_CombPos[i] % szR;

            float32 outL = m_CombL[i][pL];
            float32 outR = m_CombR[i][pR];
            m_CombFilterStoreL[i] = (outL * damp2) + (m_CombFilterStoreL[i] * damp);
            m_CombFilterStoreR[i] = (outR * damp2) + (m_CombFilterStoreR[i] * damp);
            m_CombL[i][pL] = inMono + (m_CombFilterStoreL[i] * fb);
            m_CombR[i][pR] = inMono + (m_CombFilterStoreR[i] * fb);

            wetL += outL;
            wetR += outR;
            m_CombPos[i]++;
        }

        float32 invTaps = 1.0f / static_cast<float32>(activeTaps);
        wetL *= invTaps;
        wetR *= invTaps;

        StereoFrame out;
        out.L = in.L * (1.0f - mix) + wetL * mix;
        out.R = in.R * (1.0f - mix) + wetR * mix;
        return out;
    }

    // ---- SoundSynthEngine ----
    SoundSynthEngine::SoundSynthEngine()
    {
        Prepare(Config.QualityTier);
    }

    void SoundSynthEngine::Prepare(ESynthQualityTier tier)
    {
        Config.QualityTier = tier;
        m_Profile = SynthScalabilityProfile::ForTier(tier);
        m_Voices.Resize(m_Profile.MaxVoices);
        for (size_t i = 0; i < m_Voices.Size(); ++i)
        {
            m_Voices[i].Active = false;
            m_Voices[i].AmpEnv.Reset();
            m_Voices[i].FilterEnv.Reset();
            m_Voices[i].FilterL.Reset();
            m_Voices[i].FilterR.Reset();
            m_Voices[i].KarplusBuf.Resize(1024);
        }
        m_Delay.Allocate(m_Profile.SampleRate * 2);
        m_Reverb.Allocate(m_Profile.SampleRate);
    }

    void SoundSynthEngine::NoteOn(int32 midiNote, float32 velocity)
    {
        if (m_Voices.IsEmpty())
            Prepare(Config.QualityTier);

        SynthVoice *slot = nullptr;
        for (size_t i = 0; i < m_Voices.Size(); ++i)
        {
            if (!m_Voices[i].Active)
            {
                slot = &m_Voices[i];
                break;
            }
        }
        if (!slot)
            slot = &m_Voices[0]; // Voice steal oldest

        slot->Active = true;
        slot->MidiNote = midiNote;
        slot->BaseFreq = MidiToFreqInternal(midiNote);
        slot->Velocity = velocity < 0.05f ? 0.05f : (velocity > 1.0f ? 1.0f : velocity);
        for (uint32 u = 0; u < 7; ++u)
            slot->Phases[u] = static_cast<float32>(u) * 0.137f;
        slot->ModPhase = 0.0f;
        slot->SubPhase = 0.0f;
        slot->LFOPhase = 0.0f;
        slot->AmpEnv.Trigger(Config.Attack, Config.Decay, Config.Sustain, Config.Release, m_Profile.SampleRate);
        slot->FilterEnv.Trigger(Config.Attack * 0.8f, Config.Decay * 1.2f, 0.35f, Config.Release, m_Profile.SampleRate);
        slot->FilterL.Reset();
        slot->FilterR.Reset();

        // Excite Karplus-Strong delay buffer with noise burst
        if (Config.EngineMode == ESynthEngineMode::KarplusStrong)
        {
            uint32 len = static_cast<uint32>(static_cast<float32>(m_Profile.SampleRate) /
                                             (slot->BaseFreq > 20.0f ? slot->BaseFreq : 20.0f));
            if (len < 16)
                len = 16;
            if (len > slot->KarplusBuf.Size())
                len = static_cast<uint32>(slot->KarplusBuf.Size());
            uint32 seed = 0x9E3779B9u ^ static_cast<uint32>(midiNote * 131);
            for (uint32 k = 0; k < len; ++k)
            {
                seed = seed * 1664525u + 1013904223u;
                float32 r = (static_cast<float32>(seed & 0xFFFFu) / 32768.0f) - 1.0f;
                slot->KarplusBuf[k] = r * slot->Velocity;
            }
            slot->KarplusPos = 0;
        }
    }

    void SoundSynthEngine::NoteOff(int32 midiNote)
    {
        for (size_t i = 0; i < m_Voices.Size(); ++i)
        {
            if (m_Voices[i].Active && m_Voices[i].MidiNote == midiNote)
            {
                m_Voices[i].AmpEnv.ReleaseNote();
                m_Voices[i].FilterEnv.ReleaseNote();
            }
        }
    }

    void SoundSynthEngine::AllNotesOff()
    {
        for (size_t i = 0; i < m_Voices.Size(); ++i)
        {
            m_Voices[i].Active = false;
            m_Voices[i].AmpEnv.Reset();
        }
    }

    uint32 SoundSynthEngine::GetActiveVoiceCount() const
    {
        uint32 c = 0;
        for (size_t i = 0; i < m_Voices.Size(); ++i)
        {
            if (m_Voices[i].Active)
                ++c;
        }
        return c;
    }

    float32 SoundSynthEngine::EvaluateWaveform(EOscWaveform wf, float32 phase, uint32 &noiseSeed,
                                               float32 &pinkState) const
    {
        switch (wf)
        {
        case EOscWaveform::Sine:
            return sinf(phase * kTwoPi);
        case EOscWaveform::Square:
            return phase < 0.5f ? 1.0f : -1.0f;
        case EOscWaveform::Sawtooth:
            return 2.0f * phase - 1.0f;
        case EOscWaveform::Triangle:
            return 1.0f - 4.0f * fabsf(phase - 0.5f);
        case EOscWaveform::WhiteNoise:
            noiseSeed = noiseSeed * 1664525u + 1013904223u;
            return (static_cast<float32>(noiseSeed & 0xFFFFu) / 32768.0f) - 1.0f;
        case EOscWaveform::PinkNoise:
            noiseSeed = noiseSeed * 1664525u + 1013904223u;
            pinkState = 0.96f * pinkState + 0.04f * ((static_cast<float32>(noiseSeed & 0xFFFFu) / 32768.0f) - 1.0f);
            return pinkState * 3.5f;
        default:
            return 2.0f * phase - 1.0f;
        }
    }

    float32 SoundSynthEngine::SoftLimit(float32 x) const
    {
        // Fast smooth saturation limiter in [-1, 1]
        return tanhf(x);
    }

    void SoundSynthEngine::RenderStereoInterleaved(TEArray<float32> &outInterleaved, uint32 numFrames)
    {
        if (outInterleaved.Size() < numFrames * 2)
            outInterleaved.Resize(numFrames * 2);

        const float32 sr = static_cast<float32>(m_Profile.SampleRate);
        const float32 invSr = 1.0f / sr;
        uint32 unisonCount = Config.UnisonVoices;
        if (unisonCount < 1)
            unisonCount = 1;
        if (unisonCount > m_Profile.MaxUnisonVoices)
            unisonCount = m_Profile.MaxUnisonVoices;
        const float32 invUnison = 1.0f / sqrtf(static_cast<float32>(unisonCount));

        // Additive Pipe Organ harmonic multipliers
        static constexpr float32 kOrganHarmonics[8] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 8.0f };

        for (uint32 f = 0; f < numFrames; ++f)
        {
            StereoFrame mix;

            for (size_t v = 0; v < m_Voices.Size(); ++v)
            {
                SynthVoice &voice = m_Voices[v];
                if (!voice.Active)
                    continue;

                float32 ampEnv = voice.AmpEnv.Process();
                if (!voice.AmpEnv.IsActive())
                {
                    voice.Active = false;
                    continue;
                }
                float32 fltEnv = voice.FilterEnv.Process();

                // LFO
                voice.LFOPhase += Config.LFORateHz * invSr;
                if (voice.LFOPhase >= 1.0f)
                    voice.LFOPhase -= 1.0f;
                float32 lfo = sinf(voice.LFOPhase * kTwoPi);

                float32 pitchMult = powf(2.0f, (lfo * Config.LFOPitchDepthCents) / 1200.0f);
                float32 freq = voice.BaseFreq * pitchMult;

                float32 sampleL = 0.0f;
                float32 sampleR = 0.0f;

                if (Config.EngineMode == ESynthEngineMode::Unison)
                {
                    for (uint32 u = 0; u < unisonCount; ++u)
                    {
                        float32 norm = (unisonCount > 1)
                                           ? (static_cast<float32>(u) / static_cast<float32>(unisonCount - 1)) * 2.0f - 1.0f
                                           : 0.0f;
                        float32 detune = powf(2.0f, (norm * Config.UnisonDetuneCents) / 1200.0f);
                        voice.Phases[u] += (freq * detune) * invSr;
                        if (voice.Phases[u] >= 1.0f)
                            voice.Phases[u] -= 1.0f;
                        float32 s = EvaluateWaveform(Config.Waveform, voice.Phases[u], voice.NoiseSeed, voice.PinkState);
                        float32 pan = norm * Config.StereoSpread;
                        sampleL += s * (0.5f - pan * 0.45f);
                        sampleR += s * (0.5f + pan * 0.45f);
                    }
                    sampleL *= invUnison;
                    sampleR *= invUnison;
                }
                else if (Config.EngineMode == ESynthEngineMode::FM)
                {
                    voice.ModPhase += (freq * Config.FMRatio) * invSr;
                    if (voice.ModPhase >= 1.0f)
                        voice.ModPhase -= 1.0f;
                    float32 mod = sinf(voice.ModPhase * kTwoPi) * Config.FMIndex * (0.3f + 0.7f * fltEnv);
                    voice.Phases[0] += freq * invSr;
                    if (voice.Phases[0] >= 1.0f)
                        voice.Phases[0] -= 1.0f;
                    float32 s = sinf(voice.Phases[0] * kTwoPi + mod);
                    sampleL = s;
                    sampleR = s;
                }
                else if (Config.EngineMode == ESynthEngineMode::Additive)
                {
                    voice.Phases[0] += freq * invSr;
                    if (voice.Phases[0] >= 1.0f)
                        voice.Phases[0] -= 1.0f;
                    float32 sum = 0.0f;
                    float32 normSum = 0.001f;
                    for (uint32 h = 0; h < 8; ++h)
                    {
                        float32 w = Config.Drawbars[h];
                        if (w > 0.001f)
                        {
                            sum += sinf(voice.Phases[0] * kOrganHarmonics[h] * kTwoPi) * w;
                            normSum += w;
                        }
                    }
                    float32 s = sum / normSum;
                    sampleL = s;
                    sampleR = s;
                }
                else // KarplusStrong
                {
                    uint32 len = static_cast<uint32>(sr / (freq > 20.0f ? freq : 20.0f));
                    if (len < 16)
                        len = 16;
                    if (len > voice.KarplusBuf.Size())
                        len = static_cast<uint32>(voice.KarplusBuf.Size());
                    uint32 p0 = voice.KarplusPos % len;
                    uint32 p1 = (voice.KarplusPos + 1) % len;
                    float32 s = 0.5f * (voice.KarplusBuf[p0] + voice.KarplusBuf[p1]) * 0.996f;
                    voice.KarplusBuf[p0] = s;
                    voice.KarplusPos = p1;
                    sampleL = s;
                    sampleR = s;
                }

                // Sub-oscillator
                if (Config.SubOscMix > 0.001f)
                {
                    float32 subFreq = freq * powf(2.0f, static_cast<float32>(Config.SubOscOctaveOffset));
                    voice.SubPhase += subFreq * invSr;
                    if (voice.SubPhase >= 1.0f)
                        voice.SubPhase -= 1.0f;
                    float32 sub = sinf(voice.SubPhase * kTwoPi) * Config.SubOscMix;
                    sampleL += sub;
                    sampleR += sub;
                }

                // Shaped Noise layer
                if (Config.NoiseMix > 0.001f)
                {
                    float32 n = EvaluateWaveform(EOscWaveform::PinkNoise, 0.0f, voice.NoiseSeed, voice.PinkState) *
                                Config.NoiseMix;
                    sampleL += n;
                    sampleR += n;
                }

                // Update filter every 16 frames for CPU efficiency
                if ((f & 15u) == 0u)
                {
                    float32 cutoff = Config.FilterCutoff + fltEnv * Config.FilterEnvAmount + lfo * Config.LFOFilterDepthHz;
                    voice.FilterL.Configure(Config.FilterType, cutoff, Config.FilterResonance, m_Profile.SampleRate);
                    voice.FilterR.Configure(Config.FilterType, cutoff, Config.FilterResonance, m_Profile.SampleRate);
                }

                sampleL = voice.FilterL.Process(sampleL);
                sampleR = voice.FilterR.Process(sampleR);

                if (Config.Drive > 0.01f)
                {
                    float32 driveGain = 1.0f + Config.Drive * 3.0f;
                    sampleL = tanhf(sampleL * driveGain);
                    sampleR = tanhf(sampleR * driveGain);
                }

                float32 gain = ampEnv * voice.Velocity;
                mix.L += sampleL * gain;
                mix.R += sampleR * gain;
            }

            // Stereo Chorus (lightweight stereo phase modulation)
            if (m_Profile.EnableChorus && Config.ChorusMix > 0.01f)
            {
                m_ChorusPhase += 0.65f * invSr;
                if (m_ChorusPhase >= 1.0f)
                    m_ChorusPhase -= 1.0f;
                float32 cMod = sinf(m_ChorusPhase * kTwoPi) * Config.ChorusMix * 0.25f;
                float32 l = mix.L * (1.0f - cMod) + mix.R * cMod;
                float32 r = mix.R * (1.0f + cMod) - mix.L * cMod;
                mix.L = l;
                mix.R = r;
            }

            // Stereo Ping-Pong Delay
            if (m_Profile.EnableDelay && Config.DelayMix > 0.001f)
            {
                mix = m_Delay.Process(mix, Config.DelayTimeSec * sr, Config.DelayFeedback, Config.DelayMix);
            }

            // Cathedral / Hall Reverb
            if (m_Profile.EnableReverb && Config.ReverbMix > 0.001f)
            {
                mix = m_Reverb.Process(mix, Config.ReverbRoomSize, Config.ReverbDamping, Config.ReverbMix,
                                       m_Profile.ReverbCombTaps);
            }

            // Master Gain + Soft Limiter
            outInterleaved[f * 2 + 0] = SoftLimit(mix.L * Config.MasterGain);
            outInterleaved[f * 2 + 1] = SoftLimit(mix.R * Config.MasterGain);
        }
    }

    bool SoundSynthEngine::SaveToFile(const TEString &filePath) const
    {
        TEString out = "SoundSynth: " + Config.Name + "\n";
        out += "EngineMode: " + TEString(SynthEngineModeToString(Config.EngineMode)) + "\n";
        out += "Waveform: " + TEString(OscWaveformToString(Config.Waveform)) + "\n";
        out += "UnisonVoices: " + TEString::FromInt(static_cast<int32>(Config.UnisonVoices)) + "\n";
        out += "UnisonDetuneCents: " + TEString::FromFloat(Config.UnisonDetuneCents) + "\n";
        out += "StereoSpread: " + TEString::FromFloat(Config.StereoSpread) + "\n";
        out += "FMRatio: " + TEString::FromFloat(Config.FMRatio) + "\n";
        out += "FMIndex: " + TEString::FromFloat(Config.FMIndex) + "\n";
        out += "SubOscMix: " + TEString::FromFloat(Config.SubOscMix) + "\n";
        out += "NoiseMix: " + TEString::FromFloat(Config.NoiseMix) + "\n";
        out += "Attack: " + TEString::FromFloat(Config.Attack) + "\n";
        out += "Decay: " + TEString::FromFloat(Config.Decay) + "\n";
        out += "Sustain: " + TEString::FromFloat(Config.Sustain) + "\n";
        out += "Release: " + TEString::FromFloat(Config.Release) + "\n";
        out += "FilterType: " + TEString(FilterTypeToString(Config.FilterType)) + "\n";
        out += "FilterCutoff: " + TEString::FromFloat(Config.FilterCutoff) + "\n";
        out += "FilterResonance: " + TEString::FromFloat(Config.FilterResonance) + "\n";
        out += "FilterEnvAmount: " + TEString::FromFloat(Config.FilterEnvAmount) + "\n";
        out += "Drive: " + TEString::FromFloat(Config.Drive) + "\n";
        out += "ChorusMix: " + TEString::FromFloat(Config.ChorusMix) + "\n";
        out += "DelayTimeSec: " + TEString::FromFloat(Config.DelayTimeSec) + "\n";
        out += "DelayFeedback: " + TEString::FromFloat(Config.DelayFeedback) + "\n";
        out += "DelayMix: " + TEString::FromFloat(Config.DelayMix) + "\n";
        out += "ReverbRoomSize: " + TEString::FromFloat(Config.ReverbRoomSize) + "\n";
        out += "ReverbDamping: " + TEString::FromFloat(Config.ReverbDamping) + "\n";
        out += "ReverbMix: " + TEString::FromFloat(Config.ReverbMix) + "\n";
        out += "MasterGain: " + TEString::FromFloat(Config.MasterGain) + "\n";
        if (!Config.TScriptSource.IsEmpty())
        {
            out += "---TSCRIPT---\n";
            out += Config.TScriptSource;
        }
        return TEFileSystem::WriteAllText(filePath, out);
    }

    bool SoundSynthEngine::LoadFromFile(const TEString &filePath)
    {
        if (!TEFileSystem::Exists(filePath))
            return false;
        bool inScript = false;
        TEString scriptAccum;
        TEFileSystem::ForEachLine(filePath, [&](const TEString &rawLine) -> bool {
            if (inScript)
            {
                scriptAccum += rawLine + "\n";
                return true;
            }
            TEString line = TrimDSP(rawLine);
            if (line == "---TSCRIPT---")
            {
                inScript = true;
                return true;
            }
            if (line.IsEmpty() || line.StartsWith("//") || line.StartsWith("#"))
                return true;
            size_t colon = line.Find(":");
            if (colon == TEString::npos)
                return true;
            TEString key = TrimDSP(line.Substr(0, colon));
            TEString val = TrimDSP(line.Substr(colon + 1));

            if (key == "SoundSynth")
                Config.Name = val;
            else if (key == "EngineMode")
                Config.EngineMode = StringToSynthEngineMode(val);
            else if (key == "Waveform")
                Config.Waveform = StringToOscWaveform(val);
            else if (key == "UnisonVoices")
                Config.UnisonVoices = static_cast<uint32>(atoi(val.c_str()));
            else if (key == "UnisonDetuneCents")
                Config.UnisonDetuneCents = static_cast<float32>(atof(val.c_str()));
            else if (key == "StereoSpread")
                Config.StereoSpread = static_cast<float32>(atof(val.c_str()));
            else if (key == "FMRatio")
                Config.FMRatio = static_cast<float32>(atof(val.c_str()));
            else if (key == "FMIndex")
                Config.FMIndex = static_cast<float32>(atof(val.c_str()));
            else if (key == "SubOscMix")
                Config.SubOscMix = static_cast<float32>(atof(val.c_str()));
            else if (key == "NoiseMix")
                Config.NoiseMix = static_cast<float32>(atof(val.c_str()));
            else if (key == "Attack")
                Config.Attack = static_cast<float32>(atof(val.c_str()));
            else if (key == "Decay")
                Config.Decay = static_cast<float32>(atof(val.c_str()));
            else if (key == "Sustain")
                Config.Sustain = static_cast<float32>(atof(val.c_str()));
            else if (key == "Release")
                Config.Release = static_cast<float32>(atof(val.c_str()));
            else if (key == "FilterType")
                Config.FilterType = StringToFilterType(val);
            else if (key == "FilterCutoff")
                Config.FilterCutoff = static_cast<float32>(atof(val.c_str()));
            else if (key == "FilterResonance")
                Config.FilterResonance = static_cast<float32>(atof(val.c_str()));
            else if (key == "FilterEnvAmount")
                Config.FilterEnvAmount = static_cast<float32>(atof(val.c_str()));
            else if (key == "Drive")
                Config.Drive = static_cast<float32>(atof(val.c_str()));
            else if (key == "ChorusMix")
                Config.ChorusMix = static_cast<float32>(atof(val.c_str()));
            else if (key == "DelayTimeSec")
                Config.DelayTimeSec = static_cast<float32>(atof(val.c_str()));
            else if (key == "DelayFeedback")
                Config.DelayFeedback = static_cast<float32>(atof(val.c_str()));
            else if (key == "DelayMix")
                Config.DelayMix = static_cast<float32>(atof(val.c_str()));
            else if (key == "ReverbRoomSize")
                Config.ReverbRoomSize = static_cast<float32>(atof(val.c_str()));
            else if (key == "ReverbDamping")
                Config.ReverbDamping = static_cast<float32>(atof(val.c_str()));
            else if (key == "ReverbMix")
                Config.ReverbMix = static_cast<float32>(atof(val.c_str()));
            else if (key == "MasterGain")
                Config.MasterGain = static_cast<float32>(atof(val.c_str()));
            return true;
        });
        Config.TScriptSource = scriptAccum;
        return true;
    }

    bool SoundSynthEngine::WriteStereoWav16(const TEString &filePath, const TEArray<float32> &interleaved,
                                            uint32 sampleRate)
    {
        FILE *fp = fopen(filePath.c_str(), "wb");
        if (!fp)
            return false;

        const uint16 numChannels = 2;
        const uint16 bitsPerSample = 16;
        const uint32 numSamples = static_cast<uint32>(interleaved.Size());
        const uint32 dataBytes = numSamples * sizeof(int16);
        const uint32 riffSize = 36 + dataBytes;
        const uint32 fmtSize = 16;
        const uint16 audioFormat = 1; // PCM
        const uint32 byteRate = sampleRate * numChannels * (bitsPerSample / 8);
        const uint16 blockAlign = numChannels * (bitsPerSample / 8);

        fwrite("RIFF", 1, 4, fp);
        fwrite(&riffSize, 4, 1, fp);
        fwrite("WAVE", 1, 4, fp);
        fwrite("fmt ", 1, 4, fp);
        fwrite(&fmtSize, 4, 1, fp);
        fwrite(&audioFormat, 2, 1, fp);
        fwrite(&numChannels, 2, 1, fp);
        fwrite(&sampleRate, 4, 1, fp);
        fwrite(&byteRate, 4, 1, fp);
        fwrite(&blockAlign, 2, 1, fp);
        fwrite(&bitsPerSample, 2, 1, fp);
        fwrite("data", 1, 4, fp);
        fwrite(&dataBytes, 4, 1, fp);

        TEArray<int16> pcm;
        pcm.Resize(numSamples);
        for (uint32 i = 0; i < numSamples; ++i)
        {
            float32 s = interleaved[i];
            if (s < -1.0f)
                s = -1.0f;
            if (s > 1.0f)
                s = 1.0f;
            pcm[i] = static_cast<int16>(s * 32767.0f);
        }
        if (numSamples > 0)
            fwrite(pcm.Data(), sizeof(int16), numSamples, fp);
        fclose(fp);
        return true;
    }

    bool SoundSynthEngine::BakeNoteToWav(const TEString &filePath, int32 midiNote, float32 durationSec)
    {
        if (durationSec < 0.05f)
            durationSec = 0.05f;
        uint32 totalFrames = static_cast<uint32>(durationSec * static_cast<float32>(m_Profile.SampleRate));
        uint32 releaseFrame = static_cast<uint32>(static_cast<float32>(totalFrames) * 0.7f);
        AllNotesOff();
        NoteOn(midiNote, 0.9f);

        TEArray<float32> fullBuf;
        fullBuf.Resize(totalFrames * 2);
        TEArray<float32> chunk;
        chunk.Resize(512 * 2);

        uint32 rendered = 0;
        bool released = false;
        while (rendered < totalFrames)
        {
            uint32 n = totalFrames - rendered;
            if (n > 512)
                n = 512;
            if (!released && rendered >= releaseFrame)
            {
                NoteOff(midiNote);
                released = true;
            }
            RenderStereoInterleaved(chunk, n);
            for (uint32 i = 0; i < n * 2; ++i)
                fullBuf[rendered * 2 + i] = chunk[i];
            rendered += n;
        }
        return WriteStereoWav16(filePath, fullBuf, m_Profile.SampleRate);
    }
