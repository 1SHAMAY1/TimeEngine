#pragma once
#include "PreRequisites.h"
#include "TEColor.hpp"
#include "Reflection/TEReflection.hpp"

TE_STRUCT()
struct Lighting2DSettingsConfig
{
    GENERATED_BODY(Lighting2DSettingsConfig)

    TE_PROPERTY(DisplayName = "Ambient Light Color", Category = "Global 2D Environment Lighting")
    TEColor AmbientColor = TEColor(0.05f, 0.05f, 0.08f, 1.0f);

    TE_PROPERTY(DisplayName = "Ambient Intensity", Category = "Global 2D Environment Lighting")
    float32 AmbientIntensity = 0.2f;

    TE_PROPERTY(DisplayName = "Shadow Ray Steps", Category = "Shadows & Occlusion")
    int32 ShadowRaySteps = 64;

    TE_PROPERTY(DisplayName = "Soft Shadow Blur Radius", Category = "Shadows & Occlusion")
    float32 SoftShadowRadius = 2.0f;

    TE_PROPERTY(DisplayName = "Enable 2D Volumetric Lighting", Category = "Shadows & Occlusion")
    bool EnableVolumetricLight = false;

    TE_PROPERTY(DisplayName = "Default Attenuation Exponent", Category = "Shadows & Occlusion")
    float32 DefaultFalloffExponent = 2.0f;

    static Lighting2DSettingsConfig &Get();
};
