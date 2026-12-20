#pragma once

#include "PhysicsWorld.hpp"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

enum class ERigidBodyType2D : uint8_t
{
    Static = 0,
    Kinematic = 1,
    Dynamic = 2
};

class TE_API RigidBody2DComponent : public TComponent
{
public:
    GENERATED_BODY(RigidBody2DComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    TE_PROPERTY(int, BodyType, "Body Type", static_cast<int>(ERigidBodyType2D::Dynamic))
    TE_PROPERTY(float, Mass, "Mass", 1.0f)
    TE_PROPERTY(float, GravityScale, "Gravity Scale", 1.0f)
    TE_PROPERTY(float, LinearDamping, "Linear Damping", 0.0f)
    TE_PROPERTY(float, AngularDamping, "Angular Damping", 0.01f)
    TE_PROPERTY(float, Restitution, "Restitution", 0.5f)
    TE_PROPERTY(bool, FixedRotation, "Fixed Rotation", false)

    RigidBody2DComponent();
    virtual ~RigidBody2DComponent() override = default;

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnPropertyChanged(const TEString &propertyName) override;
    virtual void Tick(float deltaTime) override;

    // Transform synchronization with PhysicsWorld
    void SyncToPhysics(PhysicsWorld *physicsWorld);
    void SyncFromPhysics(PhysicsWorld *physicsWorld);

    // Dynamic control API
    void SetLinearVelocity(const TEVector2 &velocity);
    TEVector2 GetLinearVelocity() const;

    void SetAngularVelocity(float omega);
    float GetAngularVelocity() const;

    void ApplyForce(const TEVector2 &force);
    void ApplyImpulse(const TEVector2 &impulse, const TEVector2 &worldPoint = {0.0f, 0.0f});

    void WakeBody(PhysicsWorld *physicsWorld = nullptr);
    void WakeTouching(PhysicsWorld *physicsWorld = nullptr);
    bool IsSleeping() const;

    ERigidBodyType2D GetRigidBodyType() const { return static_cast<ERigidBodyType2D>(BodyType); }
    void SetRigidBodyType(ERigidBodyType2D type) { BodyType = static_cast<int>(type); }

    virtual TEString GetClassName() const override { return StaticClassName; }

    RigidBody &GetInternalBody() { return m_InternalBody; }
    const RigidBody &GetInternalBody() const { return m_InternalBody; }

private:
    RigidBody m_InternalBody;
    float m_AngularVelocity = 0.0f;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(RigidBody2DComponent, "RigidBody 2D Component")
TE_REGISTER_PROPERTY(RigidBody2DComponent, int, BodyType, "Body Type")
TE_REGISTER_PROPERTY(RigidBody2DComponent, float, Mass, "Mass")
TE_REGISTER_PROPERTY(RigidBody2DComponent, float, GravityScale, "Gravity Scale")
TE_REGISTER_PROPERTY(RigidBody2DComponent, float, LinearDamping, "Linear Damping")
TE_REGISTER_PROPERTY(RigidBody2DComponent, float, AngularDamping, "Angular Damping")
TE_REGISTER_PROPERTY(RigidBody2DComponent, float, Restitution, "Restitution")
TE_REGISTER_PROPERTY(RigidBody2DComponent, bool, FixedRotation, "Fixed Rotation")
TE_REGISTER_PRESET(RigidBody2DComponent, "RigidBody 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<RigidBody2DComponent>(id); })
#endif
