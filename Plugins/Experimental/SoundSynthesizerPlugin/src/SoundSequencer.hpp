#pragma once

#include "SoundDSP.hpp"

    class SoundScoreEngine
    {
    public:
        SoundScoreConfig Config;
        SoundParamContainer Params;

        static int32 NoteNameToMidi(const TEString &noteName);
        static float32 MidiToFreq(int32 midiNote);
        static float32 NoteNameToFreq(const TEString &noteName);
        static float32 BeatsToSeconds(float32 beats, float32 bpm);

        void Prepare(ESynthQualityTier tier);
        void AddTrack(const SoundTrackConfig &track);
        void AddNote(const TEString &trackName, const TEString &noteName, float32 startBeat, float32 durationBeats,
                     float32 velocity = 0.85f);
        void AddChord(const TEString &trackName, const TEArray<TEString> &noteNames, float32 startBeat,
                      float32 durationBeats, float32 velocity = 0.85f);
        void AddAutomation(const TEString &trackName, const TEString &paramName, float32 startBeat, float32 endBeat,
                           float32 startVal, float32 endVal);

        bool RenderScoreStereo(TEArray<float32> &outInterleaved, uint32 &outSampleRate);
        bool BakeScoreToWav(const TEString &wavPath);

        bool SaveToFile(const TEString &filePath) const;
        bool LoadFromFile(const TEString &filePath);

    private:
        SynthScalabilityProfile m_Profile;
        TEArray<SoundSynthEngine> m_TrackSynths;
    };
