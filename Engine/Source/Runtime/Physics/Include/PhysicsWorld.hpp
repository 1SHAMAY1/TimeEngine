#pragma once
#include "CollisionTypes.hpp"
#include "GameplayUtils.hpp"

struct RigidBody
{
    TEVector2 Position;
    float Rotation = 0.0f;
    TEVector2 Velocity;
    float AngularVelocity = 0.0f;
    TEVector2 Force;
    float Mass = 1.0f;
    float InverseMass = 1.0f;
    float Restitution = 0.1f; // Bounciness
    float StaticFriction = 0.5f;
    float DynamicFriction = 0.3f;
    float LinearDamping = 0.0f;
    float AngularDamping = 0.0f;
    bool IsStatic = false;
    bool IsSleeping = false;
    bool FixedRotation = false;

    CollisionShape Shape;
    uint32 m_VeloxEntityID = 0;
    uint64 OwnerEntityID = 0;
    TEString EntityName;
    TEString EntityTag;

    void ApplyForce(const TEVector2 &force)
    {
        if (IsStatic)
            return;
        Force += force;
    }

    void Integrate(float dt)
    {
        if (IsStatic || InverseMass == 0.0f)
            return;

        // Symplectic Euler
        TEVector2 acceleration = Force * InverseMass;
        Velocity += acceleration * dt;
        Position += Velocity * dt;

        // Reset force
        Force = {0.0f, 0.0f};
    }
};

using PhysicsCollisionCallback = void (*)(uint32 entityA, uint32 entityB, const TEVector2 &normal, void *userData);

class TE_API PhysicsWorld
{
public:
    PhysicsWorld();
    ~PhysicsWorld();

    uint32 AddBody(const RigidBody &body);
    void RemoveBody(uint32 veloxEntityID);
    RigidBody *GetBody(uint32 veloxEntityID);
    const RigidBody *GetBody(uint32 veloxEntityID) const;
    uint32 FindBodyByEntity(uint64 ownerEntityID) const;
    void ApplyForce(uint32 veloxEntityID, const TEVector2 &force);

    void Step(float dt);

    // Gravity Control
    void SetGravity(const TEVector2 &gravity);
    TEVector2 GetGravity() const { return m_Gravity; }

    // Joint System
    void AddDistanceJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &anchorA, const TEVector2 &anchorB,
                          float targetDistance, float compliance);
    void AddRevoluteJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &anchorA, const TEVector2 &anchorB,
                          float compliance, bool limitsEnabled = false, float lowerAngle = 0.0f,
                          float upperAngle = 0.0f, bool enableMotor = false, float motorSpeed = 0.0f,
                          float maxMotorTorque = 0.0f);
    void AddPrismaticJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &anchorA, const TEVector2 &anchorB,
                           const TEVector2 &axisA, float compliance, bool limitsEnabled = false,
                           float minTranslation = 0.0f, float maxTranslation = 0.0f, bool enableMotor = false,
                           float motorSpeed = 0.0f, float maxMotorForce = 0.0f);
    void AddGearJoint(uint32_t entityA, uint32_t entityB, float gearRatio, float compliance);
    void AddPulleyJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &groundA, const TEVector2 &groundB,
                        const TEVector2 &anchorA, const TEVector2 &anchorB, float ratio, float totalLength,
                        float compliance);

    // Sensor & Group Configuration
    void SetColliderSensor(uint32_t entityID, bool isSensor);
    void SetColliderGroupId(uint32_t entityID, int groupId);

    // Direct Transform / Velocity Control (for Kinematic & Sync)
    void SetBodyTransform(uint32_t veloxEntityID, const TEVector2 &position, float rotationRadians);
    void SetBodyVelocity(uint32_t veloxEntityID, const TEVector2 &velocity);
    void SetBodyFixedRotation(uint32_t veloxEntityID, bool fixedRotation);
    TEArray<uint64_t> OverlapBox(const TEVector2 &center, const TEVector2 &halfExtents,
                                 uint64_t ignoreEntityID = 0) const;

    // Advanced Components & Lifecycle
    void AddRotation(uint32_t entityID, float speed, int direction = 1, int mode = 0);
    void AddOscillation(uint32_t entityID, const TEVector2 &axis, float amplitude, float frequency);
    void AddProjectile(uint32_t entityID, bool faceVelocity, float speed, float maxSpeed, float bounceFactor);
    void AddPhysicalMaterial(uint32_t entityID, float staticFriction, float dynamicFriction, float restitution);
    void AddForceField(uint32_t entityID, int type, float strength, float radius);
    void WakeBody(uint32_t entityID);
    void WakeTouching(uint32_t entityID);
    bool IsSleeping(uint32_t entityID);

    // Soft Body System
    uint32_t CreateSoftBodyBlob(const TEVector2 &center, float radius, int nodeCount, float compliance,
                                float jointCompliance, float nodeRadius);
    uint32_t CreateSoftBodyShapeMatched(const TEVector2 &center, float *verticesX, float *verticesY, int vertexCount,
                                        float stiffness, float nodeRadius);
    int GetSoftBodyNodeCount(uint32_t softBodyEntityID);
    uint32_t GetSoftBodyNode(uint32_t softBodyEntityID, int nodeIndex);

    // Raycasting & Spatial Sweeps
    bool Raycast(const TEVector2 &start, const TEVector2 &direction, float maxDistance, TEVector2 &hitPoint,
                 TEVector2 &hitNormal, float &fraction, uint32_t &hitEntityID);

    // Lightweight backend-agnostic particle / raw body API (zero RigidBody string overhead, world meters)
    void SetCollisionBeginCallback(PhysicsCollisionCallback callback, void *userData);
    uint32 AddChainColliderBody(const TEVector2 &position, const TEArray<TEVector2> &points, float restitution = 0.2f,
                                float friction = 0.3f);
    uint32 AddForceFieldPoint(const TEVector2 &position, int type, float strength, float radius);
    uint32 AddCircleParticleBody(const TEVector2 &position, const TEVector2 &velocity, float radius, float mass,
                                 float linearDamping, float restitution, float friction);
    bool GetRawBodyState(uint32 bodyID, TEVector2 &outPosition, TEVector2 &outVelocity) const;
    void SetRawBodyVelocity(uint32 bodyID, const TEVector2 &velocity);
    void RemoveRawBody(uint32 bodyID);

    TESpatialHitResult SweepLine(const TEVector2 &start, const TEVector2 &end);
    TEArray<TESpatialHitResult> MultiSweepLine(const TEVector2 &start, const TEVector2 &end);

    TESpatialHitResult SweepCircle(const TEVector2 &start, const TEVector2 &end, const TEVector2 &radius = {1.0f, 1.0f},
                                   float angleRadians = 0.0f);
    TEArray<TESpatialHitResult> MultiSweepCircle(const TEVector2 &start, const TEVector2 &end,
                                                 const TEVector2 &radius = {1.0f, 1.0f}, float angleRadians = 0.0f);

    TESpatialHitResult SweepBox(const TEVector2 &start, const TEVector2 &end, const TEVector2 &halfExtents,
                                float angleRadians = 0.0f);
    TEArray<TESpatialHitResult> MultiSweepBox(const TEVector2 &start, const TEVector2 &end,
                                              const TEVector2 &halfExtents, float angleRadians = 0.0f);

    TESpatialHitResult SweepCustom(const TEVector2 &start, const TEVector2 &end, const CollisionShape &shape,
                                   float angleRadians = 0.0f);
    TEArray<TESpatialHitResult> MultiSweepCustom(const TEVector2 &start, const TEVector2 &end,
                                                 const CollisionShape &shape, float angleRadians = 0.0f);

private:
    TEArray<RigidBody> m_Bodies;
    TEMap<uint32, size_t> m_VeloxToIndex;
    TEMap<uint64, uint32> m_EntityToVelox;
    TEVector2 m_Gravity = {0.0f, -9.81f};
    void *m_VeloxWorld = nullptr;
    PhysicsCollisionCallback m_CollisionBeginCallback = nullptr;
    void *m_CollisionBeginUserData = nullptr;

    void ResolveCollisions();
};
