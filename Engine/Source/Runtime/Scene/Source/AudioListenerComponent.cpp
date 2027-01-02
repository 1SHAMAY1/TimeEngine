#include "PreRequisites.h"
#include "AudioListenerComponent.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"

AudioListenerComponent::~AudioListenerComponent() {}

void AudioListenerComponent::OnInitialize() {}

void AudioListenerComponent::OnAttach() {}

void AudioListenerComponent::OnDetach() {}

void AudioListenerComponent::Tick(float deltaTime, EntityManager *em, EntityID ownerID)
{
    (void)deltaTime;
    if (!Active)
        return;

    if (em && em->IsValid(ownerID))
    {
        if (auto *transform = em->GetComponent<TransformComponent>(ownerID))
        {
            TEVector2 pos = {transform->Transform.Position.x, transform->Transform.Position.y};
            AudioEngine::SetListenerPosition(pos);
        }
    }
}
