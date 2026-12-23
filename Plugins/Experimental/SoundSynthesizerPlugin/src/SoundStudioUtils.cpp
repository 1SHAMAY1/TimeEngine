#include "PreRequisites.h"
#include "SoundStudioUtils.hpp"
#include "Log.h"

    static int32 s_NextSoundHandle = 1;

    int32 SoundStudioUtils::PlaySynth(const TEString &assetPath, const TEString &noteName, float32 velocity)
    {
        SoundSynthEngine engine;
        if (!engine.LoadFromFile(assetPath))
            return -1;
        engine.NoteOn(SoundScoreEngine::NoteNameToMidi(noteName), velocity);
        TE_CORE_INFO("SoundStudioUtils::PlaySynth('{}', '{}', vel={})", assetPath.c_str(), noteName.c_str(), velocity);
        return s_NextSoundHandle++;
    }

    int32 SoundStudioUtils::PlayScore(const TEString &assetPath, bool loop)
    {
        SoundScoreEngine score;
        if (!score.LoadFromFile(assetPath))
            return -1;
        TE_CORE_INFO("SoundStudioUtils::PlayScore('{}', loop={})", assetPath.c_str(), loop ? "true" : "false");
        return s_NextSoundHandle++;
    }

    void SoundStudioUtils::StopSound(int32 handle)
    {
        (void)handle;
    }

    void SoundStudioUtils::StopAllSounds()
    {
    }

    void SoundStudioUtils::SetSoundGain(int32 handle, float32 gain)
    {
        (void)handle;
        (void)gain;
    }

    void SoundStudioUtils::SetSoundPitch(int32 handle, float32 pitchScale)
    {
        (void)handle;
        (void)pitchScale;
    }

    void SoundStudioUtils::SetParamFloat(const TEString &collectionName, const TEString &paramName, float32 value)
    {
        SoundParamLibrary::Get().SetGlobalFloat(collectionName, paramName, value);
    }

    float32 SoundStudioUtils::GetParamFloat(const TEString &collectionName, const TEString &paramName)
    {
        return SoundParamLibrary::Get().GetGlobalFloat(collectionName, paramName, 0.0f);
    }

    void SoundStudioUtils::SetParamInt(const TEString &collectionName, const TEString &paramName, int32 value)
    {
        SoundParamLibrary::Get().GetOrCreateCollection(collectionName).Params.SetInt(paramName, value);
    }

    void SoundStudioUtils::SetParamBool(const TEString &collectionName, const TEString &paramName, bool value)
    {
        SoundParamLibrary::Get().GetOrCreateCollection(collectionName).Params.SetBool(paramName, value);
    }

    void SoundStudioUtils::FireTrigger(const TEString &collectionName, const TEString &triggerName)
    {
        SoundParamLibrary::Get().FireGlobalTrigger(collectionName, triggerName);
    }

    int32 SoundStudioUtils::NoteToMidi(const TEString &noteName)
    {
        return SoundScoreEngine::NoteNameToMidi(noteName);
    }

    float32 SoundStudioUtils::NoteToFreq(const TEString &noteName)
    {
        return SoundScoreEngine::NoteNameToFreq(noteName);
    }

    float32 SoundStudioUtils::MidiToFreq(int32 midiNote)
    {
        return SoundScoreEngine::MidiToFreq(midiNote);
    }

    float32 SoundStudioUtils::BeatsToSeconds(float32 beats, float32 bpm)
    {
        return SoundScoreEngine::BeatsToSeconds(beats, bpm);
    }

    bool SoundStudioUtils::BakeSynthToWav(const TEString &assetPath, const TEString &outWavPath,
                                          const TEString &noteName, float32 durationSec)
    {
        SoundSynthEngine engine;
        if (!engine.LoadFromFile(assetPath))
            return false;
        return engine.BakeNoteToWav(outWavPath, SoundScoreEngine::NoteNameToMidi(noteName), durationSec);
    }

    bool SoundStudioUtils::BakeScoreToWav(const TEString &assetPath, const TEString &outWavPath)
    {
        SoundScoreEngine score;
        if (!score.LoadFromFile(assetPath))
            return false;
        return score.BakeScoreToWav(outWavPath);
    }
