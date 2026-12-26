#pragma once

#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"

TE_CLASS(Component, DisplayName = "Adaptive Music Component")
class AdaptiveMusicComponent
{
public:
    GENERATED_BODY(AdaptiveMusicComponent)

    TE_PROPERTY(DisplayName = "Calm Stem")
    AssetHandle CalmStem = 0;
    TE_PROPERTY(DisplayName = "Tense Stem")
    AssetHandle TenseStem = 0;
    TE_PROPERTY(DisplayName = "Action Stem")
    AssetHandle ActionStem = 0;
    TE_PROPERTY(DisplayName = "Tension Level")
    float TensionLevel = 0.0f;

    void SetTension(float tension);
    void OnUpdate(float dt);
};
