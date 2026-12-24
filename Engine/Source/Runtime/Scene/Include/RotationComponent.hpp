#pragma once
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"

TE_CLASS(Component, DisplayName = "Rotation Component")
class TE_API RotationComponent : public MovementComponentBase
{
public:
    GENERATED_BODY(RotationComponent)

    TE_PROPERTY()
    float RotationSpeed = 90.0f; // degrees / sec

    TE_PROPERTY()
    float TargetAngle = 0.0f;

    TE_PROPERTY()
    bool bAutoRotate = true;

    RotationComponent() = default;
    virtual ~RotationComponent() = default;

    virtual void UpdateMovement(float dt) override;

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_PRESET(RotationComponent, "Rotation Component", "Gameplay",
                   [](EntityID id, EntityManager *em) { em->AddComponent<RotationComponent>(id); })
#endif
