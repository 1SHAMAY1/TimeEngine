#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "IK Target 2D", Category = "2D Rendering", IconKey = "SkeletalTools/SocketIcon")
class IKTarget2DComponent
{
public:
    GENERATED_BODY(IKTarget2DComponent)

    TE_PROPERTY(DisplayName = "Enabled")
    bool Enabled = true;
    TE_PROPERTY(DisplayName = "Target Tag")
    TEString TargetTag = "PlayerHandTarget";
    TE_PROPERTY(DisplayName = "Offset")
    TEVector2 TargetPositionOffset = TEVector2(0.0f, 0.0f);

    ~IKTarget2DComponent() = default;

    void OnUpdate(float dt);
};
