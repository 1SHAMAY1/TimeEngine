#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"

TE_CLASS(Component, DisplayName = "Ambient Light Component")
class TE_API AmbientLightComponent : public TComponent
{
public:
    GENERATED_BODY(AmbientLightComponent)

    TE_PROPERTY(TEColor, SkyColor, "Sky Color", TEColor(0.05f, 0.05f, 0.07f, 1.0f))
    TE_PROPERTY(TEColor, HorizonColor, "Horizon Color", TEColor(0.12f, 0.12f, 0.15f, 1.0f))
    TE_PROPERTY(TEColor, GroundColor, "Ground Color", TEColor(0.04f, 0.03f, 0.02f, 1.0f))
    TE_PROPERTY(float, Intensity, "Intensity", 1.0f)
    TE_PROPERTY(float, HorizonHeight, "Horizon Height", 0.5f)
    TE_PROPERTY(float, HorizonSpread, "Horizon Spread", 0.2f)

    AmbientLightComponent() = default;
    virtual ~AmbientLightComponent() = default;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_PRESET(AmbientLightComponent, "Ambient Light", "Lights",
                   [](EntityID id, EntityManager *em) { em->AddComponent<AmbientLightComponent>(id); })
#endif
