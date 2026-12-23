#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "IK Target 2D")
class IKTarget2DComponent : public TComponent
{
public:
    GENERATED_BODY(IKTarget2DComponent)

    TE_PROPERTY(bool, Enabled, "Enabled", true)
    TE_PROPERTY(TEString, TargetTag, "Target Tag", "PlayerHandTarget")
    TE_PROPERTY(TEVector2, TargetPositionOffset, "Offset", TEVector2(0.0f, 0.0f))

    virtual ~IKTarget2DComponent() override = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    void OnUpdate(float dt);
};


