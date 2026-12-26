#pragma once

#include "PhysicsWorld.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

enum class ERigidBodyType2D : uint8_t
{
    Static = 0,
    Kinematic = 1,
    Dynamic = 2
};

TE_CLASS(Component, DisplayName = "RigidBody 2D Component", Category = "Physics & Collisions")
class TE_API RigidBody2DComponent
{
public:
    GENERATED_BODY(RigidBody2DComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    TE_PROPERTY(DisplayName = "Body Type")
    int BodyType = static_cast<int>(ERigidBodyType2D::Dynamic);
    TE_PROPERTY(DisplayName = "Mass")
    float Mass = 1.0f;
    TE_PROPERTY(DisplayName = "Gravity Scale")
    float GravityScale = 1.0f;
    TE_PROPERTY(DisplayName = "Linear Damping")
    float LinearDamping = 0.0f;
    TE_PROPERTY(DisplayName = "Angular Damping")
    float AngularDamping = 0.01f;
    TE_PROPERTY(DisplayName = "Restitution")
    float Restitution = 0.5f;
    TE_PROPERTY(DisplayName = "Fixed Rotation")
    bool FixedRotation = false;

    RigidBody2DComponent();
    ~RigidBody2DComponent() = default;

    void OnAttach();
    void OnDetach();
    void OnPropertyChanged(const TEString &propertyName);
    void Tick(float deltaTime);

    // Transform synchronization with PhysicsWorld
    void SyncToPhysics(PhysicsWorld *physicsWorld, EntityManager *em, EntityID ownerID);
    void SyncFromPhysics(PhysicsWorld *physicsWorld, EntityManager *em, EntityID ownerID);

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

    uint32 GetVeloxEntityID() const { return VeloxEntityID; }
    void SetVeloxEntityID(uint32 id) { VeloxEntityID = id; }
    RigidBody BuildBodyDescriptor(Entity owner) const;

    uint32 VeloxEntityID = 0;
    TEVector2 LinearVelocity = {0.0f, 0.0f};
    float32 AngularVelocity = 0.0f;
    TEVector2 PendingForce = {0.0f, 0.0f};
    bool bIsSleeping = false;
};

