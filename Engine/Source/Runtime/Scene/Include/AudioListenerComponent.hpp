#pragma once

#include "Audio/AudioEngine.hpp"
#include "ComponentRegistry.hpp"

TE_CLASS(Component, DisplayName = "Audio Listener Component", Category = "Audio", IconKey = "Assets/Core/AudioIcon")
class TE_API AudioListenerComponent
{
public:
    GENERATED_BODY(AudioListenerComponent)

    TE_PROPERTY(DisplayName = "Active Listener")
    bool Active = true;

    AudioListenerComponent() = default;
    ~AudioListenerComponent();

    void OnInitialize();
    void OnAttach();
    void OnDetach();
    void Tick(float deltaTime, EntityManager *em = nullptr, EntityID ownerID = NullEntity);
};

