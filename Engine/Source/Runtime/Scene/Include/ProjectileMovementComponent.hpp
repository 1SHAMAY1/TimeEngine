#pragma once
#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"

TE_CLASS()
class TE_API ProjectileMovementComponent : public MovementComponentBase
{
public:
    TE_PROPERTY()
    float InitialSpeed = 15.0f;

    TE_PROPERTY()
    float GravityScale = 0.0f;

    TE_PROPERTY()
    float Lifespan = 5.0f;

    TE_PROPERTY()
    bool bRotationFollowsVelocity = true;

    TE_PROPERTY()
    TEVector2 FlightDirection = {1.0f, 0.0f};

    ProjectileMovementComponent() = default;
    virtual ~ProjectileMovementComponent() = default;

    virtual void OnAttach() override;
    virtual void UpdateMovement(float dt) override;

    inline static const TEString StaticClassName = "ProjectileMovementComponent";
    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    float m_Age = 0.0f;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(ProjectileMovementComponent, "Projectile Movement Component")
TE_REGISTER_PROPERTY(ProjectileMovementComponent, float, InitialSpeed, "Initial Speed")
TE_REGISTER_PROPERTY(ProjectileMovementComponent, float, GravityScale, "Gravity Scale")
TE_REGISTER_PROPERTY(ProjectileMovementComponent, float, Lifespan, "Lifespan")
TE_REGISTER_PRESET(ProjectileMovement, "Projectile Movement", "Gameplay",
                  [](EntityID id, EntityManager *em) { em->AddComponent<ProjectileMovementComponent>(id); })
#endif
