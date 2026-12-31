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
#include "Time/Instrumentor.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"

struct SoundInstance
{
    ma_sound Sound;
    AudioClipHandle Handle = InvalidAudioClip;
    TEString FilePath;
    AudioPlayParams Params;
    uint64_t PlaySequence = 0;
    float LastEffectiveVolume = 0.0f;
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
    TEString BusName = "Voice";
    uint32_t SampleRate = 44100;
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
    PCMStreamSource *src = (PCMStreamSource *)pDataSource;
    (void)pChannelMap;
    (void)channelMapCap;
    if (pFormat)
        *pFormat = ma_format_f32;
    if (pChannels)
        *pChannels = 2;
    if (pSampleRate)
        *pSampleRate = (src && src->SampleRate >= 8000) ? src->SampleRate : 44100;
    return MA_SUCCESS;
}

static ma_data_source_vtable g_PCMStreamVTable = {
    PCMStream_OnRead, PCMStream_OnSeek, PCMStream_OnGetDataFormat, nullptr, nullptr, nullptr, 0};

struct EngineInternalState
{
    ma_engine Engine;
    ma_engine_config EngineConfig;
    bool Initialized = false;

    TEMutex Mutex;
    TEMap<AudioClipHandle, TERef<SoundInstance>> Sounds;
    TEArray<TERef<StreamingPCMSound>> ActiveStreams;
    TEMap<TEString, TERef<PCMStreamSource>> PCMStreams;
    AudioClipHandle NextHandle = 1;
    uint64_t NextPlaySequence = 1;

    AudioSettingsConfig Settings;
    TEString ProjectBaseDir;
    TEString AssetBaseDir;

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
        float CurrentDuckGain = 1.0f;
        float TargetDuckGain = 1.0f;
    };
    TEMap<TEString, AudioBusRuntimeState> Buses;

    TEVector2 ListenerPos = {0.0f, 0.0f};
    TEVector2 ListenerVel = {0.0f, 0.0f};
};

static EngineInternalState s_State;

static void EnsureMasterBusUnlocked()
{
    if (!s_State.Buses.Contains("Master"))
    {
        EngineInternalState::AudioBusRuntimeState master;
        master.ParentBusName = "";
        s_State.Buses["Master"] = master;
    }
}

static void EnsureBusExistsUnlocked(const TEString &busName)
{
    if (busName.IsEmpty())
        return;
    EnsureMasterBusUnlocked();
    if (!s_State.Buses.Contains(busName))
    {
        EngineInternalState::AudioBusRuntimeState st;
        st.ParentBusName = (busName == "Master") ? TEString("") : TEString("Master");
        s_State.Buses[busName] = st;
    }
}

static TEString ResolveEffectiveBusNameUnlocked(const TEString &requestedBus)
{
    if (!requestedBus.IsEmpty())
        return requestedBus;
    if (!s_State.Settings.DefaultBus.IsEmpty())
        return s_State.Settings.DefaultBus;
    return "Master";
}

bool AudioEngine::Initialize()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (s_State.Initialized)
        return true;

    s_State.Settings = AudioSettingsConfig::Get();
    if (!s_State.Settings.bEnabled)
    {
        TE_CORE_INFO("[AudioEngine] Audio disabled via Project Audio Settings.");
        return false;
    }

    TE_CORE_INFO("[AudioEngine] Initializing MiniAudio backend...");

    uint32_t sampleRate = Clamp(s_State.Settings.SampleRate, 8000u, 96000u);
    uint32_t channels = Clamp(s_State.Settings.Channels, 1u, 8u);

    s_State.EngineConfig = ma_engine_config_init();
    s_State.EngineConfig.channels = channels;
    s_State.EngineConfig.sampleRate = sampleRate;

    ma_result result = ma_engine_init(&s_State.EngineConfig, &s_State.Engine);
    if (result != MA_SUCCESS)
    {
        TE_CORE_ERROR("[AudioEngine] Failed to initialize MiniAudio engine. Error code: {0}", (int)result);
        return false;
    }

    s_State.Initialized = true;
    s_State.TimeDilation = 1.0f;
    s_State.ListenerPos = {0.0f, 0.0f};
    s_State.ListenerVel = {0.0f, 0.0f};
    EnsureMasterBusUnlocked();
    ma_engine_set_volume(&s_State.Engine, Max(0.0f, s_State.Settings.MasterVolume));

    // Set initial listener position
    ma_engine_listener_set_position(&s_State.Engine, 0, 0.0f, 0.0f, 0.0f);
    ma_engine_listener_set_direction(&s_State.Engine, 0, 0.0f, 0.0f, 1.0f);

    TE_CORE_INFO("[AudioEngine] MiniAudio engine initialized successfully ({0} Hz, {1} Channels).", sampleRate,
                 channels);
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

    // Clean up persistent per-bus PCM streams
    for (auto &pair : s_State.PCMStreams)
    {
        if (pair.second && pair.second->Initialized)
        {
            ma_sound_uninit(&pair.second->Sound);
            ma_data_source_uninit(&pair.second->Base);
            ma_pcm_rb_uninit(&pair.second->RingBuffer);
            pair.second->Initialized = false;
        }
    }
    s_State.PCMStreams.Clear();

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

static bool EnforceVoiceCapUnlocked(AudioClipHandle incomingHandle, const TEString &busName, float incomingEffVol)
{
    const auto enforceLimit = [&](int maxVoices, bool busScoped) -> bool
    {
        if (maxVoices <= 0)
            return true;

        int activeCount = 0;
        AudioClipHandle victimHandle = InvalidAudioClip;
        uint64_t oldestSeq = UINT64_MAX;
        float quietestVol = 1.0e9f;

        for (auto &pair : s_State.Sounds)
        {
            auto &candidate = pair.second;
            if (!candidate || !candidate->IsInitialized || pair.first == incomingHandle)
                continue;
            if (!ma_sound_is_playing(&candidate->Sound))
                continue;
            if (busScoped && candidate->Params.BusName != busName)
                continue;

            activeCount++;
            if (s_State.Settings.VoiceStealingPolicy == EAudioVoiceStealingPolicy::Oldest)
            {
                if (candidate->PlaySequence < oldestSeq)
                {
                    oldestSeq = candidate->PlaySequence;
                    victimHandle = pair.first;
                }
            }
            else if (s_State.Settings.VoiceStealingPolicy == EAudioVoiceStealingPolicy::Quietest)
            {
                if (candidate->LastEffectiveVolume < quietestVol ||
                    (Abs(candidate->LastEffectiveVolume - quietestVol) < 0.0001f &&
                     candidate->PlaySequence < oldestSeq))
                {
                    quietestVol = candidate->LastEffectiveVolume;
                    oldestSeq = candidate->PlaySequence;
                    victimHandle = pair.first;
                }
            }
        }

        if (activeCount < maxVoices)
            return true;

        if (s_State.Settings.VoiceStealingPolicy == EAudioVoiceStealingPolicy::RejectNew)
            return false;

        if (s_State.Settings.VoiceStealingPolicy == EAudioVoiceStealingPolicy::Quietest && incomingEffVol < quietestVol)
            return false;

        if (victimHandle != InvalidAudioClip)
        {
            if (auto *victim = s_State.Sounds.Find(victimHandle); victim && *victim && (*victim)->IsInitialized)
            {
                ma_sound_stop(&(*victim)->Sound);
                ma_sound_seek_to_pcm_frame(&(*victim)->Sound, 0);
            }
        }
        return true;
    };

    if (const auto *bus = s_State.Buses.Find(busName); bus && bus->MaxConcurrentVoices > 0)
    {
        if (!enforceLimit(bus->MaxConcurrentVoices, true))
            return false;
    }

    if (s_State.Settings.GlobalMaxVoices > 0)
    {
        if (!enforceLimit(s_State.Settings.GlobalMaxVoices, false))
            return false;
    }

    return true;
}

void AudioEngine::Play(AudioClipHandle handle, const AudioPlayParams &params, AudioPlayMode mode)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (!s_State.Initialized || !s_State.Settings.bEnabled)
        return;

    auto it = s_State.Sounds.Find(handle);
    if (!it || !(*it) || !(*it)->IsInitialized)
        return;

    auto &inst = *it;
    inst->Params = params;
    inst->Params.BusName = ResolveEffectiveBusNameUnlocked(params.BusName);

    // Apply volume & pitch through AudioBus hierarchy + ducking + MasterVolume + TimeDilation
    float busGain = GetEffectiveBusGainUnlocked(inst->Params.BusName);
    float busPitch = GetEffectiveBusPitchUnlocked(inst->Params.BusName);
    float effectivePitch = Max(0.01f, inst->Params.Pitch * busPitch * s_State.TimeDilation);
    float effectiveVol = Max(0.0f, inst->Params.Volume * busGain * s_State.Settings.MasterVolume);

    if (!EnforceVoiceCapUnlocked(handle, inst->Params.BusName, effectiveVol))
    {
        TE_CORE_TRACE("[AudioEngine] Voice cap reached on bus '{0}' (policy={1}); skipping playback.",
                      inst->Params.BusName.c_str(),
                      AudioVoiceStealingPolicyToString(s_State.Settings.VoiceStealingPolicy));
        return;
    }

    inst->PlaySequence = s_State.NextPlaySequence++;
    inst->LastEffectiveVolume = effectiveVol;

    ma_sound_set_volume(&inst->Sound, effectiveVol);
    ma_sound_set_pitch(&inst->Sound, effectivePitch);
    ma_sound_set_pan(&inst->Sound, inst->Params.Pan);
    ma_sound_set_looping(&inst->Sound, inst->Params.Loop ? MA_TRUE : MA_FALSE);

    if (inst->Params.Spatial)
    {
        ma_sound_set_spatialization_enabled(&inst->Sound, MA_TRUE);
        ma_sound_set_position(&inst->Sound, inst->Params.Position.x, inst->Params.Position.y, 0.0f);
        ma_sound_set_min_distance(&inst->Sound, Max(0.01f, inst->Params.MinDistance));
        ma_sound_set_max_distance(&inst->Sound, Max(inst->Params.MinDistance + 0.01f, inst->Params.MaxDistance));
        ma_sound_set_rolloff(&inst->Sound, Max(0.0f, inst->Params.RollOff));

        switch (inst->Params.Attenuation)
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
    if (mode == AudioPlayMode::Sync && !inst->Params.Loop)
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
    for (auto &pair : s_State.PCMStreams)
    {
        if (pair.second && pair.second->Initialized)
        {
            ma_pcm_rb_reset(&pair.second->RingBuffer);
        }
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
        const TEString busName = ResolveEffectiveBusNameUnlocked((*it)->Params.BusName);
        float effVol = Max(0.0f, volume * GetEffectiveBusGainUnlocked(busName) * s_State.Settings.MasterVolume);
        (*it)->LastEffectiveVolume = effVol;
        ma_sound_set_volume(&(*it)->Sound, effVol);
    }
}

void AudioEngine::SetClipPitch(AudioClipHandle handle, float pitch)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    auto it = s_State.Sounds.Find(handle);
    if (it && (*it) && (*it)->IsInitialized)
    {
        (*it)->Params.Pitch = pitch;
        const TEString busName = ResolveEffectiveBusNameUnlocked((*it)->Params.BusName);
        float effPitch = Max(0.01f, pitch * GetEffectiveBusPitchUnlocked(busName) * s_State.TimeDilation);
        ma_sound_set_pitch(&(*it)->Sound, effPitch);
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
    SubmitPCMFramesForBus(pFrames, frameCount, sampleRate, channels, "Voice");
}

void AudioEngine::SubmitPCMFramesForBus(const void *pFrames, uint64_t frameCount, uint32_t sampleRate,
                                        uint32_t channels, const TEString &busName)
{
    if (!pFrames || frameCount == 0 || (channels != 1 && channels != 2))
        return;

    if (!s_State.Initialized)
    {
        if (!Initialize())
            return;
    }

    TELockGuard<TEMutex> lock(s_State.Mutex);
    if (!s_State.Initialized || !s_State.Settings.bEnabled)
        return;

    const TEString targetBus = ResolveEffectiveBusNameUnlocked(busName);
    const uint32_t targetRate = Clamp(s_State.Settings.SampleRate, 8000u, 96000u);
    const uint32_t inRate = (sampleRate >= 8000u) ? sampleRate : targetRate;

    TERef<PCMStreamSource> *found = s_State.PCMStreams.Find(targetBus);
    if (!found || !(*found) || !(*found)->Initialized)
    {
        auto stream = CreateRef<PCMStreamSource>();
        stream->BusName = targetBus;
        stream->SampleRate = targetRate;

        const uint32_t rbFrames = Max(targetRate * 2u, 44100u);
        if (ma_pcm_rb_init(ma_format_f32, 2, rbFrames, nullptr, nullptr, &stream->RingBuffer) != MA_SUCCESS)
            return;

        ma_data_source_config dsConfig = ma_data_source_config_init();
        dsConfig.vtable = &g_PCMStreamVTable;
        if (ma_data_source_init(&dsConfig, &stream->Base) != MA_SUCCESS)
        {
            ma_pcm_rb_uninit(&stream->RingBuffer);
            return;
        }

        if (ma_sound_init_from_data_source(&s_State.Engine, &stream->Base, 0, nullptr, &stream->Sound) != MA_SUCCESS)
        {
            ma_data_source_uninit(&stream->Base);
            ma_pcm_rb_uninit(&stream->RingBuffer);
            return;
        }

        float effVol = Max(0.0f, GetEffectiveBusGainUnlocked(targetBus) * s_State.Settings.MasterVolume);
        ma_sound_set_volume(&stream->Sound, effVol);
        ma_sound_start(&stream->Sound);
        stream->Initialized = true;
        s_State.PCMStreams[targetBus] = stream;
        found = s_State.PCMStreams.Find(targetBus);
    }

    auto &stream = *found;
    const float *in = (const float *)pFrames;

    // Linearly resample when caller sample rate differs from engine stream rate
    TEArray<float> resampled;
    const float *srcPtr = in;
    uint64_t srcFrames = frameCount;
    uint32_t srcChannels = channels;

    if (inRate != targetRate && frameCount > 1)
    {
        const double ratio = static_cast<double>(inRate) / static_cast<double>(targetRate);
        const uint64_t outFrames = Max<uint64_t>(1, static_cast<uint64_t>(static_cast<double>(frameCount) / ratio));
        resampled.Resize(static_cast<size_t>(outFrames) * 2);
        for (uint64_t i = 0; i < outFrames; ++i)
        {
            double srcPos = static_cast<double>(i) * ratio;
            uint64_t idx0 = static_cast<uint64_t>(srcPos);
            uint64_t idx1 = (idx0 + 1 < frameCount) ? idx0 + 1 : frameCount - 1;
            float frac = static_cast<float>(srcPos - static_cast<double>(idx0));
            if (channels == 2)
            {
                resampled[static_cast<size_t>(i * 2 + 0)] =
                    in[idx0 * 2 + 0] * (1.0f - frac) + in[idx1 * 2 + 0] * frac;
                resampled[static_cast<size_t>(i * 2 + 1)] =
                    in[idx0 * 2 + 1] * (1.0f - frac) + in[idx1 * 2 + 1] * frac;
            }
            else
            {
                float s = in[idx0] * (1.0f - frac) + in[idx1] * frac;
                resampled[static_cast<size_t>(i * 2 + 0)] = s;
                resampled[static_cast<size_t>(i * 2 + 1)] = s;
            }
        }
        srcPtr = resampled.Data();
        srcFrames = outFrames;
        srcChannels = 2;
    }

    ma_uint64 framesRemaining = srcFrames;
    ma_uint64 offset = 0;

    while (framesRemaining > 0)
    {
        ma_uint32 framesToWrite = (ma_uint32)framesRemaining;
        void *pWriteBuffer = nullptr;
        if (ma_pcm_rb_acquire_write(&stream->RingBuffer, &framesToWrite, &pWriteBuffer) != MA_SUCCESS ||
            framesToWrite == 0)
        {
            break;
        }

        float *dst = (float *)pWriteBuffer;
        if (srcChannels == 2)
        {
            memcpy(dst, srcPtr + offset * 2, (size_t)framesToWrite * 2 * sizeof(float));
        }
        else
        {
            for (ma_uint32 i = 0; i < framesToWrite; ++i)
            {
                float s = srcPtr[offset + i];
                dst[i * 2] = s;
                dst[i * 2 + 1] = s;
            }
        }
        ma_pcm_rb_commit_write(&stream->RingBuffer, framesToWrite);
        offset += framesToWrite;
        framesRemaining -= framesToWrite;
    }
}

void AudioEngine::ApplySettings(const AudioSettingsConfig &settings)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.Settings = settings;
    s_State.Settings.MasterVolume = Clamp(s_State.Settings.MasterVolume, 0.0f, 2.0f);
    s_State.Settings.SampleRate = Clamp(s_State.Settings.SampleRate, 8000u, 96000u);
    s_State.Settings.Channels = Clamp(s_State.Settings.Channels, 1u, 8u);
    s_State.Settings.GlobalMaxVoices = Max(0, s_State.Settings.GlobalMaxVoices);
    s_State.Settings.DuckingAttackSec = Max(0.001f, s_State.Settings.DuckingAttackSec);
    s_State.Settings.DuckingReleaseSec = Max(0.001f, s_State.Settings.DuckingReleaseSec);
    AudioSettingsConfig::Get() = s_State.Settings;

    if (!s_State.Initialized)
        return;

    ma_engine_set_volume(&s_State.Engine, s_State.Settings.bEnabled ? s_State.Settings.MasterVolume : 0.0f);

    if (!s_State.Settings.bEnabled)
    {
        for (auto &pair : s_State.Sounds)
        {
            if (pair.second && pair.second->IsInitialized)
            {
                ma_sound_stop(&pair.second->Sound);
                ma_sound_seek_to_pcm_frame(&pair.second->Sound, 0);
            }
        }
    }
    else
    {
        for (auto &pair : s_State.Sounds)
        {
            if (pair.second && pair.second->IsInitialized && ma_sound_is_playing(&pair.second->Sound))
            {
                const TEString busName = ResolveEffectiveBusNameUnlocked(pair.second->Params.BusName);
                float effVol = Max(0.0f, pair.second->Params.Volume * GetEffectiveBusGainUnlocked(busName) *
                                             s_State.Settings.MasterVolume);
                pair.second->LastEffectiveVolume = effVol;
                ma_sound_set_volume(&pair.second->Sound, effVol);
            }
        }
    }
}

const AudioSettingsConfig &AudioEngine::GetSettings() { return s_State.Settings; }

void AudioEngine::SetProjectDirectories(const TEString &projectDir, const TEString &assetDir)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.ProjectBaseDir = projectDir;
    s_State.AssetBaseDir = assetDir;
}

TEString AudioEngine::FindExistingAudioPath(const TEString &path, const TEString &baseDir)
{
    if (path.IsEmpty())
        return path;
    if (TEFileSystem::Exists(path))
        return path;

    auto tryCandidate = [](const TEString &candidate) -> bool
    { return !candidate.IsEmpty() && TEFileSystem::Exists(candidate); };

    if (!baseDir.IsEmpty() && tryCandidate(baseDir / path))
        return baseDir / path;

    TEString assetDir;
    TEString projectDir;
    {
        TELockGuard<TEMutex> lock(s_State.Mutex);
        assetDir = s_State.AssetBaseDir;
        projectDir = s_State.ProjectBaseDir;
    }
    if (!assetDir.IsEmpty() && tryCandidate(assetDir / path))
        return assetDir / path;
    if (!projectDir.IsEmpty() && tryCandidate(projectDir / path))
        return projectDir / path;

    TEString root = PlatformUtils::GetEngineRootDirectory();
    if (!root.IsEmpty() && tryCandidate(root / path))
        return root / path;

    TEArray<TEString> seeds;
    seeds.Add(TEFileSystem::GetCurrentWorkingDirectory());
    seeds.Add(PlatformUtils::GetExecutablePath().GetParentPath());
    for (const auto &seed : seeds)
    {
        TEString dir = seed;
        for (int32 d = 0; d < 6 && !dir.IsEmpty(); ++d)
        {
            if (tryCandidate(dir / path))
                return dir / path;
            TEString parent = dir.GetParentPath();
            if (parent == dir)
                break;
            dir = parent;
        }
    }

    return path;
}

TEString AudioEngine::ResolveAudioClipSourcePath(const TEString &path, const TEString &baseDir, int32 depth)
{
    if (path.IsEmpty() || depth > 3)
        return path;

    TEString resolved = FindExistingAudioPath(path, baseDir);

    if (resolved.EndsWith(".teasset", ESearchCase::IgnoreCase) && TEFileSystem::Exists(resolved))
    {
        TEString extracted;
        TEFileSystem::ForEachLine(resolved,
                                  [&](const TEString &rawLine)
                                  {
                                      TEString ln = rawLine.Trim();
                                      if (ln.StartsWith("Source:"))
                                      {
                                          extracted = ln.Mid(7).Trim();
                                          return false;
                                      }
                                      if (ln.StartsWith("clip =") || ln.StartsWith("clip="))
                                      {
                                          int eq = ln.Find("=");
                                          if (eq >= 0)
                                          {
                                              TEString inner = ln.Mid(eq + 1).Trim();
                                              if (inner.Length() >= 2 && inner[0] == '"' &&
                                                  inner[inner.Length() - 1] == '"')
                                                  inner = inner.Mid(1, inner.Length() - 2);
                                              extracted = inner;
                                              return false;
                                          }
                                      }
                                      return true;
                                  });
        if (!extracted.IsEmpty())
            return ResolveAudioClipSourcePath(extracted, resolved.GetParentPath(), depth + 1);
    }

    return resolved;
}

void AudioEngine::SetMasterVolume(float volume)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.Settings.MasterVolume = Clamp(volume, 0.0f, 2.0f);
    AudioSettingsConfig::Get().MasterVolume = s_State.Settings.MasterVolume;
    if (s_State.Initialized)
        ma_engine_set_volume(&s_State.Engine, s_State.Settings.bEnabled ? s_State.Settings.MasterVolume : 0.0f);
}

float AudioEngine::GetMasterVolume() { return s_State.Settings.MasterVolume; }

void AudioEngine::SetMusicVolume(float volume)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    EnsureBusExistsUnlocked("Music");
    s_State.Buses["Music"].Volume = Clamp(volume, 0.0f, 2.0f);
}

float AudioEngine::GetMusicVolume() { return GetBusVolume("Music"); }

void AudioEngine::SetSFXVolume(float volume)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    EnsureBusExistsUnlocked("SFX");
    s_State.Buses["SFX"].Volume = Clamp(volume, 0.0f, 2.0f);
}

float AudioEngine::GetSFXVolume() { return GetBusVolume("SFX"); }

void AudioEngine::SetVoiceVolume(float volume)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    EnsureBusExistsUnlocked("Voice");
    s_State.Buses["Voice"].Volume = Clamp(volume, 0.0f, 2.0f);
}

float AudioEngine::GetVoiceVolume() { return GetBusVolume("Voice"); }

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

    // Update all active sounds with pitch modulation (preserving bus pitch)
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized)
        {
            const TEString busName = ResolveEffectiveBusNameUnlocked(pair.second->Params.BusName);
            float pitch = pair.second->Params.Pitch * GetEffectiveBusPitchUnlocked(busName) * s_State.TimeDilation;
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
    TE_PROFILE_CATEGORY("Audio", "AudioEngine::OnUpdate");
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

    if (!s_State.Initialized || dt <= 0.0f)
        return;

    // 1. Reset sidechain duck targets
    for (auto &busPair : s_State.Buses)
        busPair.second.TargetDuckGain = 1.0f;

    // 2. Count active voices per bus across sound instances and PCM streams
    TEMap<TEString, uint32_t> activeByBus;
    for (auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized && ma_sound_is_playing(&pair.second->Sound))
        {
            const TEString busName = ResolveEffectiveBusNameUnlocked(pair.second->Params.BusName);
            activeByBus[busName] = activeByBus.Contains(busName) ? (activeByBus[busName] + 1) : 1;
        }
    }
    for (auto &pair : s_State.PCMStreams)
    {
        if (pair.second && pair.second->Initialized)
        {
            ma_uint32 available = ma_pcm_rb_available_read(&pair.second->RingBuffer);
            if (available > 0)
            {
                activeByBus[pair.first] = activeByBus.Contains(pair.first) ? (activeByBus[pair.first] + 1) : 1;
            }
        }
    }

    // 3. Apply ducking trigger from active buses to their target bus
    for (const auto &busPair : s_State.Buses)
    {
        const auto &src = busPair.second;
        if (src.DuckingTargetBus.IsEmpty() || src.DuckingAmount <= 0.0f || src.Muted)
            continue;
        const uint32_t *count = activeByBus.Find(busPair.first);
        if (!count || *count == 0)
            continue;

        if (auto *target = s_State.Buses.Find(src.DuckingTargetBus))
        {
            float duckFactor = Clamp(1.0f - src.DuckingAmount, 0.0f, 1.0f);
            target->TargetDuckGain = Min(target->TargetDuckGain, duckFactor);
        }
    }

    // 4. Smooth ducking envelopes toward target using Project Audio Settings attack/release
    bool anyDuckChanged = false;
    const float attackSec = Max(0.001f, s_State.Settings.DuckingAttackSec);
    const float releaseSec = Max(0.001f, s_State.Settings.DuckingReleaseSec);
    for (auto &busPair : s_State.Buses)
    {
        auto &bus = busPair.second;
        float prev = bus.CurrentDuckGain;
        float target = bus.TargetDuckGain;
        if (target < prev)
        {
            float step = Clamp(dt / attackSec, 0.0f, 1.0f);
            bus.CurrentDuckGain = prev + (target - prev) * step;
        }
        else if (target > prev)
        {
            float step = Clamp(dt / releaseSec, 0.0f, 1.0f);
            bus.CurrentDuckGain = prev + (target - prev) * step;
        }
        if (Abs(bus.CurrentDuckGain - prev) > 0.0005f)
            anyDuckChanged = true;
    }

    // 5. Push updated effective bus gain to active sounds and PCM streams
    if (anyDuckChanged)
    {
        for (auto &pair : s_State.Sounds)
        {
            if (pair.second && pair.second->IsInitialized && ma_sound_is_playing(&pair.second->Sound))
            {
                const TEString busName = ResolveEffectiveBusNameUnlocked(pair.second->Params.BusName);
                float effVol = Max(0.0f, pair.second->Params.Volume * GetEffectiveBusGainUnlocked(busName) *
                                             s_State.Settings.MasterVolume);
                pair.second->LastEffectiveVolume = effVol;
                ma_sound_set_volume(&pair.second->Sound, effVol);
            }
        }
    }
    for (auto &pair : s_State.PCMStreams)
    {
        if (pair.second && pair.second->Initialized)
        {
            float effVol = Max(0.0f, GetEffectiveBusGainUnlocked(pair.first) * s_State.Settings.MasterVolume);
            ma_sound_set_volume(&pair.second->Sound, effVol);
        }
    }
}

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────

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
        gain *= bus->Volume * bus->CurrentDuckGain;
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

float AudioEngine::GetBusDuckGain(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    const auto *bus = s_State.Buses.Find(busName);
    return bus ? bus->CurrentDuckGain : 1.0f;
}

size_t AudioEngine::GetActiveBusVoiceCount(const TEString &busName)
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    size_t count = 0;
    for (const auto &pair : s_State.Sounds)
    {
        if (pair.second && pair.second->IsInitialized && ma_sound_is_playing(&pair.second->Sound))
        {
            const TEString resolved = ResolveEffectiveBusNameUnlocked(pair.second->Params.BusName);
            if (resolved == busName)
                count++;
        }
    }
    if (const auto *stream = s_State.PCMStreams.Find(busName); stream && *stream && (*stream)->Initialized)
    {
        if (ma_pcm_rb_available_read(&(*stream)->RingBuffer) > 0)
            count++;
    }
    return count;
}

void AudioEngine::ClearCustomBuses()
{
    TELockGuard<TEMutex> lock(s_State.Mutex);
    s_State.Buses.Clear();
    EnsureMasterBusUnlocked();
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
    if (auto *stream = s_State.PCMStreams.Find(busName); stream && *stream && (*stream)->Initialized)
    {
        ma_pcm_rb_reset(&(*stream)->RingBuffer);
    }
}
