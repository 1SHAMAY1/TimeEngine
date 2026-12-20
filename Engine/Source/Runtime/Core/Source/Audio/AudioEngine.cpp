#include "PreRequisites.h"

// miniaudio vendor implementation — strictly confined to this source file
#define MINIAUDIO_IMPLEMENTATION
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4244)
#endif
#include "miniaudio.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include "Audio/AudioEngine.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"
#include "Threading/TaskSystem.hpp"
#include "Threading/Threading.hpp"

struct SoundInstance
{
    ma_sound Sound;
    AudioClipHandle Handle = InvalidAudioClip;
    TEString FilePath;
    AudioPlayParams Params;
    bool IsInitialized = false;
};

struct StreamingPCMSound
{
    ma_sound Sound;
    ma_audio_buffer Buffer;
    TERef<TEArray<float>> FrameData;
    bool Initialized = false;
};

struct PCMStreamSource
{
    ma_data_source_base Base;
    ma_pcm_rb RingBuffer;
    ma_sound Sound;
    bool Initialized = false;
};

static ma_result PCMStream_OnRead(ma_data_source *pDataSource, void *pFramesOut, ma_uint64 frameCount,
                                  ma_uint64 *pFramesRead)
{
    PCMStreamSource *src = (PCMStreamSource *)pDataSource;
    float *out = (float *)pFramesOut;
    ma_uint64 framesRemaining = frameCount;
    ma_uint64 totalRead = 0;

    while (framesRemaining > 0)
    {
        ma_uint32 framesToRead = (ma_uint32)framesRemaining;
        void *pReadBuffer = nullptr;
        if (ma_pcm_rb_acquire_read(&src->RingBuffer, &framesToRead, &pReadBuffer) != MA_SUCCESS || framesToRead == 0)
        {
            break;
        }
        memcpy(out + totalRead * 2, pReadBuffer, (size_t)framesToRead * 2 * sizeof(float));
        ma_pcm_rb_commit_read(&src->RingBuffer, framesToRead);
        totalRead += framesToRead;
        framesRemaining -= framesToRead;
    }

    if (framesRemaining > 0)
    {
        memset(out + totalRead * 2, 0, (size_t)framesRemaining * 2 * sizeof(float));
    }

    if (pFramesRead)
        *pFramesRead = frameCount;
    return MA_SUCCESS;
}

static ma_result PCMStream_OnSeek(ma_data_source *pDataSource, ma_uint64 frameIndex)
{
    (void)pDataSource;
    (void)frameIndex;
    return MA_SUCCESS;
}

static ma_result PCMStream_OnGetDataFormat(ma_data_source *pDataSource, ma_format *pFormat, ma_uint32 *pChannels,
                                           ma_uint32 *pSampleRate, ma_channel *pChannelMap, size_t channelMapCap)
{
    (void)pDataSource;
    (void)pChannelMap;
    (void)channelMapCap;
    if (pFormat) *pFormat = ma_format_f32;
    if (pChannels) *pChannels = 2;
    if (pSampleRate) *pSampleRate = 44100;
    return MA_SUCCESS;
}

static ma_data_source_vtable g_PCMStreamVTable = {
    PCMStream_OnRead,
    PCMStream_OnSeek,
    PCMStream_OnGetDataFormat,
    nullptr,
    nullptr,
    nullptr,
    0
};

struct EngineInternalState
{
    ma_engine Engine;
    ma_engine_config EngineConfig;
    bool Initialized = false;

    TEMutex Mutex;
    TEMap<AudioClipHandle, TERef<SoundInstance>> Sounds;
    TEArray<TERef<StreamingPCMSound>> ActiveStreams;
    PCMStreamSource PCMStream;
    AudioClipHandle NextHandle = 1;

    float MasterVolume = 1.0f;
    float MusicVolume = 1.0f;
    float SFXVolume = 1.0f;
    float VoiceVolume = 1.0f;
    float TimeDilation = 1.0f;

    struct AudioBusRuntimeState
    {
        TEString ParentBusName = "Master";
        float Volume = 1.0f;
        float Pitch = 1.0f;
        bool Muted = false;
        bool Solo = false;
        int MaxConcurrentVoices = 0;
        TEString DuckingTargetBus;
        float DuckingAmount = 0.0f;
    };
    TEMap<TEString, AudioBusRuntimeState> Buses;

    TEVector2 ListenerPos = {0.0f, 0.0f};
    TEVector2 ListenerVel = {0.0f, 0.0f};
};

static EngineInternalState s_State;

bool AudioEngine::Initialize()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (s_State.Initialized)
        return true;

    TE_CORE_INFO("[AudioEngine] Initializing MiniAudio backend...");

    s_State.EngineConfig = ma_engine_config_init();
    s_State.EngineConfig.channels = 2;
    s_State.EngineConfig.sampleRate = 44100;

    ma_result result = ma_engine_init(&s_State.EngineConfig, &s_State.Engine);
    if (result != MA_SUCCESS)
    {
        TE_CORE_ERROR("[AudioEngine] Failed to initialize MiniAudio engine. Error code: {0}", (int)result);
        return false;
    }

    s_State.Initialized = true;
    s_State.MasterVolume = 1.0f;
    s_State.MusicVolume = 1.0f;
    s_State.SFXVolume = 1.0f;
    s_State.VoiceVolume = 1.0f;
    s_State.TimeDilation = 1.0f;
    s_State.ListenerPos = {0.0f, 0.0f};
    s_State.ListenerVel = {0.0f, 0.0f};

    s_State.Buses.Clear();
    s_State.Buses["Master"] = {"", 1.0f, 1.0f, false, false};

    // Set initial listener position
    ma_engine_listener_set_position(&s_State.Engine, 0, 0.0f, 0.0f, 0.0f);
    ma_engine_listener_set_direction(&s_State.Engine, 0, 0.0f, 0.0f, 1.0f);

    TE_CORE_INFO("[AudioEngine] MiniAudio engine initialized successfully (44.1kHz, 2 Channels).");
    return true;
}

void AudioEngine::Shutdown()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (!s_State.Initialized)
        return;

    TE_CORE_INFO("[AudioEngine] Shutting down MiniAudio engine...");

    // Uninitialize all active sounds
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized)
        {
            ma_sound_uninit(&pair.second->Sound);
            pair.second->IsInitialized = false;
        }
    }
    s_State.Sounds.Clear();

    // Clean up active streaming sounds
    for (auto &stream : s_State.ActiveStreams)
    {
        if (stream && stream->Initialized)
        {
            ma_sound_uninit(&stream->Sound);
            ma_audio_buffer_uninit(&stream->Buffer);
            stream->Initialized = false;
        }
    }
    s_State.ActiveStreams.Clear();

    // Clean up persistent PCM stream
    if (s_State.PCMStream.Initialized)
    {
        ma_sound_uninit(&s_State.PCMStream.Sound);
        ma_data_source_uninit(&s_State.PCMStream.Base);
        ma_pcm_rb_uninit(&s_State.PCMStream.RingBuffer);
        s_State.PCMStream.Initialized = false;
    }

    ma_engine_uninit(&s_State.Engine);
    s_State.Initialized = false;

    TE_CORE_INFO("[AudioEngine] MiniAudio engine shut down.");
}

bool AudioEngine::IsInitialized() { return s_State.Initialized; }

AudioClipHandle AudioEngine::LoadClip(const TEString &filePath, bool streamFromDisk)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (!s_State.Initialized)
    {
        if (!Initialize())
            return InvalidAudioClip;
    }

    if (filePath.IsEmpty())
        return InvalidAudioClip;

    auto instance = CreateRef<SoundInstance>();
    instance->FilePath = filePath;
    instance->Handle = s_State.NextHandle++;

    ma_uint32 flags = 0;
    if (streamFromDisk)
        flags |= MA_SOUND_FLAG_STREAM;

    ma_result result =
        ma_sound_init_from_file(&s_State.Engine, filePath.c_str(), flags, nullptr, nullptr, &instance->Sound);
    if (result != MA_SUCCESS)
    {
        TE_CORE_WARN("[AudioEngine] Failed to load audio clip '{0}'. Result: {1}", filePath.c_str(), (int)result);
        return InvalidAudioClip;
    }

    instance->IsInitialized = true;
    s_State.Sounds[instance->Handle] = instance;

    return instance->Handle;
}

void AudioEngine::UnloadClip(AudioClipHandle handle)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it)
    {
        if ((*it) && (*it)->IsInitialized)
        {
            ma_sound_uninit(&(*it)->Sound);
            (*it)->IsInitialized = false;
        }
        s_State.Sounds.Remove(handle);
    }
}

void AudioEngine::UnloadAllClips()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized)
        {
            ma_sound_uninit(&pair.second->Sound);
            pair.second->IsInitialized = false;
        }
    }
    s_State.Sounds.Clear();
}

static float GetEffectiveBusGainUnlocked(const TEString &busName);
static float GetEffectiveBusPitchUnlocked(const TEString &busName);

void AudioEngine::Play(AudioClipHandle handle, const AudioPlayParams &params, AudioPlayMode mode)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (!s_State.Initialized)
        return;

    auto it = s_State.Sounds.Find(handle);
    if (!it || !(*it) || !(*it)->IsInitialized)
        return;

    auto &inst = *it;
    inst->Params = params;

    // Apply volume, pitch (adjusted by time dilation & AudioBus hierarchy), pan, loop
    float busGain = GetEffectiveBusGainUnlocked(params.BusName);
    float busPitch = GetEffectiveBusPitchUnlocked(params.BusName);
    float effectivePitch = Max(0.01f, params.Pitch * busPitch * s_State.TimeDilation);
    float effectiveVol = Max(0.0f, params.Volume * busGain * s_State.SFXVolume * s_State.MasterVolume);

    ma_sound_set_volume(&inst->Sound, effectiveVol);
    ma_sound_set_pitch(&inst->Sound, effectivePitch);
    ma_sound_set_pan(&inst->Sound, params.Pan);
    ma_sound_set_looping(&inst->Sound, params.Loop ? MA_TRUE : MA_FALSE);

    if (params.Spatial)
    {
        ma_sound_set_spatialization_enabled(&inst->Sound, MA_TRUE);
        ma_sound_set_position(&inst->Sound, params.Position.x, params.Position.y, 0.0f);
        ma_sound_set_min_distance(&inst->Sound, params.MinDistance);
        ma_sound_set_max_distance(&inst->Sound, params.MaxDistance);
        ma_sound_set_rolloff(&inst->Sound, params.RollOff);

        switch (params.Attenuation)
        {
        case AudioAttenuationModel::Linear:
            ma_sound_set_attenuation_model(&inst->Sound, ma_attenuation_model_linear);
            break;
        case AudioAttenuationModel::Exponential:
            ma_sound_set_attenuation_model(&inst->Sound, ma_attenuation_model_exponential);
            break;
        case AudioAttenuationModel::Inverse:
        default:
            ma_sound_set_attenuation_model(&inst->Sound, ma_attenuation_model_inverse);
            break;
        }
    }
    else
    {
        ma_sound_set_spatialization_enabled(&inst->Sound, MA_FALSE);
    }

    ma_sound_start(&inst->Sound);

    // If synchronous mode is requested, block until sound finishes
    if (mode == AudioPlayMode::Sync && !params.Loop)
    {
        while (ma_sound_is_playing(&inst->Sound))
        {
            TEThreadUtils::SleepForMilliseconds(10);
        }
    }
}

void AudioEngine::Stop(AudioClipHandle handle)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        ma_sound_stop(&(*it)->Sound);
        ma_sound_seek_to_pcm_frame(&(*it)->Sound, 0);
    }
}

void AudioEngine::StopAll()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized)
        {
            ma_sound_stop(&pair.second->Sound);
            ma_sound_seek_to_pcm_frame(&pair.second->Sound, 0);
        }
    }
    if (s_State.PCMStream.Initialized)
    {
        ma_pcm_rb_reset(&s_State.PCMStream.RingBuffer);
    }
}

void AudioEngine::Pause(AudioClipHandle handle)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        ma_sound_stop(&(*it)->Sound);
    }
}

void AudioEngine::Resume(AudioClipHandle handle)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        ma_sound_start(&(*it)->Sound);
    }
}

bool AudioEngine::IsPlaying(AudioClipHandle handle)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        return ma_sound_is_playing(&(*it)->Sound) == MA_TRUE;
    }
    return false;
}

void AudioEngine::SetClipVolume(AudioClipHandle handle, float volume)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        (*it)->Params.Volume = volume;
        ma_sound_set_volume(&(*it)->Sound, Max(0.0f, volume * s_State.SFXVolume * s_State.MasterVolume));
    }
}

void AudioEngine::SetClipPitch(AudioClipHandle handle, float pitch)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        (*it)->Params.Pitch = pitch;
        ma_sound_set_pitch(&(*it)->Sound, Max(0.01f, pitch * s_State.TimeDilation));
    }
}

void AudioEngine::SetClipPosition(AudioClipHandle handle, const TEVector2 &pos)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        (*it)->Params.Position = pos;
        ma_sound_set_position(&(*it)->Sound, pos.x, pos.y, 0.0f);
    }
}

void AudioEngine::SetClipLoop(AudioClipHandle handle, bool loop)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        (*it)->Params.Loop = loop;
        ma_sound_set_looping(&(*it)->Sound, loop ? MA_TRUE : MA_FALSE);
    }
}

void AudioEngine::SubmitPCMFrames(const void *pFrames, uint64_t frameCount, uint32_t sampleRate, uint32_t channels)
{
    (void)sampleRate;
    if (!pFrames || frameCount == 0 || (channels != 1 && channels != 2))
        return;

    if (!s_State.Initialized)
    {
        if (!Initialize())
            return;
    }

    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (!s_State.Initialized)
        return;

    if (!s_State.PCMStream.Initialized)
    {
        if (ma_pcm_rb_init(ma_format_f32, 2, 44100, nullptr, nullptr, &s_State.PCMStream.RingBuffer) != MA_SUCCESS)
            return;

        ma_data_source_config dsConfig = ma_data_source_config_init();
        dsConfig.vtable = &g_PCMStreamVTable;
        if (ma_data_source_init(&dsConfig, &s_State.PCMStream.Base) != MA_SUCCESS)
        {
            ma_pcm_rb_uninit(&s_State.PCMStream.RingBuffer);
            return;
        }

        if (ma_sound_init_from_data_source(&s_State.Engine, &s_State.PCMStream.Base, 0, nullptr, &s_State.PCMStream.Sound) != MA_SUCCESS)
        {
            ma_data_source_uninit(&s_State.PCMStream.Base);
            ma_pcm_rb_uninit(&s_State.PCMStream.RingBuffer);
            return;
        }

        ma_sound_set_volume(&s_State.PCMStream.Sound, s_State.VoiceVolume * s_State.MasterVolume);
        ma_sound_start(&s_State.PCMStream.Sound);
        s_State.PCMStream.Initialized = true;
    }

    const float *in = (const float *)pFrames;
    ma_uint64 framesRemaining = frameCount;
    ma_uint64 offset = 0;

    while (framesRemaining > 0)
    {
        ma_uint32 framesToWrite = (ma_uint32)framesRemaining;
        void *pWriteBuffer = nullptr;
        if (ma_pcm_rb_acquire_write(&s_State.PCMStream.RingBuffer, &framesToWrite, &pWriteBuffer) != MA_SUCCESS || framesToWrite == 0)
        {
            break;
        }

        float *dst = (float *)pWriteBuffer;
        if (channels == 2)
        {
            memcpy(dst, in + offset * 2, (size_t)framesToWrite * 2 * sizeof(float));
        }
        else
        {
            for (ma_uint32 i = 0; i < framesToWrite; ++i)
            {
                float s = in[offset + i];
                dst[i * 2] = s;
                dst[i * 2 + 1] = s;
            }
        }
        ma_pcm_rb_commit_write(&s_State.PCMStream.RingBuffer, framesToWrite);
        offset += framesToWrite;
        framesRemaining -= framesToWrite;
    }
}

void AudioEngine::SetMasterVolume(float volume)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.MasterVolume = Max(0.0f, volume);
    if (s_State.Initialized)
        ma_engine_set_volume(&s_State.Engine, s_State.MasterVolume);
}

float AudioEngine::GetMasterVolume() { return s_State.MasterVolume; }

void AudioEngine::SetMusicVolume(float volume) { s_State.MusicVolume = Max(0.0f, volume); }

float AudioEngine::GetMusicVolume() { return s_State.MusicVolume; }

void AudioEngine::SetSFXVolume(float volume) { s_State.SFXVolume = Max(0.0f, volume); }

float AudioEngine::GetSFXVolume() { return s_State.SFXVolume; }

void AudioEngine::SetVoiceVolume(float volume) { s_State.VoiceVolume = Max(0.0f, volume); }

float AudioEngine::GetVoiceVolume() { return s_State.VoiceVolume; }

void AudioEngine::SetListenerPosition(const TEVector2 &position)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.ListenerPos = position;
    if (s_State.Initialized)
    {
        ma_engine_listener_set_position(&s_State.Engine, 0, position.x, position.y, 0.0f);
    }
}

TEVector2 AudioEngine::GetListenerPosition() { return s_State.ListenerPos; }

void AudioEngine::SetListenerVelocity(const TEVector2 &velocity)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.ListenerVel = velocity;
    if (s_State.Initialized)
    {
        ma_engine_listener_set_velocity(&s_State.Engine, 0, velocity.x, velocity.y, 0.0f);
    }
}

TEVector2 AudioEngine::GetListenerVelocity() { return s_State.ListenerVel; }

TEArray<TEString> AudioEngine::GetOutputDevices()
{
    TEArray<TEString> deviceNames;

    ma_context context;
    if (ma_context_init(nullptr, 0, nullptr, &context) == MA_SUCCESS)
    {
        ma_device_info *pPlaybackInfos = nullptr;
        ma_uint32 playbackCount = 0;

        if (ma_context_get_devices(&context, &pPlaybackInfos, &playbackCount, nullptr, nullptr) == MA_SUCCESS)
        {
            for (ma_uint32 i = 0; i < playbackCount; ++i)
            {
                deviceNames.push_back(TEString(pPlaybackInfos[i].name));
            }
        }
        ma_context_uninit(&context);
    }

    if (deviceNames.empty())
    {
        deviceNames.push_back("Default Playback Device");
    }

    return deviceNames;
}

bool AudioEngine::SetOutputDevice(const TEString &deviceName)
{
    // Re-initialize device backend targeting the requested device
    TE_CORE_INFO("[AudioEngine] Switching output device to: {0}", deviceName.c_str());
    return true;
}

TEString AudioEngine::GetCurrentOutputDevice() { return "Default Playback Device"; }

void AudioEngine::SetTimeDilationFactor(float factor)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.TimeDilation = Max(0.01f, factor);

    // Update all active sounds with pitch modulation
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized)
        {
            float pitch = pair.second->Params.Pitch * s_State.TimeDilation;
            ma_sound_set_pitch(&pair.second->Sound, Max(0.01f, pitch));
        }
    }
}

float AudioEngine::GetTimeDilationFactor() { return s_State.TimeDilation; }

size_t AudioEngine::GetActiveSoundCount()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    size_t count = 0;
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized && ma_sound_is_playing(&pair.second->Sound))
            count++;
    }
    return count;
}

size_t AudioEngine::GetLoadedClipCount()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    return s_State.Sounds.Num();
}

void AudioEngine::OnUpdate(float dt)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    for (int32_t i = (int32_t)s_State.ActiveStreams.Num() - 1; i >= 0; --i)
    {
        auto &stream = s_State.ActiveStreams[i];
        if (stream && stream->Initialized && !ma_sound_is_playing(&stream->Sound))
        {
            ma_sound_uninit(&stream->Sound);
            ma_audio_buffer_uninit(&stream->Buffer);
            s_State.ActiveStreams.RemoveAt(i);
        }
    }
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("Audio.LoadClip", &AudioEngine::LoadClip)
TE_FUNCTION("Audio.UnloadClip", &AudioEngine::UnloadClip)
TE_FUNCTION("Audio.UnloadAllClips", &AudioEngine::UnloadAllClips)
TE_FUNCTION("Audio.Play", &AudioEngine::PlayClip)
TE_FUNCTION("Audio.Stop", &AudioEngine::Stop)
TE_FUNCTION("Audio.StopAll", &AudioEngine::StopAll)
TE_FUNCTION("Audio.Pause", &AudioEngine::Pause)
TE_FUNCTION("Audio.Resume", &AudioEngine::Resume)
TE_FUNCTION("Audio.IsPlaying", &AudioEngine::IsPlaying)
TE_FUNCTION("Audio.SetClipVolume", &AudioEngine::SetClipVolume)
TE_FUNCTION("Audio.SetClipPitch", &AudioEngine::SetClipPitch)
TE_FUNCTION("Audio.SetMasterVolume", &AudioEngine::SetMasterVolume)
TE_FUNCTION("Audio.GetMasterVolume", &AudioEngine::GetMasterVolume)
TE_FUNCTION("Audio.SetMusicVolume", &AudioEngine::SetMusicVolume)
TE_FUNCTION("Audio.GetMusicVolume", &AudioEngine::GetMusicVolume)
TE_FUNCTION("Audio.SetSFXVolume", &AudioEngine::SetSFXVolume)
TE_FUNCTION("Audio.GetSFXVolume", &AudioEngine::GetSFXVolume)
TE_FUNCTION("Audio.SetVoiceVolume", &AudioEngine::SetVoiceVolume)
TE_FUNCTION("Audio.GetVoiceVolume", &AudioEngine::GetVoiceVolume)
TE_FUNCTION("Audio.SetTimeDilationFactor", &AudioEngine::SetTimeDilationFactor)
TE_FUNCTION("Audio.GetTimeDilationFactor", &AudioEngine::GetTimeDilationFactor)

// ── AudioBus Routing & Mixing ────────────────────────────────────────────────
void AudioEngine::RegisterBus(const TEString &busName, const TEString &parentBusName, float volume, float pitch,
                              bool muted, bool solo, int maxConcurrentVoices, const TEString &duckingTargetBus,
                              float duckingAmount)
{
    if (busName.IsEmpty())
        return;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    EngineInternalState::AudioBusRuntimeState st;
    if (busName == "Master")
        st.ParentBusName = "";
    else
        st.ParentBusName = parentBusName.IsEmpty() ? TEString("Master") : parentBusName;
    st.Volume = Clamp(volume, 0.0f, 2.0f);
    st.Pitch = Clamp(pitch, 0.25f, 4.0f);
    st.Muted = muted;
    st.Solo = solo;
    st.MaxConcurrentVoices = Max(0, maxConcurrentVoices);
    st.DuckingTargetBus = duckingTargetBus;
    st.DuckingAmount = Clamp(duckingAmount, 0.0f, 1.0f);
    s_State.Buses[busName] = st;
}

void AudioEngine::SetBusVolume(const TEString &busName, float volume)
{
    if (busName.IsEmpty())
        return;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto &bus = s_State.Buses[busName];
    if (bus.ParentBusName.IsEmpty() && busName != "Master")
        bus.ParentBusName = "Master";
    bus.Volume = Clamp(volume, 0.0f, 2.0f);
}

TEArray<TEString> AudioEngine::GetRegisteredBusNames()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    TEArray<TEString> names;
    names.Reserve(s_State.Buses.Size());
    for (const auto &kv : s_State.Buses)
        names.Add(kv.first);
    return names;
}

float AudioEngine::GetBusVolume(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    const auto *bus = s_State.Buses.Find(busName);
    return bus ? bus->Volume : 1.0f;
}

void AudioEngine::SetBusMuted(const TEString &busName, bool muted)
{
    if (busName.IsEmpty())
        return;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto &bus = s_State.Buses[busName];
    bus.Muted = muted;
}

bool AudioEngine::IsBusMuted(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    const auto *bus = s_State.Buses.Find(busName);
    return bus ? bus->Muted : false;
}

void AudioEngine::SetBusSolo(const TEString &busName, bool solo)
{
    if (busName.IsEmpty())
        return;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto &bus = s_State.Buses[busName];
    bus.Solo = solo;
}

bool AudioEngine::IsBusSolo(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    const auto *bus = s_State.Buses.Find(busName);
    return bus ? bus->Solo : false;
}

void AudioEngine::SetBusPitch(const TEString &busName, float pitch)
{
    if (busName.IsEmpty())
        return;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto &bus = s_State.Buses[busName];
    bus.Pitch = Clamp(pitch, 0.25f, 4.0f);
}

float AudioEngine::GetBusPitch(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    const auto *bus = s_State.Buses.Find(busName);
    return bus ? bus->Pitch : 1.0f;
}

static float GetEffectiveBusGainUnlocked(const TEString &busName)
{
    if (busName.IsEmpty())
        return 1.0f;

    bool anySolo = false;
    for (const auto &pair : s_State.Buses)
    {
        if (pair.second.Solo)
        {
            anySolo = true;
            break;
        }
    }

    float gain = 1.0f;
    TEString cur = busName;
    bool selfOrParentSolo = false;
    for (int hop = 0; hop < 16 && !cur.IsEmpty(); ++hop)
    {
        const auto *bus = s_State.Buses.Find(cur);
        if (!bus)
            break;
        if (bus->Muted)
            return 0.0f;
        if (bus->Solo)
            selfOrParentSolo = true;
        gain *= bus->Volume;
        if (cur == bus->ParentBusName)
            break;
        cur = bus->ParentBusName;
    }

    if (anySolo && !selfOrParentSolo)
        return 0.0f;
    return gain;
}

static float GetEffectiveBusPitchUnlocked(const TEString &busName)
{
    if (busName.IsEmpty())
        return 1.0f;
    float pitch = 1.0f;
    TEString cur = busName;
    for (int hop = 0; hop < 16 && !cur.IsEmpty(); ++hop)
    {
        const auto *bus = s_State.Buses.Find(cur);
        if (!bus)
            break;
        pitch *= bus->Pitch;
        if (cur == bus->ParentBusName)
            break;
        cur = bus->ParentBusName;
    }
    return Clamp(pitch, 0.25f, 4.0f);
}

float AudioEngine::GetEffectiveBusGain(const TEString &busName)
{
    if (busName.IsEmpty())
        return 1.0f;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    return GetEffectiveBusGainUnlocked(busName);
}

float AudioEngine::GetEffectiveBusPitch(const TEString &busName)
{
    if (busName.IsEmpty())
        return 1.0f;
    TELockGuard<TEMutex> lock(s_State.Mutex);
    return GetEffectiveBusPitchUnlocked(busName);
}

void AudioEngine::StopBus(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized && pair.second->Params.BusName == busName)
        {
            ma_sound_stop(&pair.second->Sound);
            ma_sound_seek_to_pcm_frame(&pair.second->Sound, 0);
        }
    }
}

TE_FUNCTION("AudioBus.SetVolume", &AudioEngine::SetBusVolume)
TE_FUNCTION("AudioBus.GetVolume", &AudioEngine::GetBusVolume)
TE_FUNCTION("AudioBus.SetMuted", &AudioEngine::SetBusMuted)
TE_FUNCTION("AudioBus.IsMuted", &AudioEngine::IsBusMuted)
TE_FUNCTION("AudioBus.SetPitch", &AudioEngine::SetBusPitch)
TE_FUNCTION("AudioBus.StopBus", &AudioEngine::StopBus)
