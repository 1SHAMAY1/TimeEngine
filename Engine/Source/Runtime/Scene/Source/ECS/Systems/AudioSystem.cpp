#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "AudioListenerComponent.hpp"
#include "AudioSource2DComponent.hpp"

void UpdateAudioSystem(EntityManager &manager, float dt)
{
    ComponentQuery<AudioListenerComponent> listenerQuery(manager);
    listenerQuery.ForEach([&manager, dt](EntityID id, AudioListenerComponent &listener)
                          { listener.Tick(dt, &manager, id); });

    ComponentQuery<AudioSource2DComponent> sourceQuery(manager);
    sourceQuery.ForEach([&manager, dt](EntityID id, AudioSource2DComponent &source) { source.Tick(dt, &manager, id); });
}

TE_REGISTER_SYSTEM("AudioSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateAudioSystem)
