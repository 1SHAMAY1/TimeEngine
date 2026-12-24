#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "AudioListenerComponent.hpp"
#include "AudioSource2DComponent.hpp"

void UpdateAudioSystem(EntityManager &manager, float dt)
{
    ComponentQuery<AudioListenerComponent> listenerQuery(manager);
    listenerQuery.ForEach([dt](EntityID, AudioListenerComponent &listener) { listener.Tick(dt); });

    ComponentQuery<AudioSource2DComponent> sourceQuery(manager);
    sourceQuery.ForEach([dt](EntityID, AudioSource2DComponent &source) { source.Tick(dt); });
}

TE_REGISTER_SYSTEM("AudioSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateAudioSystem)
