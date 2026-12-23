#pragma once

#include "SoundSequencer.hpp"

    class SoundStudioUtils
    {
    public:
        // Playback & Instance Control
        static int32 PlaySynth(const TEString &assetPath, const TEString &noteName, float32 velocity = 0.85f);
        static int32 PlayScore(const TEString &assetPath, bool loop = false);
        static void StopSound(int32 handle);
        static void StopAllSounds();
        static void SetSoundGain(int32 handle, float32 gain);
        static void SetSoundPitch(int32 handle, float32 pitchScale);

        // Parameter & Trigger Control (Runtime Adaptive Audio)
        static void SetParamFloat(const TEString &collectionName, const TEString &paramName, float32 value);
        static float32 GetParamFloat(const TEString &collectionName, const TEString &paramName);
        static void SetParamInt(const TEString &collectionName, const TEString &paramName, int32 value);
        static void SetParamBool(const TEString &collectionName, const TEString &paramName, bool value);
        static void FireTrigger(const TEString &collectionName, const TEString &triggerName);

        // Music Theory Helpers
        static int32 NoteToMidi(const TEString &noteName);
        static float32 NoteToFreq(const TEString &noteName);
        static float32 MidiToFreq(int32 midiNote);
        static float32 BeatsToSeconds(float32 beats, float32 bpm);

        // Offline Baking
        static bool BakeSynthToWav(const TEString &assetPath, const TEString &outWavPath, const TEString &noteName,
                                   float32 durationSec);
        static bool BakeScoreToWav(const TEString &assetPath, const TEString &outWavPath);
    };
