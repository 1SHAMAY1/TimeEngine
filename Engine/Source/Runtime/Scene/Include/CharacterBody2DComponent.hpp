#pragma once

#include "ComponentRegistry.hpp"
#include "MovementComponentBase.hpp"
#include "MathUtils.hpp"

class TE_API CharacterBody2DComponent : public MovementComponentBase
{
public:
    GENERATED_BODY(CharacterBody2DComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    TE_PROPERTY(float, MaxSpeed, "Max Speed", 300.0f)
    TE_PROPERTY(float, Gravity, "Gravity", 980.0f)
    TE_PROPERTY(float, MaxSlopeAngle, "Max Slope Angle", 45.0f)
    TE_PROPERTY(float, StepHeight, "Step Height", 10.0f)
    TE_PROPERTY(float, FloorSnapLength, "Floor Snap Length", 8.0f)

    TEVector2 Velocity = {0.0f, 0.0f};

    CharacterBody2DComponent() = default;
    virtual ~CharacterBody2DComponent() override = default;

    virtual void Tick(float deltaTime) override;

    // Core movement resolution
    void MoveAndSlide(float dt, class PhysicsWorld *physicsWorld = nullptr);

    bool IsOnFloor() const { return m_IsOnFloor; }
    bool IsOnWall() const { return m_IsOnWall; }
    bool IsOnCeiling() const { return m_IsOnCeiling; }
    TEVector2 GetFloorNormal() const { return m_FloorNormal; }

    void SetVelocity(const TEVector2 &vel) { Velocity = vel; }
    TEVector2 GetVelocity() const { return Velocity; }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    bool m_IsOnFloor = false;
    bool m_IsOnWall = false;
    bool m_IsOnCeiling = false;
    TEVector2 m_FloorNormal = {0.0f, 1.0f};
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(CharacterBody2DComponent, "CharacterBody 2D Component")
TE_REGISTER_PROPERTY(CharacterBody2DComponent, float, MaxSpeed, "Max Speed")
TE_REGISTER_PROPERTY(CharacterBody2DComponent, float, Gravity, "Gravity")
TE_REGISTER_PROPERTY(CharacterBody2DComponent, float, MaxSlopeAngle, "Max Slope Angle")
TE_REGISTER_PROPERTY(CharacterBody2DComponent, float, StepHeight, "Step Height")
TE_REGISTER_PROPERTY(CharacterBody2DComponent, float, FloorSnapLength, "Floor Snap Length")
TE_REGISTER_PRESET(CharacterBody2DComponent, "Character Body 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<CharacterBody2DComponent>(id); })
#endif
