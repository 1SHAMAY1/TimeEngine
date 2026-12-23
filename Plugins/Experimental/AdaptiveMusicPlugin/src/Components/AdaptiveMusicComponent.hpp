#pragma once

#include "Asset.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

TE_CLASS(Component, DisplayName = "Adaptive Music Component")
class AdaptiveMusicComponent : public TComponent
{
public:
    GENERATED_BODY(AdaptiveMusicComponent)

    TE_PROPERTY(AssetHandle, CalmStem, "Calm Stem", 0)
    TE_PROPERTY(AssetHandle, TenseStem, "Tense Stem", 0)
    TE_PROPERTY(AssetHandle, ActionStem, "Action Stem", 0)
    TE_PROPERTY(float, TensionLevel, "Tension Level", 0.0f)

    virtual TEString GetClassName() const override { return StaticClassName; }

    void SetTension(float tension);
    void OnUpdate(float dt);
};


