#pragma once
#include "ComponentRegistry.hpp"
#include "TEColor.hpp"

TE_CLASS(Component, DisplayName = "Ambient Light Component", Category = "Lights")
class TE_API AmbientLightComponent
{
public:
    GENERATED_BODY(AmbientLightComponent)

    TE_PROPERTY(DisplayName = "Sky Color")
    TEColor SkyColor = TEColor(0.05f, 0.05f, 0.07f, 1.0f);
    TE_PROPERTY(DisplayName = "Horizon Color")
    TEColor HorizonColor = TEColor(0.12f, 0.12f, 0.15f, 1.0f);
    TE_PROPERTY(DisplayName = "Ground Color")
    TEColor GroundColor = TEColor(0.04f, 0.03f, 0.02f, 1.0f);
    TE_PROPERTY(DisplayName = "Intensity")
    float Intensity = 1.0f;
    TE_PROPERTY(DisplayName = "Horizon Height")
    float HorizonHeight = 0.5f;
    TE_PROPERTY(DisplayName = "Horizon Spread")
    float HorizonSpread = 0.2f;

    AmbientLightComponent() = default;
    ~AmbientLightComponent() = default;
};

