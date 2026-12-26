#pragma once

#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "CharacterBody 2D Component", Category = "Physics & Collisions")
class TE_API CharacterBody2DComponent
{
public:
    GENERATED_BODY(CharacterBody2DComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    TE_PROPERTY(DisplayName = "Max Speed")
    float MaxSpeed = 300.0f;
    TE_PROPERTY(DisplayName = "Gravity")
    float Gravity = 980.0f;
    TE_PROPERTY(DisplayName = "Max Slope Angle")
    float MaxSlopeAngle = 45.0f;
    TE_PROPERTY(DisplayName = "Step Height")
    float StepHeight = 10.0f;
    TE_PROPERTY(DisplayName = "Floor Snap Length")
    float FloorSnapLength = 8.0f;
    TE_PROPERTY(DisplayName = "Movement Enabled")
    bool bMovementEnabled = true;

    TEVector2 Velocity = {0.0f, 0.0f};

    CharacterBody2DComponent() = default;
    ~CharacterBody2DComponent() = default;

    void Tick(float deltaTime);

    // Core movement resolution
    void MoveAndSlide(float dt, class PhysicsWorld *physicsWorld = nullptr, EntityManager *em = nullptr,
                      EntityID ownerID = NullEntity);

    bool IsOnFloor() const { return m_IsOnFloor; }
    bool IsOnWall() const { return m_IsOnWall; }
    bool IsOnCeiling() const { return m_IsOnCeiling; }
    TEVector2 GetFloorNormal() const { return m_FloorNormal; }

    void SetVelocity(const TEVector2 &vel) { Velocity = vel; }
    TEVector2 GetVelocity() const { return Velocity; }

private:
    bool m_IsOnFloor = false;
    bool m_IsOnWall = false;
    bool m_IsOnCeiling = false;
    TEVector2 m_FloorNormal = {0.0f, 1.0f};
};

