#pragma once
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Rotation Component", Category = "Gameplay", IconKey = "Transform/RotateIcon")
class TE_API RotationComponent
{
public:
    GENERATED_BODY(RotationComponent)

    TE_PROPERTY()
    bool bMovementEnabled = true;

    TE_PROPERTY()
    float RotationSpeed = 90.0f; // degrees / sec

    TE_PROPERTY()
    float TargetAngle = 0.0f;

    TE_PROPERTY()
    bool bAutoRotate = true;

    RotationComponent() = default;
    ~RotationComponent() = default;

    void UpdateMovement(EntityManager &em, EntityID ownerID, float dt);
};

