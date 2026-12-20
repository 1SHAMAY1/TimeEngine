#pragma once

#include "Audio/AudioEngine.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

class TE_API AudioListenerComponent : public TComponent
{
public:
    GENERATED_BODY(AudioListenerComponent)

    TE_PROPERTY(bool, Active, "Active Listener", true)

    AudioListenerComponent() = default;
    virtual ~AudioListenerComponent();

    void OnInitialize() override;
    void OnAttach() override;
    void OnDetach() override;
    void Tick(float deltaTime) override;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(AudioListenerComponent, "Audio Listener Component")
TE_REGISTER_PROPERTY(AudioListenerComponent, bool, Active, "Active Listener")
TE_REGISTER_PRESET(AudioListenerComponent, "Audio Listener", "Audio",
                  [](EntityID id, EntityManager *em) { em->AddComponent<AudioListenerComponent>(id); })
#endif
