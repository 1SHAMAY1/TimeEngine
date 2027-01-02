#include "PreRequisites.h"
#include "PhysicsWorld.hpp"
#include "Log.h"
#include "Threading/TaskSystem.hpp"
#include "Time/Instrumentor.hpp"
#include "MathUtils.hpp"
#include <velox/VeloxAPI.h>

// Velox's XPBD solver, sleep thresholds (4.0 px/s), contact slop (0.1 px), and
// CCD offsets (0.5 px) are tuned for pixel units (~100 px = 1 m, gravity ~980).
static constexpr float kVeloxPixelsPerMeter = 100.0f;
static constexpr float kVeloxMetersPerPixel = 1.0f / kVeloxPixelsPerMeter;

PhysicsWorld::PhysicsWorld()
{
    m_VeloxWorld = Velox_CreateWorld();
    if (m_VeloxWorld)
    {
        Velox_SetGravity((VeloxWorld *)m_VeloxWorld, m_Gravity.x * kVeloxPixelsPerMeter,
                         m_Gravity.y * kVeloxPixelsPerMeter);
    }
}

PhysicsWorld::~PhysicsWorld()
{
    if (m_VeloxWorld)
    {
        Velox_DestroyWorld((VeloxWorld *)m_VeloxWorld);
        m_VeloxWorld = nullptr;
    }
}

uint32 PhysicsWorld::AddBody(const RigidBody &bodyDesc)
{
    RigidBody stored = bodyDesc;
    uint32 id = 0;

    if (m_VeloxWorld)
    {
        // 1. Create Velox Entity
        id = Velox_CreateEntity((VeloxWorld *)m_VeloxWorld);
        stored.m_VeloxEntityID = id;

        // 2. Add Transform Component (converted to Velox pixel units)
        Velox_AddTransform((VeloxWorld *)m_VeloxWorld, id, stored.Position.x * kVeloxPixelsPerMeter,
                           stored.Position.y * kVeloxPixelsPerMeter, stored.Rotation);

        // 3. Add RigidBody Component
        Velox_AddRigidBody((VeloxWorld *)m_VeloxWorld, id, stored.Mass, stored.IsStatic);
        Velox_SetFixedRotation((VeloxWorld *)m_VeloxWorld, id, stored.FixedRotation);

        // 4. Add Movement Component (stores velocity & damping)
        Velox_AddMovement((VeloxWorld *)m_VeloxWorld, id);
        Velox_SetVelocity((VeloxWorld *)m_VeloxWorld, id, stored.Velocity.x * kVeloxPixelsPerMeter,
                          stored.Velocity.y * kVeloxPixelsPerMeter);
        Velox_SetDamping((VeloxWorld *)m_VeloxWorld, id, stored.LinearDamping, stored.AngularDamping);

        // 5. Add Physical Material Component
        Velox_AddPhysicalMaterial((VeloxWorld *)m_VeloxWorld, id, stored.StaticFriction, stored.DynamicFriction,
                                  stored.Restitution);

        // 6. Add Collider Component depending on shape (converted to Velox pixel units)
        if (stored.Shape.type == CollisionType::AABB)
        {
            float width = (stored.Shape.aabb.max.x - stored.Shape.aabb.min.x) * kVeloxPixelsPerMeter;
            float height = (stored.Shape.aabb.max.y - stored.Shape.aabb.min.y) * kVeloxPixelsPerMeter;
            Velox_AddBoxCollider((VeloxWorld *)m_VeloxWorld, id, width, height);
        }
        else if (stored.Shape.type == CollisionType::Circle)
        {
            Velox_AddCircleCollider((VeloxWorld *)m_VeloxWorld, id, stored.Shape.circle.radius * kVeloxPixelsPerMeter);
        }
        else if (stored.Shape.type == CollisionType::Triangle)
        {
            float verticesX[3] = {stored.Shape.triangle.points[0].x * kVeloxPixelsPerMeter,
                                  stored.Shape.triangle.points[1].x * kVeloxPixelsPerMeter,
                                  stored.Shape.triangle.points[2].x * kVeloxPixelsPerMeter};
            float verticesY[3] = {stored.Shape.triangle.points[0].y * kVeloxPixelsPerMeter,
                                  stored.Shape.triangle.points[1].y * kVeloxPixelsPerMeter,
                                  stored.Shape.triangle.points[2].y * kVeloxPixelsPerMeter};
            Velox_AddPolygonCollider((VeloxWorld *)m_VeloxWorld, id, verticesX, verticesY, 3);
        }
        else if (stored.Shape.type == CollisionType::Polygon)
        {
            TEArray<float> verticesX;
            TEArray<float> verticesY;
            for (const auto &pt : stored.Shape.polygon.points)
            {
                verticesX.Add(pt.x * kVeloxPixelsPerMeter);
                verticesY.Add(pt.y * kVeloxPixelsPerMeter);
            }
            if (!verticesX.IsEmpty())
            {
                Velox_AddPolygonCollider((VeloxWorld *)m_VeloxWorld, id, verticesX.Data(), verticesY.Data(),
                                         (int)verticesX.Size());
            }
        }
        else
        {
            TE_CORE_WARN("PhysicsWorld::AddBody: entity {} has no collider shape defined; skipping collider creation.",
                         id);
        }

        if (!stored.IsStatic)
        {
            Velox_WakeBody((VeloxWorld *)m_VeloxWorld, id);
        }
    }

    const size_t newIdx = m_Bodies.Num();
    m_Bodies.Add(TEMove(stored));
    if (id != 0)
    {
        m_VeloxToIndex[id] = newIdx;
        if (m_Bodies[newIdx].OwnerEntityID != 0)
            m_EntityToVelox[m_Bodies[newIdx].OwnerEntityID] = id;
    }
    return id;
}

void PhysicsWorld::RemoveBody(uint32 veloxEntityID)
{
    if (veloxEntityID == 0)
        return;

    if (const size_t *idxPtr = m_VeloxToIndex.Find(veloxEntityID))
    {
        const size_t idx = *idxPtr;
        const size_t lastIdx = m_Bodies.Num() - 1;
        if (m_Bodies[idx].OwnerEntityID != 0)
            m_EntityToVelox.Remove(m_Bodies[idx].OwnerEntityID);

        if (idx != lastIdx)
        {
            m_Bodies[idx] = TEMove(m_Bodies[lastIdx]);
            if (m_Bodies[idx].m_VeloxEntityID != 0)
                m_VeloxToIndex[m_Bodies[idx].m_VeloxEntityID] = idx;
        }
        m_Bodies.PopBack();
        m_VeloxToIndex.Remove(veloxEntityID);
    }

    if (m_VeloxWorld)
    {
        Velox_DestroyEntity((VeloxWorld *)m_VeloxWorld, veloxEntityID);
    }
}

RigidBody *PhysicsWorld::GetBody(uint32 veloxEntityID)
{
    if (const size_t *idxPtr = m_VeloxToIndex.Find(veloxEntityID))
    {
        if (*idxPtr < m_Bodies.Num())
            return &m_Bodies[*idxPtr];
    }
    return nullptr;
}

const RigidBody *PhysicsWorld::GetBody(uint32 veloxEntityID) const
{
    if (const size_t *idxPtr = m_VeloxToIndex.Find(veloxEntityID))
    {
        if (*idxPtr < m_Bodies.Num())
            return &m_Bodies[*idxPtr];
    }
    return nullptr;
}

uint32 PhysicsWorld::FindBodyByEntity(uint64 ownerEntityID) const
{
    if (const uint32 *found = m_EntityToVelox.Find(ownerEntityID))
        return *found;
    return 0;
}

void PhysicsWorld::ApplyForce(uint32 veloxEntityID, const TEVector2 &force)
{
    if (RigidBody *body = GetBody(veloxEntityID))
    {
        body->ApplyForce(force);
    }
}

void PhysicsWorld::Step(float dt)
{
    TE_PROFILE_CATEGORY("Physics", "PhysicsWorld::Step");
    if (!m_VeloxWorld)
        return;

    TETimePoint startTime = TETimePoint::Now();

    // 1. Sync manual forces/velocities for dynamic bodies
    for (size_t i = 0; i < m_Bodies.Num(); ++i)
    {
        RigidBody &body = m_Bodies[i];
        if (body.m_VeloxEntityID != 0 && !body.IsStatic && (body.Force.x != 0.0f || body.Force.y != 0.0f))
        {
            if (body.Mass > 0.0f)
            {
                body.Velocity += (body.Force / body.Mass) * dt;
                Velox_SetVelocity((VeloxWorld *)m_VeloxWorld, body.m_VeloxEntityID,
                                  body.Velocity.x * kVeloxPixelsPerMeter, body.Velocity.y * kVeloxPixelsPerMeter);
            }
            body.Force = {0.0f, 0.0f};
        }
    }

    // 2. Step Velox Simulation (on dedicated PhysicsThread when active)
    if (TaskSystem::IsPhysicsThreadRunning())
    {
        TaskSystem::ExecuteOnPhysicsThreadBlocking([this, dt]() { Velox_Step((VeloxWorld *)m_VeloxWorld, dt); });
    }
    else
    {
        Velox_Step((VeloxWorld *)m_VeloxWorld, dt);
    }

    // 3. Query simulated results back to contiguous RigidBody value storage
    for (size_t i = 0; i < m_Bodies.Num(); ++i)
    {
        RigidBody &body = m_Bodies[i];
        if (body.m_VeloxEntityID != 0 && !body.IsStatic)
        {
            bool sleeping = Velox_IsSleeping((VeloxWorld *)m_VeloxWorld, body.m_VeloxEntityID);
            if (!sleeping || !body.IsSleeping)
            {
                float x = 0.0f, y = 0.0f, rot = 0.0f;
                Velox_GetPosition((VeloxWorld *)m_VeloxWorld, body.m_VeloxEntityID, &x, &y, &rot);
                body.Position = {x * kVeloxMetersPerPixel, y * kVeloxMetersPerPixel};
                body.Rotation = rot;

                float vx = 0.0f, vy = 0.0f, angVel = 0.0f;
                Velox_GetVelocity((VeloxWorld *)m_VeloxWorld, body.m_VeloxEntityID, &vx, &vy, &angVel);
                body.Velocity = {vx * kVeloxMetersPerPixel, vy * kVeloxMetersPerPixel};
                body.AngularVelocity = angVel;
            }
            body.IsSleeping = sleeping;
        }
    }

    TETimePoint endTime = TETimePoint::Now();
    float durationMs = (endTime - startTime).AsMillisecondsF();

    Instrumentor::Get().RecordPhysicsTime(durationMs);
}

void PhysicsWorld::ResolveCollisions()
{
    // Resolving is fully handled inside Velox_Step via XPBD solver now
}

void PhysicsWorld::SetGravity(const TEVector2 &gravity)
{
    m_Gravity = gravity;
    if (m_VeloxWorld)
    {
        Velox_SetGravity((VeloxWorld *)m_VeloxWorld, m_Gravity.x * kVeloxPixelsPerMeter,
                         m_Gravity.y * kVeloxPixelsPerMeter);
    }
}

void PhysicsWorld::SetBodyTransform(uint32_t veloxEntityID, const TEVector2 &position, float rotationRadians)
{
    if (RigidBody *body = GetBody(veloxEntityID))
    {
        body->Position = position;
        body->Rotation = rotationRadians;
    }
    if (m_VeloxWorld && veloxEntityID != 0)
    {
        Velox_SetTransform((VeloxWorld *)m_VeloxWorld, veloxEntityID, position.x * kVeloxPixelsPerMeter,
                           position.y * kVeloxPixelsPerMeter, rotationRadians);
    }
}

void PhysicsWorld::SetBodyVelocity(uint32_t veloxEntityID, const TEVector2 &velocity)
{
    if (RigidBody *body = GetBody(veloxEntityID))
    {
        body->Velocity = velocity;
    }
    if (m_VeloxWorld && veloxEntityID != 0)
    {
        Velox_SetVelocity((VeloxWorld *)m_VeloxWorld, veloxEntityID, velocity.x * kVeloxPixelsPerMeter,
                          velocity.y * kVeloxPixelsPerMeter);
    }
}

void PhysicsWorld::SetBodyFixedRotation(uint32_t veloxEntityID, bool fixedRotation)
{
    if (RigidBody *body = GetBody(veloxEntityID))
    {
        body->FixedRotation = fixedRotation;
    }
    if (m_VeloxWorld && veloxEntityID != 0)
    {
        Velox_SetFixedRotation((VeloxWorld *)m_VeloxWorld, veloxEntityID, fixedRotation);
    }
}

TEArray<uint64_t> PhysicsWorld::OverlapBox(const TEVector2 &center, const TEVector2 &halfExtents,
                                           uint64_t ignoreEntityID) const
{
    TEArray<uint64_t> overlapping;
    const TEVector2 qMin = {center.x - halfExtents.x, center.y - halfExtents.y};
    const TEVector2 qMax = {center.x + halfExtents.x, center.y + halfExtents.y};

    for (size_t i = 0; i < m_Bodies.Num(); ++i)
    {
        const RigidBody *body = &m_Bodies[i];

        const uint64_t entityId = (body->OwnerEntityID != 0) ? body->OwnerEntityID : body->m_VeloxEntityID;
        if (ignoreEntityID != 0 && entityId == ignoreEntityID)
            continue;

        bool hit = false;
        const auto &s = body->Shape;
        if (s.type == CollisionType::Circle)
        {
            TEVector2 c = body->Position + s.circle.center;
            float cx = Max(qMin.x, Min(c.x, qMax.x));
            float cy = Max(qMin.y, Min(c.y, qMax.y));
            float dx = c.x - cx;
            float dy = c.y - cy;
            hit = (dx * dx + dy * dy) <= (s.circle.radius * s.circle.radius);
        }
        else if (s.type == CollisionType::AABB)
        {
            TEVector2 bMin = body->Position + s.aabb.min;
            TEVector2 bMax = body->Position + s.aabb.max;
            hit = (qMin.x <= bMax.x && qMax.x >= bMin.x && qMin.y <= bMax.y && qMax.y >= bMin.y);
        }
        else
        {
            // Fallback bounding box around body origin (matching AddBody default half-extents of 0.5 or 25.0)
            TEVector2 bMin = {body->Position.x - 25.0f, body->Position.y - 25.0f};
            TEVector2 bMax = {body->Position.x + 25.0f, body->Position.y + 25.0f};
            hit = (qMin.x <= bMax.x && qMax.x >= bMin.x && qMin.y <= bMax.y && qMax.y >= bMin.y);
        }

        if (hit)
        {
            overlapping.Add(entityId);
        }
    }

    return overlapping;
}

void PhysicsWorld::AddDistanceJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &anchorA,
                                    const TEVector2 &anchorB, float targetDistance, float compliance)
{
    if (m_VeloxWorld)
    {
        Velox_AddDistanceJoint((VeloxWorld *)m_VeloxWorld, entityA, entityB, anchorA.x, anchorA.y, anchorB.x, anchorB.y,
                               targetDistance, compliance);
    }
}

void PhysicsWorld::AddRevoluteJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &anchorA,
                                    const TEVector2 &anchorB, float compliance, bool limitsEnabled, float lowerAngle,
                                    float upperAngle, bool enableMotor, float motorSpeed, float maxMotorTorque)
{
    if (m_VeloxWorld)
    {
        Velox_AddRevoluteJoint((VeloxWorld *)m_VeloxWorld, entityA, entityB, anchorA.x, anchorA.y, anchorB.x, anchorB.y,
                               compliance, limitsEnabled, lowerAngle, upperAngle, enableMotor, motorSpeed,
                               maxMotorTorque);
    }
}

void PhysicsWorld::AddPrismaticJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &anchorA,
                                     const TEVector2 &anchorB, const TEVector2 &axisA, float compliance,
                                     bool limitsEnabled, float minTranslation, float maxTranslation, bool enableMotor,
                                     float motorSpeed, float maxMotorForce)
{
    if (m_VeloxWorld)
    {
        Velox_AddPrismaticJoint((VeloxWorld *)m_VeloxWorld, entityA, entityB, anchorA.x, anchorA.y, anchorB.x,
                                anchorB.y, axisA.x, axisA.y, compliance, limitsEnabled, minTranslation, maxTranslation,
                                enableMotor, motorSpeed, maxMotorForce);
    }
}

void PhysicsWorld::AddGearJoint(uint32_t entityA, uint32_t entityB, float gearRatio, float compliance)
{
    if (m_VeloxWorld)
    {
        Velox_AddGearJoint((VeloxWorld *)m_VeloxWorld, entityA, entityB, gearRatio, compliance);
    }
}

void PhysicsWorld::AddPulleyJoint(uint32_t entityA, uint32_t entityB, const TEVector2 &groundA,
                                  const TEVector2 &groundB, const TEVector2 &anchorA, const TEVector2 &anchorB,
                                  float ratio, float totalLength, float compliance)
{
    if (m_VeloxWorld)
    {
        Velox_AddPulleyJoint((VeloxWorld *)m_VeloxWorld, entityA, entityB, groundA.x, groundA.y, groundB.x, groundB.y,
                             anchorA.x, anchorA.y, anchorB.x, anchorB.y, ratio, totalLength, compliance);
    }
}

void PhysicsWorld::SetColliderSensor(uint32_t entityID, bool isSensor)
{
    if (m_VeloxWorld)
    {
        Velox_SetColliderSensor((VeloxWorld *)m_VeloxWorld, entityID, isSensor);
    }
}

void PhysicsWorld::SetColliderGroupId(uint32_t entityID, int groupId)
{
    if (m_VeloxWorld)
    {
        Velox_SetColliderGroupId((VeloxWorld *)m_VeloxWorld, entityID, groupId);
    }
}

void PhysicsWorld::AddRotation(uint32_t entityID, float speed, int direction, int mode)
{
    if (m_VeloxWorld)
    {
        Velox_AddRotation((VeloxWorld *)m_VeloxWorld, entityID, speed, direction, mode);
    }
}

void PhysicsWorld::AddOscillation(uint32_t entityID, const TEVector2 &axis, float amplitude, float frequency)
{
    if (m_VeloxWorld)
    {
        Velox_AddOscillation((VeloxWorld *)m_VeloxWorld, entityID, axis.x, axis.y, amplitude, frequency);
    }
}

void PhysicsWorld::AddProjectile(uint32_t entityID, bool faceVelocity, float speed, float maxSpeed, float bounceFactor)
{
    if (m_VeloxWorld)
    {
        Velox_AddProjectile((VeloxWorld *)m_VeloxWorld, entityID, faceVelocity, speed, maxSpeed, bounceFactor);
    }
}

void PhysicsWorld::AddPhysicalMaterial(uint32_t entityID, float staticFriction, float dynamicFriction,
                                       float restitution)
{
    if (m_VeloxWorld)
    {
        Velox_AddPhysicalMaterial((VeloxWorld *)m_VeloxWorld, entityID, staticFriction, dynamicFriction, restitution);
    }
}

void PhysicsWorld::AddForceField(uint32_t entityID, int type, float strength, float radius)
{
    if (m_VeloxWorld)
    {
        Velox_AddForceField((VeloxWorld *)m_VeloxWorld, entityID, type, strength, radius);
    }
}

void PhysicsWorld::WakeBody(uint32_t entityID)
{
    if (m_VeloxWorld)
    {
        Velox_WakeBody((VeloxWorld *)m_VeloxWorld, entityID);
    }
}

void PhysicsWorld::WakeTouching(uint32_t entityID)
{
    if (m_VeloxWorld)
    {
        Velox_WakeTouching((VeloxWorld *)m_VeloxWorld, entityID);
    }
}

bool PhysicsWorld::IsSleeping(uint32_t entityID)
{
    if (m_VeloxWorld)
    {
        return Velox_IsSleeping((VeloxWorld *)m_VeloxWorld, entityID);
    }
    return false;
}

uint32_t PhysicsWorld::CreateSoftBodyBlob(const TEVector2 &center, float radius, int nodeCount, float compliance,
                                          float jointCompliance, float nodeRadius)
{
    if (m_VeloxWorld)
    {
        return Velox_CreateSoftBodyBlob((VeloxWorld *)m_VeloxWorld, center.x, center.y, radius, nodeCount, compliance,
                                        jointCompliance, nodeRadius);
    }
    return 0;
}

uint32_t PhysicsWorld::CreateSoftBodyShapeMatched(const TEVector2 &center, float *verticesX, float *verticesY,
                                                  int vertexCount, float stiffness, float nodeRadius)
{
    if (m_VeloxWorld)
    {
        return Velox_CreateSoftBodyShapeMatched((VeloxWorld *)m_VeloxWorld, center.x, center.y, verticesX, verticesY,
                                                vertexCount, stiffness, nodeRadius);
    }
    return 0;
}

int PhysicsWorld::GetSoftBodyNodeCount(uint32_t softBodyEntityID)
{
    if (m_VeloxWorld)
    {
        return Velox_GetSoftBodyNodeCount((VeloxWorld *)m_VeloxWorld, softBodyEntityID);
    }
    return 0;
}

uint32_t PhysicsWorld::GetSoftBodyNode(uint32_t softBodyEntityID, int nodeIndex)
{
    if (m_VeloxWorld)
    {
        return Velox_GetSoftBodyNode((VeloxWorld *)m_VeloxWorld, softBodyEntityID, nodeIndex);
    }
    return 0;
}

bool PhysicsWorld::Raycast(const TEVector2 &start, const TEVector2 &direction, float maxDistance, TEVector2 &hitPoint,
                           TEVector2 &hitNormal, float &fraction, uint32_t &hitEntityID)
{
    if (m_VeloxWorld)
    {
        return Velox_Raycast((VeloxWorld *)m_VeloxWorld, start.x, start.y, direction.x, direction.y, maxDistance,
                             &hitPoint.x, &hitPoint.y, &hitNormal.x, &hitNormal.y, &fraction, &hitEntityID);
    }
    TEVector2 end = start + direction * maxDistance;
    TESpatialHitResult hit = SweepLine(start, end);
    if (hit.Hit)
    {
        hitPoint = hit.Point;
        hitNormal = hit.Normal;
        fraction = hit.Fraction;
        hitEntityID = hit.EntityID;
        return true;
    }
    return false;
}

static inline float Cross2D(const TEVector2 &a, const TEVector2 &b) { return a.x * b.y - a.y * b.x; }

static inline float Dot2D(const TEVector2 &a, const TEVector2 &b) { return a.x * b.x + a.y * b.y; }

static inline TEVector2 RotateVec2(const TEVector2 &v, float rad)
{
    float c = Cos(rad);
    float s = Sin(rad);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

static bool RaycastSegment(const TEVector2 &p, const TEVector2 &d, const TEVector2 &a, const TEVector2 &b, float &outT,
                           TEVector2 &outNormal)
{
    TEVector2 edge = {b.x - a.x, b.y - a.y};
    float denom = Cross2D(d, edge);
    if (Abs(denom) < 1e-6f)
        return false;

    TEVector2 ap = {a.x - p.x, a.y - p.y};
    float t = Cross2D(ap, edge) / denom;
    float u = Cross2D(ap, d) / denom;

    if (t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f)
    {
        outT = t;
        TEVector2 normal = {-edge.y, edge.x};
        float len = Sqrt(normal.x * normal.x + normal.y * normal.y);
        if (len > 1e-6f)
            normal = normal / len;
        if (Dot2D(normal, d) > 0.0f)
            normal = -normal;
        outNormal = normal;
        return true;
    }
    return false;
}

static bool RaycastCircle(const TEVector2 &p, const TEVector2 &d, const TEVector2 &center, float radius, float &outT,
                          TEVector2 &outNormal, bool &outPenetrating)
{
    TEVector2 f = {p.x - center.x, p.y - center.y};
    float a = Dot2D(d, d);
    float b = 2.0f * Dot2D(f, d);
    float c = Dot2D(f, f) - radius * radius;

    if (c <= 0.0f)
    {
        outT = 0.0f;
        outPenetrating = true;
        float flen = Sqrt(f.x * f.x + f.y * f.y);
        outNormal = (flen > 1e-6f) ? (f / flen) : TEVector2{0.0f, 1.0f};
        return true;
    }

    if (a < 1e-6f)
        return false;

    float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f)
        return false;

    float sqrtDisc = Sqrt(disc);
    float t = (-b - sqrtDisc) / (2.0f * a);
    if (t >= 0.0f && t <= 1.0f)
    {
        outT = t;
        outPenetrating = false;
        TEVector2 hitP = p + d * t;
        TEVector2 diff = hitP - center;
        float len = Sqrt(diff.x * diff.x + diff.y * diff.y);
        outNormal = (len > 1e-6f) ? (diff / len) : TEVector2{0.0f, 1.0f};
        return true;
    }
    return false;
}

static void GetBodyPolygonPoints(const RigidBody *body, TEArray<TEVector2> &outPoints)
{
    outPoints.Clear();
    TEVector2 pos = body->Position;
    const auto &s = body->Shape;

    if (s.type == CollisionType::AABB)
    {
        outPoints.Add(pos + s.aabb.min);
        outPoints.Add(pos + TEVector2{s.aabb.max.x, s.aabb.min.y});
        outPoints.Add(pos + s.aabb.max);
        outPoints.Add(pos + TEVector2{s.aabb.min.x, s.aabb.max.y});
    }
    else if (s.type == CollisionType::Triangle)
    {
        outPoints.Add(pos + s.triangle.points[0]);
        outPoints.Add(pos + s.triangle.points[1]);
        outPoints.Add(pos + s.triangle.points[2]);
    }
    else if (s.type == CollisionType::Polygon)
    {
        for (size_t i = 0; i < s.polygon.points.Num(); ++i)
            outPoints.Add(pos + s.polygon.points[i]);
    }
}

TESpatialHitResult PhysicsWorld::SweepLine(const TEVector2 &start, const TEVector2 &end)
{
    auto results = MultiSweepLine(start, end);
    if (!results.IsEmpty())
        return results[0];
    return TESpatialHitResult{};
}

TEArray<TESpatialHitResult> PhysicsWorld::MultiSweepLine(const TEVector2 &start, const TEVector2 &end)
{
    TEArray<TESpatialHitResult> hits;
    TEVector2 delta = end - start;
    float totalDist = Sqrt(delta.x * delta.x + delta.y * delta.y);

    for (size_t bIdx = 0; bIdx < m_Bodies.Num(); ++bIdx)
    {
        const RigidBody *body = &m_Bodies[bIdx];

        TESpatialHitResult hit;
        hit.EntityID = (body->OwnerEntityID != 0) ? static_cast<uint32_t>(body->OwnerEntityID) : body->m_VeloxEntityID;
        hit.EntityName = body->EntityName;
        hit.EntityTag = body->EntityTag;
        const auto &s = body->Shape;

        if (s.type == CollisionType::Circle)
        {
            float t = 0.0f;
            TEVector2 normal;
            bool penetrating = false;
            if (RaycastCircle(start, delta, body->Position + s.circle.center, s.circle.radius, t, normal, penetrating))
            {
                hit.Hit = true;
                hit.Fraction = t;
                hit.Distance = t * totalDist;
                hit.Point = start + delta * t;
                hit.Normal = normal;
                hit.StartPenetrating = penetrating;
                hits.Add(hit);
            }
        }
        else
        {
            TEArray<TEVector2> pts;
            GetBodyPolygonPoints(body, pts);
            float minT = 2.0f;
            TEVector2 bestNorm;
            for (size_t i = 0; i < pts.Num(); ++i)
            {
                size_t next = (i + 1) % pts.Num();
                float t = 0.0f;
                TEVector2 norm;
                if (RaycastSegment(start, delta, pts[i], pts[next], t, norm))
                {
                    if (t < minT)
                    {
                        minT = t;
                        bestNorm = norm;
                    }
                }
            }
            if (minT <= 1.0f)
            {
                hit.Hit = true;
                hit.Fraction = minT;
                hit.Distance = minT * totalDist;
                hit.Point = start + delta * minT;
                hit.Normal = bestNorm;
                hits.Add(hit);
            }
        }
    }

    hits.SortBy([](const TESpatialHitResult &a, const TESpatialHitResult &b) { return a.Fraction < b.Fraction; });

    return hits;
}

TESpatialHitResult PhysicsWorld::SweepCircle(const TEVector2 &start, const TEVector2 &end, const TEVector2 &radius,
                                             float angleRadians)
{
    auto results = MultiSweepCircle(start, end, radius, angleRadians);
    if (!results.IsEmpty())
        return results[0];
    return TESpatialHitResult{};
}

TEArray<TESpatialHitResult> PhysicsWorld::MultiSweepCircle(const TEVector2 &start, const TEVector2 &end,
                                                           const TEVector2 &radius, float angleRadians)
{
    TEArray<TESpatialHitResult> hits;
    TEVector2 delta = end - start;
    float totalDist = Sqrt(delta.x * delta.x + delta.y * delta.y);
    float avgRadius = (radius.x + radius.y) * 0.5f;

    for (size_t bIdx = 0; bIdx < m_Bodies.Num(); ++bIdx)
    {
        const RigidBody *body = &m_Bodies[bIdx];

        TESpatialHitResult hit;
        hit.EntityID = (body->OwnerEntityID != 0) ? static_cast<uint32_t>(body->OwnerEntityID) : body->m_VeloxEntityID;
        hit.EntityName = body->EntityName;
        hit.EntityTag = body->EntityTag;
        const auto &s = body->Shape;

        if (s.type == CollisionType::Circle)
        {
            float t = 0.0f;
            TEVector2 normal;
            bool penetrating = false;
            float combRadius = s.circle.radius + avgRadius;
            if (RaycastCircle(start, delta, body->Position + s.circle.center, combRadius, t, normal, penetrating))
            {
                hit.Hit = true;
                hit.Fraction = t;
                hit.Distance = t * totalDist;
                hit.Point = start + delta * t - normal * avgRadius;
                hit.Normal = normal;
                hit.StartPenetrating = penetrating;
                hits.Add(hit);
            }
        }
        else
        {
            TEArray<TEVector2> pts;
            GetBodyPolygonPoints(body, pts);
            float minT = 2.0f;
            TEVector2 bestNorm;

            for (size_t i = 0; i < pts.Num(); ++i)
            {
                size_t next = (i + 1) % pts.Num();
                TEVector2 edge = pts[next] - pts[i];
                float elen = Sqrt(edge.x * edge.x + edge.y * edge.y);
                if (elen > 1e-6f)
                {
                    TEVector2 enorm = {-edge.y / elen, edge.x / elen};
                    TEVector2 offsetA = pts[i] + enorm * avgRadius;
                    TEVector2 offsetB = pts[next] + enorm * avgRadius;

                    float t = 0.0f;
                    TEVector2 norm;
                    if (RaycastSegment(start, delta, offsetA, offsetB, t, norm))
                    {
                        if (t < minT)
                        {
                            minT = t;
                            bestNorm = norm;
                        }
                    }
                }

                float t = 0.0f;
                TEVector2 norm;
                bool pen = false;
                if (RaycastCircle(start, delta, pts[i], avgRadius, t, norm, pen))
                {
                    if (t < minT)
                    {
                        minT = t;
                        bestNorm = norm;
                    }
                }
            }

            if (minT <= 1.0f)
            {
                hit.Hit = true;
                hit.Fraction = minT;
                hit.Distance = minT * totalDist;
                hit.Point = start + delta * minT - bestNorm * avgRadius;
                hit.Normal = bestNorm;
                hits.Add(hit);
            }
        }
    }

    hits.SortBy([](const TESpatialHitResult &a, const TESpatialHitResult &b) { return a.Fraction < b.Fraction; });

    return hits;
}

TESpatialHitResult PhysicsWorld::SweepBox(const TEVector2 &start, const TEVector2 &end, const TEVector2 &halfExtents,
                                          float angleRadians)
{
    auto results = MultiSweepBox(start, end, halfExtents, angleRadians);
    if (!results.IsEmpty())
        return results[0];
    return TESpatialHitResult{};
}

TEArray<TESpatialHitResult> PhysicsWorld::MultiSweepBox(const TEVector2 &start, const TEVector2 &end,
                                                        const TEVector2 &halfExtents, float angleRadians)
{
    TEArray<TESpatialHitResult> hits;
    TEVector2 delta = end - start;
    float totalDist = Sqrt(delta.x * delta.x + delta.y * delta.y);

    // Construct oriented box vertices relative to center
    TEVector2 localVerts[4] = {RotateVec2({-halfExtents.x, -halfExtents.y}, angleRadians),
                               RotateVec2({halfExtents.x, -halfExtents.y}, angleRadians),
                               RotateVec2({halfExtents.x, halfExtents.y}, angleRadians),
                               RotateVec2({-halfExtents.x, halfExtents.y}, angleRadians)};

    for (size_t bIdx = 0; bIdx < m_Bodies.Num(); ++bIdx)
    {
        const RigidBody *body = &m_Bodies[bIdx];

        TESpatialHitResult hit;
        hit.EntityID = (body->OwnerEntityID != 0) ? static_cast<uint32_t>(body->OwnerEntityID) : body->m_VeloxEntityID;
        hit.EntityName = body->EntityName;
        hit.EntityTag = body->EntityTag;
        const auto &s = body->Shape;
        float minT = 2.0f;
        TEVector2 bestNorm;

        if (s.type == CollisionType::Circle)
        {
            // Sweep all 4 box edges against target circle
            for (int vi = 0; vi < 4; ++vi)
            {
                TEVector2 vStart = start + localVerts[vi];
                float t = 0.0f;
                TEVector2 norm;
                bool pen = false;
                if (RaycastCircle(vStart, delta, body->Position + s.circle.center, s.circle.radius, t, norm, pen))
                {
                    if (t < minT)
                    {
                        minT = t;
                        bestNorm = norm;
                    }
                }
            }
        }
        else
        {
            TEArray<TEVector2> targetPts;
            GetBodyPolygonPoints(body, targetPts);

            // 1. Sweep box corner vertices against target polygon edges
            for (int vi = 0; vi < 4; ++vi)
            {
                TEVector2 vStart = start + localVerts[vi];
                for (size_t ti = 0; ti < targetPts.Num(); ++ti)
                {
                    size_t next = (ti + 1) % targetPts.Num();
                    float t = 0.0f;
                    TEVector2 norm;
                    if (RaycastSegment(vStart, delta, targetPts[ti], targetPts[next], t, norm))
                    {
                        if (t < minT)
                        {
                            minT = t;
                            bestNorm = norm;
                        }
                    }
                }
            }

            // 2. Reverse sweep: target polygon vertices against swept box edges
            for (size_t ti = 0; ti < targetPts.Num(); ++ti)
            {
                TEVector2 revDelta = -delta;
                for (int bi = 0; bi < 4; ++bi)
                {
                    int bNext = (bi + 1) % 4;
                    TEVector2 bEdgeA = start + localVerts[bi];
                    TEVector2 bEdgeB = start + localVerts[bNext];

                    float t = 0.0f;
                    TEVector2 norm;
                    if (RaycastSegment(targetPts[ti], revDelta, bEdgeA, bEdgeB, t, norm))
                    {
                        if (t < minT)
                        {
                            minT = t;
                            bestNorm = -norm;
                        }
                    }
                }
            }
        }

        if (minT <= 1.0f)
        {
            hit.Hit = true;
            hit.Fraction = minT;
            hit.Distance = minT * totalDist;
            hit.Point = start + delta * minT;
            hit.Normal = bestNorm;
            hits.Add(hit);
        }
    }

    hits.SortBy([](const TESpatialHitResult &a, const TESpatialHitResult &b) { return a.Fraction < b.Fraction; });

    return hits;
}

TESpatialHitResult PhysicsWorld::SweepCustom(const TEVector2 &start, const TEVector2 &end, const CollisionShape &shape,
                                             float angleRadians)
{
    auto results = MultiSweepCustom(start, end, shape, angleRadians);
    if (!results.IsEmpty())
        return results[0];
    return TESpatialHitResult{};
}

TEArray<TESpatialHitResult> PhysicsWorld::MultiSweepCustom(const TEVector2 &start, const TEVector2 &end,
                                                           const CollisionShape &shape, float angleRadians)
{
    if (shape.type == CollisionType::Circle)
    {
        return MultiSweepCircle(start, end, TEVector2(shape.circle.radius, shape.circle.radius), angleRadians);
    }
    else if (shape.type == CollisionType::AABB)
    {
        TEVector2 halfExtents = (shape.aabb.max - shape.aabb.min) * 0.5f;
        return MultiSweepBox(start, end, halfExtents, angleRadians);
    }

    // Dynamic polygon / triangle custom shape sweep
    TEArray<TEVector2> customVerts;
    if (shape.type == CollisionType::Triangle)
    {
        customVerts.Add(RotateVec2(shape.triangle.points[0], angleRadians));
        customVerts.Add(RotateVec2(shape.triangle.points[1], angleRadians));
        customVerts.Add(RotateVec2(shape.triangle.points[2], angleRadians));
    }
    else if (shape.type == CollisionType::Polygon)
    {
        for (size_t i = 0; i < shape.polygon.points.Num(); ++i)
        {
            customVerts.Add(RotateVec2(shape.polygon.points[i], angleRadians));
        }
    }

    if (customVerts.IsEmpty())
    {
        return MultiSweepLine(start, end);
    }

    TEArray<TESpatialHitResult> hits;
    TEVector2 delta = end - start;
    float totalDist = Sqrt(delta.x * delta.x + delta.y * delta.y);

    for (size_t bIdx = 0; bIdx < m_Bodies.Num(); ++bIdx)
    {
        const RigidBody *body = &m_Bodies[bIdx];

        TESpatialHitResult hit;
        hit.EntityID = (body->OwnerEntityID != 0) ? static_cast<uint32_t>(body->OwnerEntityID) : body->m_VeloxEntityID;
        hit.EntityName = body->EntityName;
        hit.EntityTag = body->EntityTag;
        float minT = 2.0f;
        TEVector2 bestNorm;

        TEArray<TEVector2> targetPts;
        GetBodyPolygonPoints(body, targetPts);

        // 1. Sweep custom shape vertices against target polygon edges
        for (size_t vi = 0; vi < customVerts.Num(); ++vi)
        {
            TEVector2 vStart = start + customVerts[vi];
            for (size_t ti = 0; ti < targetPts.Num(); ++ti)
            {
                size_t next = (ti + 1) % targetPts.Num();
                float t = 0.0f;
                TEVector2 norm;
                if (RaycastSegment(vStart, delta, targetPts[ti], targetPts[next], t, norm))
                {
                    if (t < minT)
                    {
                        minT = t;
                        bestNorm = norm;
                    }
                }
            }
        }

        // 2. Reverse sweep: target polygon vertices against swept custom shape edges
        for (size_t ti = 0; ti < targetPts.Num(); ++ti)
        {
            TEVector2 revDelta = -delta;
            for (size_t ci = 0; ci < customVerts.Num(); ++ci)
            {
                size_t cNext = (ci + 1) % customVerts.Num();
                TEVector2 cEdgeA = start + customVerts[ci];
                TEVector2 cEdgeB = start + customVerts[cNext];

                float t = 0.0f;
                TEVector2 norm;
                if (RaycastSegment(targetPts[ti], revDelta, cEdgeA, cEdgeB, t, norm))
                {
                    if (t < minT)
                    {
                        minT = t;
                        bestNorm = -norm;
                    }
                }
            }
        }

        if (minT <= 1.0f)
        {
            hit.Hit = true;
            hit.Fraction = minT;
            hit.Distance = minT * totalDist;
            hit.Point = start + delta * minT;
            hit.Normal = bestNorm;
            hits.Add(hit);
        }
    }

    hits.SortBy([](const TESpatialHitResult &a, const TESpatialHitResult &b) { return a.Fraction < b.Fraction; });

    return hits;
}

void PhysicsWorld::SetCollisionBeginCallback(PhysicsCollisionCallback callback, void *userData)
{
    m_CollisionBeginCallback = callback;
    m_CollisionBeginUserData = userData;
    if (!m_VeloxWorld)
        return;

    if (!callback)
    {
        Velox_SetCollisionBeginCallback((VeloxWorld *)m_VeloxWorld, nullptr, nullptr);
        return;
    }

    auto trampoline = [](Velox::EntityID entityA, Velox::EntityID entityB, float normalX, float normalY, void *ud)
    {
        PhysicsWorld *self = static_cast<PhysicsWorld *>(ud);
        if (self && self->m_CollisionBeginCallback)
            self->m_CollisionBeginCallback(entityA, entityB, TEVector2(normalX, normalY),
                                           self->m_CollisionBeginUserData);
    };
    Velox_SetCollisionBeginCallback((VeloxWorld *)m_VeloxWorld, trampoline, this);
}

uint32 PhysicsWorld::AddChainColliderBody(const TEVector2 &position, const TEArray<TEVector2> &points,
                                          float restitution, float friction)
{
    if (!m_VeloxWorld || points.Num() < 2)
        return 0;

    uint32 id = Velox_CreateEntity((VeloxWorld *)m_VeloxWorld);
    Velox_AddTransform((VeloxWorld *)m_VeloxWorld, id, position.x * kVeloxPixelsPerMeter,
                       position.y * kVeloxPixelsPerMeter, 0.0f);
    Velox_AddRigidBody((VeloxWorld *)m_VeloxWorld, id, 0.0f, true);
    Velox_AddPhysicalMaterial((VeloxWorld *)m_VeloxWorld, id, friction, friction, restitution);

    TEArray<float> px;
    TEArray<float> py;
    px.Resize(points.Num());
    py.Resize(points.Num());
    for (size_t i = 0; i < points.Num(); ++i)
    {
        px[i] = points[i].x * kVeloxPixelsPerMeter;
        py[i] = points[i].y * kVeloxPixelsPerMeter;
    }
    Velox_AddChainCollider((VeloxWorld *)m_VeloxWorld, id, px.Data(), py.Data(), static_cast<int>(points.Num()));
    return id;
}

uint32 PhysicsWorld::AddForceFieldPoint(const TEVector2 &position, int type, float strength, float radius)
{
    if (!m_VeloxWorld || radius <= 0.0f)
        return 0;

    uint32 id = Velox_CreateEntity((VeloxWorld *)m_VeloxWorld);
    Velox_AddTransform((VeloxWorld *)m_VeloxWorld, id, position.x * kVeloxPixelsPerMeter,
                       position.y * kVeloxPixelsPerMeter, 0.0f);
    Velox_AddForceField((VeloxWorld *)m_VeloxWorld, id, type, strength * kVeloxPixelsPerMeter,
                        radius * kVeloxPixelsPerMeter);
    return id;
}

uint32 PhysicsWorld::AddCircleParticleBody(const TEVector2 &position, const TEVector2 &velocity, float radius,
                                           float mass, float linearDamping, float restitution, float friction)
{
    if (!m_VeloxWorld)
        return 0;

    uint32 id = Velox_CreateEntity((VeloxWorld *)m_VeloxWorld);
    Velox_AddTransform((VeloxWorld *)m_VeloxWorld, id, position.x * kVeloxPixelsPerMeter,
                       position.y * kVeloxPixelsPerMeter, 0.0f);
    Velox_AddRigidBody((VeloxWorld *)m_VeloxWorld, id, Max(0.01f, mass), false);
    Velox_AddMovement((VeloxWorld *)m_VeloxWorld, id);
    Velox_SetVelocity((VeloxWorld *)m_VeloxWorld, id, velocity.x * kVeloxPixelsPerMeter,
                      velocity.y * kVeloxPixelsPerMeter);
    Velox_SetDamping((VeloxWorld *)m_VeloxWorld, id, Max(0.0f, linearDamping), 0.1f);
    Velox_AddPhysicalMaterial((VeloxWorld *)m_VeloxWorld, id, friction, friction, Clamp(restitution, 0.0f, 1.0f));
    Velox_AddCircleCollider((VeloxWorld *)m_VeloxWorld, id, Max(0.005f, radius) * kVeloxPixelsPerMeter);
    Velox_WakeBody((VeloxWorld *)m_VeloxWorld, id);
    return id;
}

bool PhysicsWorld::GetRawBodyState(uint32 bodyID, TEVector2 &outPosition, TEVector2 &outVelocity) const
{
    if (!m_VeloxWorld || bodyID == 0)
        return false;

    float x = 0.0f, y = 0.0f, rot = 0.0f;
    Velox_GetPosition((VeloxWorld *)m_VeloxWorld, bodyID, &x, &y, &rot);
    float vx = 0.0f, vy = 0.0f, av = 0.0f;
    Velox_GetVelocity((VeloxWorld *)m_VeloxWorld, bodyID, &vx, &vy, &av);
    outPosition = {x * kVeloxMetersPerPixel, y * kVeloxMetersPerPixel};
    outVelocity = {vx * kVeloxMetersPerPixel, vy * kVeloxMetersPerPixel};
    return true;
}

void PhysicsWorld::SetRawBodyVelocity(uint32 bodyID, const TEVector2 &velocity)
{
    if (!m_VeloxWorld || bodyID == 0)
        return;
    Velox_SetVelocity((VeloxWorld *)m_VeloxWorld, bodyID, velocity.x * kVeloxPixelsPerMeter,
                      velocity.y * kVeloxPixelsPerMeter);
}

void PhysicsWorld::RemoveRawBody(uint32 bodyID)
{
    if (!m_VeloxWorld || bodyID == 0)
        return;
    Velox_DestroyEntity((VeloxWorld *)m_VeloxWorld, bodyID);
}
