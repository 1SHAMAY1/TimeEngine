#pragma once
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"

TE_CLASS()
class TE_API RotationComponent : public MovementComponentBase
{
public:
    TE_PROPERTY()
    float RotationSpeed = 90.0f; // degrees / sec

    TE_PROPERTY()
    float TargetAngle = 0.0f;

    TE_PROPERTY()
    bool bAutoRotate = true;

    RotationComponent() = default;
    virtual ~RotationComponent() = default;

    virtual void UpdateMovement(float dt) override;

    inline static const TEString StaticClassName = "RotationComponent";
    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(RotationComponent, "Rotation Component")
TE_REGISTER_PROPERTY(RotationComponent, float, RotationSpeed, "Rotation Speed")
TE_REGISTER_PROPERTY(RotationComponent, float, TargetAngle, "Target Angle")
TE_REGISTER_PROPERTY(RotationComponent, bool, bAutoRotate, "Auto Rotate")
TE_REGISTER_PRESET(RotationComponent, "Rotation Component", "Gameplay",
                  [](EntityID id, EntityManager *em) { em->AddComponent<RotationComponent>(id); })
#endif
