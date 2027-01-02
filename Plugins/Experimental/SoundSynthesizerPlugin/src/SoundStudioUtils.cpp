#include "PreRequisites.h"
#include "SoundStudioUtils.hpp"
#include "Audio/AudioEngine.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Log.h"
#include "MathUtils.hpp"

struct ActiveStudioSound
{
    TEString BusName = "SFX";
    float32 Gain = 1.0f;
    float32 PitchScale = 1.0f;
};

static int32 s_NextSoundHandle = 1;
static TEMap<int32, ActiveStudioSound> &GetActiveStudioSounds()
{
    static TEMap<int32, ActiveStudioSound> s_Sounds;
    return s_Sounds;
}

int32 SoundStudioUtils::PlaySynth(const TEString &assetPath, const TEString &noteName, float32 velocity)
{
    const TEString resolvedPath = AudioEngine::FindExistingAudioPath(assetPath);
    SoundSynthEngine engine;
    if (!engine.LoadFromFile(resolvedPath))
        return -1;
    engine.Prepare(engine.Config.QualityTier);

    const uint32 sr = engine.GetSampleRate();
    const float32 noteHoldSec = Max(0.15f, engine.Config.Attack + engine.Config.Decay + 0.35f);
    const float32 totalSec = Min(4.0f, noteHoldSec + engine.Config.Release);
    const uint32 totalFrames = Max<uint32>(512, static_cast<uint32>(totalSec * static_cast<float32>(sr)));
    const uint32 releaseFrame = static_cast<uint32>(noteHoldSec * static_cast<float32>(sr));

    engine.NoteOn(SoundScoreEngine::NoteNameToMidi(noteName), Clamp(velocity, 0.0f, 1.0f));
    TEArray<float32> buf;
    buf.Resize(static_cast<size_t>(totalFrames) * 2);
    TEArray<float32> chunk;
    chunk.Resize(512 * 2);
    uint32 rendered = 0;
    bool released = false;
    while (rendered < totalFrames)
    {
        uint32 n = Min<uint32>(512, totalFrames - rendered);
        if (!released && rendered >= releaseFrame)
        {
            engine.NoteOff(SoundScoreEngine::NoteNameToMidi(noteName));
            released = true;
        }
        engine.RenderStereoInterleaved(chunk, n);
        for (uint32 i = 0; i < n * 2; ++i)
            buf[rendered * 2 + i] = chunk[i];
        rendered += n;
    }

    if (!AudioEngine::IsInitialized())
        AudioEngine::Initialize();
    AudioEngine::SubmitPCMFramesForBus(buf.Data(), totalFrames, sr, 2, "SFX");

    int32 handle = s_NextSoundHandle++;
    GetActiveStudioSounds()[handle] = {"SFX", 1.0f, 1.0f};
    TE_CORE_INFO("SoundStudioUtils::PlaySynth('{}', '{}', vel={}) -> handle {}", resolvedPath.c_str(), noteName.c_str(),
                 velocity, handle);
    return handle;
}

int32 SoundStudioUtils::PlayScore(const TEString &assetPath, bool loop)
{
    (void)loop;
    const TEString resolvedPath = AudioEngine::FindExistingAudioPath(assetPath);
    SoundScoreEngine score;
    if (!score.LoadFromFile(resolvedPath))
        return -1;

    TEArray<float32> stereo;
    uint32 sr = 44100;
    if (!score.RenderScoreStereo(stereo, sr) || stereo.IsEmpty())
        return -1;

    if (!AudioEngine::IsInitialized())
        AudioEngine::Initialize();
    AudioEngine::SubmitPCMFramesForBus(stereo.Data(), stereo.Size() / 2, sr, 2, "Music");

    int32 handle = s_NextSoundHandle++;
    GetActiveStudioSounds()[handle] = {"Music", 1.0f, 1.0f};
    TE_CORE_INFO("SoundStudioUtils::PlayScore('{}', loop={}) -> handle {}", resolvedPath.c_str(),
                 loop ? "true" : "false", handle);
    return handle;
}

void SoundStudioUtils::StopSound(int32 handle)
{
    auto &map = GetActiveStudioSounds();
    if (ActiveStudioSound *snd = map.Find(handle))
    {
        AudioEngine::StopBus(snd->BusName);
        map.Remove(handle);
    }
}

void SoundStudioUtils::StopAllSounds()
{
    GetActiveStudioSounds().Clear();
    AudioEngine::StopAll();
}

void SoundStudioUtils::SetSoundGain(int32 handle, float32 gain)
{
    if (ActiveStudioSound *snd = GetActiveStudioSounds().Find(handle))
    {
        snd->Gain = Clamp(gain, 0.0f, 2.0f);
        AudioEngine::SetBusVolume(snd->BusName, snd->Gain);
    }
}

void SoundStudioUtils::SetSoundPitch(int32 handle, float32 pitchScale)
{
    if (ActiveStudioSound *snd = GetActiveStudioSounds().Find(handle))
    {
        snd->PitchScale = Clamp(pitchScale, 0.25f, 4.0f);
        AudioEngine::SetBusPitch(snd->BusName, snd->PitchScale);
    }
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

int32 SoundStudioUtils::NoteToMidi(const TEString &noteName) { return SoundScoreEngine::NoteNameToMidi(noteName); }

float32 SoundStudioUtils::NoteToFreq(const TEString &noteName) { return SoundScoreEngine::NoteNameToFreq(noteName); }

float32 SoundStudioUtils::MidiToFreq(int32 midiNote) { return SoundScoreEngine::MidiToFreq(midiNote); }

float32 SoundStudioUtils::BeatsToSeconds(float32 beats, float32 bpm)
{
    return SoundScoreEngine::BeatsToSeconds(beats, bpm);
}

bool SoundStudioUtils::BakeSynthToWav(const TEString &assetPath, const TEString &outWavPath, const TEString &noteName,
                                      float32 durationSec)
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
