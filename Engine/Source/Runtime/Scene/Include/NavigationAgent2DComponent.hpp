#pragma once

#include "Navigation/NavigationMesh2D.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Navigation Agent 2D Component", Category = "AI")
class TE_API NavigationAgent2DComponent
{
public:
    GENERATED_BODY(NavigationAgent2DComponent)

    TE_PROPERTY()
    TEVector2 Velocity = {0.0f, 0.0f};

    TE_PROPERTY()
    float MaxSpeed = 10.0f;

    TE_PROPERTY()
    bool bMovementEnabled = true;

    TE_PROPERTY()
    float StoppingDistance = 8.0f;

    TE_PROPERTY()
    float PathUpdateInterval = 0.25f;

    TE_PROPERTY()
    bool AvoidanceEnabled = true;

    TE_PROPERTY()
    TEVector2 TargetPosition = {0.0f, 0.0f};

    NavigationAgent2DComponent() = default;
    ~NavigationAgent2DComponent() = default;

    void SetTarget(const TEVector2 &worldPos);
    void SetTargetEntity(uint64_t targetEntityID);
    void StopNavigation();

    bool IsNavigating() const { return m_bIsNavigating; }
    bool HasReachedTarget() const { return m_bHasReachedTarget; }
    const TEArray<TEVector2> &GetCurrentPath() const { return m_Path; }

    void UpdateMovement(EntityManager &em, EntityID ownerID, float dt);

private:
    TEArray<TEVector2> m_Path;
    int m_WaypointIndex = 0;
    float m_PathTimer = 0.0f;
    bool m_bIsNavigating = false;
    bool m_bHasReachedTarget = false;
    uint64_t m_TargetEntityID = 0;

    void RecalculatePath(EntityManager &em, EntityID ownerID);
};

