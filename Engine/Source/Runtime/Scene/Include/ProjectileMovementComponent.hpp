#pragma once
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Projectile Movement Component", Category = "Gameplay")
class TE_API ProjectileMovementComponent
{
public:
    GENERATED_BODY(ProjectileMovementComponent)

    TE_PROPERTY()
    TEVector2 Velocity = {0.0f, 0.0f};

    TE_PROPERTY()
    float MaxSpeed = 10.0f;

    TE_PROPERTY()
    bool bMovementEnabled = true;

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
    ~ProjectileMovementComponent() = default;

    void OnAttach(EntityManager *em, EntityID ownerID);
    void UpdateMovement(EntityManager &em, EntityID ownerID, float dt);

private:
    float m_Age = 0.0f;
};

