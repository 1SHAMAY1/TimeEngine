#include "PreRequisites.h"
#include "AudioSource2DComponent.hpp"
#include "EntityManager.hpp"
#include "MathUtils.hpp"
#include "TransformComponent.hpp"
#include "Utils/TEFileSystem.hpp"

AudioSource2DComponent::~AudioSource2DComponent()
{
    Stop();
    if (m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::UnloadClip(m_ClipHandle);
        m_ClipHandle = InvalidAudioClip;
    }
}

const TEString &AudioSource2DComponent::GetEffectiveBusName() const
{
    if (!BusName.IsEmpty())
        return BusName;
    if (!m_CueBusName.IsEmpty())
        return m_CueBusName;
    return AudioEngine::GetSettings().DefaultBus;
}

bool AudioSource2DComponent::EnsureClipLoaded()
{
    if (m_ClipHandle != InvalidAudioClip)
        return true;
    if (ClipPath.empty())
        return false;

    m_CueBusName.Clear();
    m_CueVolume = 1.0f;
    m_CuePitch = 1.0f;
    m_CueLoop = false;
    m_LoadedStream = false;
    m_ResolvedClipPath.Clear();

    TEString pathToLoad = ClipPath;
    if (ClipPath.EndsWith(".teasset", ESearchCase::IgnoreCase))
    {
        TEString cueFilePath = AudioEngine::FindExistingAudioPath(ClipPath);
        if (!cueFilePath.IsEmpty() && cueFilePath.EndsWith(".teasset", ESearchCase::IgnoreCase) &&
            TEFileSystem::Exists(cueFilePath))
        {
            TEString cueSource;
            TEFileSystem::ForEachLine(cueFilePath,
                                      [&](const TEString &rawLine)
                                      {
                                          TEString ln = rawLine.Trim();
                                          if (ln.IsEmpty() || ln.StartsWith("//") || ln.StartsWith("---"))
                                              return true;
                                          if (ln.StartsWith("Source:"))
                                          {
                                              cueSource = ln.Mid(7).Trim();
                                              return true;
                                          }
                                          const int eq = ln.Find("=");
                                          if (eq <= 0)
                                              return true;
                                          TEString key = ln.Mid(0, eq).Trim();
                                          TEString val = ln.Mid(eq + 1).Trim();
                                          if (val.Length() >= 2 && val[0] == '"' && val[val.Length() - 1] == '"')
                                              val = val.Mid(1, val.Length() - 2);
                                          if (key == "clip")
                                              cueSource = val;
                                          else if (key == "bus")
                                              m_CueBusName = val;
                                          else if (key == "volume")
                                              m_CueVolume = val.ToFloat();
                                          else if (key == "pitch")
                                              m_CuePitch = val.ToFloat();
                                          else if (key == "loop")
                                              m_CueLoop = val.Equals("true", ESearchCase::IgnoreCase);
                                          else if (key == "stream")
                                              m_LoadedStream = val.Equals("true", ESearchCase::IgnoreCase);
                                          return true;
                                      });
            if (!cueSource.IsEmpty())
                pathToLoad = AudioEngine::ResolveAudioClipSourcePath(cueSource, cueFilePath.GetParentPath());
            else
                pathToLoad = AudioEngine::ResolveAudioClipSourcePath(ClipPath);
        }
        else
        {
            pathToLoad = AudioEngine::ResolveAudioClipSourcePath(ClipPath);
        }
    }
    else
    {
        pathToLoad = AudioEngine::ResolveAudioClipSourcePath(ClipPath);
    }

    m_ResolvedClipPath = pathToLoad;
    if (!pathToLoad.IsEmpty() && TEFileSystem::Exists(pathToLoad))
    {
        m_ClipHandle = AudioEngine::LoadClip(pathToLoad, m_LoadedStream);
        return m_ClipHandle != InvalidAudioClip;
    }
    return false;
}

void AudioSource2DComponent::OnInitialize() { EnsureClipLoaded(); }

void AudioSource2DComponent::OnAttach() {}

void AudioSource2DComponent::OnDetach() { Stop(); }

void AudioSource2DComponent::OnPropertyChanged(const TEString &propertyName)
{
    if (propertyName == "ClipPath")
    {
        Stop();
        if (m_ClipHandle != InvalidAudioClip)
        {
            AudioEngine::UnloadClip(m_ClipHandle);
            m_ClipHandle = InvalidAudioClip;
        }
        m_ResolvedClipPath.Clear();
        EnsureClipLoaded();
    }
    else if (propertyName == "Volume" && m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::SetClipVolume(m_ClipHandle, Volume * m_CueVolume);
    }
    else if (propertyName == "Pitch" && m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::SetClipPitch(m_ClipHandle, Pitch * m_CuePitch);
    }
    else if (propertyName == "Loop" && m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::SetClipLoop(m_ClipHandle, Loop || m_CueLoop);
    }
}

void AudioSource2DComponent::Tick(float deltaTime, EntityManager *em, EntityID ownerID)
{
    (void)deltaTime;
    if (m_ClipHandle == InvalidAudioClip && !ClipPath.empty())
    {
        EnsureClipLoaded();
    }

    if (m_ClipHandle != InvalidAudioClip && Spatial)
    {
        // Update world position from Entity transform
        if (em && em->IsValid(ownerID))
        {
            if (auto *transform = em->GetComponent<TransformComponent>(ownerID))
            {
                TEVector2 pos = {transform->Transform.Position.x, transform->Transform.Position.y};
                AudioEngine::SetClipPosition(m_ClipHandle, pos);
            }
        }
    }
}

void AudioSource2DComponent::Play(AudioPlayMode mode, EntityManager *em, EntityID ownerID)
{
    if (ClipPath.empty())
        return;

    if (!EnsureClipLoaded())
        return;

    if (m_ClipHandle != InvalidAudioClip)
    {
        AudioPlayParams params;
        params.Volume = Volume * m_CueVolume;
        params.Pitch = Pitch * m_CuePitch;
        params.Pan = Pan;
        params.Loop = Loop || m_CueLoop;
        params.Spatial = Spatial;
        params.MinDistance = MinDistance;
        params.MaxDistance = MaxDistance;
        params.RollOff = RollOff;
        params.Attenuation = static_cast<AudioAttenuationModel>(Clamp(AttenuationModel, 0, 2));
        params.BusName = GetEffectiveBusName();

        if (em && em->IsValid(ownerID))
        {
            if (auto *transform = em->GetComponent<TransformComponent>(ownerID))
            {
                params.Position = {transform->Transform.Position.x, transform->Transform.Position.y};
            }
        }

        AudioEngine::Play(m_ClipHandle, params, mode);
        m_WasPlaying = true;
    }
}

void AudioSource2DComponent::Stop()
{
    if (m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::Stop(m_ClipHandle);
    }
    m_WasPlaying = false;
}

void AudioSource2DComponent::Pause()
{
    if (m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::Pause(m_ClipHandle);
    }
}

void AudioSource2DComponent::Resume()
{
    if (m_ClipHandle != InvalidAudioClip)
    {
        AudioEngine::Resume(m_ClipHandle);
    }
}

bool AudioSource2DComponent::IsPlaying() const
{
    if (m_ClipHandle != InvalidAudioClip)
    {
        return AudioEngine::IsPlaying(m_ClipHandle);
    }
    return false;
}
