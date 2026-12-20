#pragma once

#include "Asset.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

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

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(AdaptiveMusicComponent, "Adaptive Music Component")
TE_REGISTER_PROPERTY(AdaptiveMusicComponent, AssetHandle, CalmStem, "Calm Stem")
TE_REGISTER_PROPERTY(AdaptiveMusicComponent, AssetHandle, TenseStem, "Tense Stem")
TE_REGISTER_PROPERTY(AdaptiveMusicComponent, AssetHandle, ActionStem, "Action Stem")
TE_REGISTER_PROPERTY(AdaptiveMusicComponent, float, TensionLevel, "Tension Level")
#endif
