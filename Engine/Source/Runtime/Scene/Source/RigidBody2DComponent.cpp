#include "PreRequisites.h"
#include "RigidBody2DComponent.hpp"
#include "BoxColliderComponent.hpp"
#include "CircleColliderComponent.hpp"
#include "TriangleColliderComponent.hpp"
#include "PolygonColliderComponent.hpp"
#include "Scene.hpp"
#include "TransformComponent.hpp"
#include "MathUtils.hpp"

static constexpr float32 kRadToDeg = 57.2957795f;
static constexpr float32 kDegToRad = 0.0174532925f;

static void SyncColliderShapeToBody(Entity entity, RigidBody &body)
{
    float32 sx = 1.0f;
    float32 sy = 1.0f;
    if (auto *transform = entity.GetComponent<TransformComponent>())
    {
        sx = transform->Transform.Scale.Scale.x;
        sy = transform->Transform.Scale.Scale.y;
    }
    const float32 absSx = Abs(sx);
    const float32 absSy = Abs(sy);

    if (auto *box = entity.GetComponent<BoxColliderComponent>())
    {
        body.Shape.type = CollisionType::AABB;
        TEVector2 half = {box->Size.x * absSx * 0.5f, box->Size.y * absSy * 0.5f};
        body.Shape.aabb.min = {box->Offset.x * sx - half.x, box->Offset.y * sy - half.y};
        body.Shape.aabb.max = {box->Offset.x * sx + half.x, box->Offset.y * sy + half.y};
        return;
    }
    if (auto *circle = entity.GetComponent<CircleColliderComponent>())
    {
        body.Shape.type = CollisionType::Circle;
        body.Shape.circle.center = {circle->Offset.x * sx, circle->Offset.y * sy};
        body.Shape.circle.radius = circle->Radius * Max(absSx, absSy);
        return;
    }
    if (auto *tri = entity.GetComponent<TriangleColliderComponent>())
    {
        body.Shape.type = CollisionType::Triangle;
        body.Shape.triangle.points[0] = {(tri->Vertices0.x + tri->Offset.x) * sx,
                                         (tri->Vertices0.y + tri->Offset.y) * sy};
        body.Shape.triangle.points[1] = {(tri->Vertices1.x + tri->Offset.x) * sx,
                                         (tri->Vertices1.y + tri->Offset.y) * sy};
        body.Shape.triangle.points[2] = {(tri->Vertices2.x + tri->Offset.x) * sx,
                                         (tri->Vertices2.y + tri->Offset.y) * sy};
        return;
    }
    if (auto *poly = entity.GetComponent<PolygonColliderComponent>())
    {
        body.Shape.type = CollisionType::Polygon;
        body.Shape.polygon.points.Clear();
        for (const auto &v : poly->Vertices)
        {
            body.Shape.polygon.points.Add({(v.x + poly->Offset.x) * sx, (v.y + poly->Offset.y) * sy});
        }
    }
}

RigidBody2DComponent::RigidBody2DComponent() = default;

RigidBody RigidBody2DComponent::BuildBodyDescriptor(Entity owner) const
{
    RigidBody desc;
    desc.OwnerEntityID = static_cast<uint64>(owner.GetID());
    desc.Mass = Mass;
    desc.InverseMass = (Mass > 0.0f && GetRigidBodyType() == ERigidBodyType2D::Dynamic) ? 1.0f / Mass : 0.0f;
    desc.Restitution = Restitution;
    desc.FixedRotation = FixedRotation;
    desc.LinearDamping = LinearDamping;
    desc.AngularDamping = AngularDamping;
    desc.IsStatic = (GetRigidBodyType() == ERigidBodyType2D::Static);
    desc.IsSleeping = bIsSleeping;
    desc.Velocity = LinearVelocity;
    desc.AngularVelocity = AngularVelocity;
    desc.Force = PendingForce;

    if (auto *transform = owner.GetComponent<TransformComponent>())
    {
        desc.Position = {transform->Transform.Position.x, transform->Transform.Position.y};
        desc.Rotation = transform->Transform.Rotation.Roll * kDegToRad;
    }
    SyncColliderShapeToBody(owner, desc);
    return desc;
}

void RigidBody2DComponent::OnAttach() {}

void RigidBody2DComponent::OnDetach() { VeloxEntityID = 0; }

void RigidBody2DComponent::OnPropertyChanged(const TEString &propertyName) { (void)propertyName; }

void RigidBody2DComponent::Tick(float deltaTime)
{
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic)
    {
        if (LinearDamping > 0.0f)
        {
            LinearVelocity *= Max(0.0f, 1.0f - LinearDamping * deltaTime);
        }
        if (AngularDamping > 0.0f)
        {
            AngularVelocity *= Max(0.0f, 1.0f - AngularDamping * deltaTime);
        }
    }
}

void RigidBody2DComponent::SyncToPhysics(PhysicsWorld *physicsWorld, EntityManager *em, EntityID ownerID)
{
    if (!physicsWorld)
        return;

    Entity owner(ownerID, em);
    if (VeloxEntityID == 0)
    {
        RigidBody desc = BuildBodyDescriptor(owner);
        VeloxEntityID = physicsWorld->AddBody(desc);
        PendingForce = {0.0f, 0.0f};
        return;
    }

    if (owner.IsValid())
    {
        if (auto *transform = owner.GetComponent<TransformComponent>())
        {
            TEVector2 pos = {transform->Transform.Position.x, transform->Transform.Position.y};
            float32 rot = transform->Transform.Rotation.Roll * kDegToRad;
            physicsWorld->SetBodyTransform(VeloxEntityID, pos, rot);
            physicsWorld->SetBodyFixedRotation(VeloxEntityID, FixedRotation);
            physicsWorld->SetBodyVelocity(VeloxEntityID, LinearVelocity);
        }
    }

    if (PendingForce.x != 0.0f || PendingForce.y != 0.0f)
    {
        physicsWorld->ApplyForce(VeloxEntityID, PendingForce);
        PendingForce = {0.0f, 0.0f};
    }
}

void RigidBody2DComponent::SyncFromPhysics(PhysicsWorld *physicsWorld, EntityManager *em, EntityID ownerID)
{
    if (!physicsWorld || VeloxEntityID == 0)
        return;

    const RigidBody *body = physicsWorld->GetBody(VeloxEntityID);
    if (!body)
        return;

    bIsSleeping = body->IsSleeping;
    LinearVelocity = body->Velocity;
    if (!FixedRotation)
        AngularVelocity = body->AngularVelocity;

    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic && em && em->IsValid(ownerID))
    {
        if (auto *transform = em->GetComponent<TransformComponent>(ownerID))
        {
            transform->Transform.Position.x = body->Position.x;
            transform->Transform.Position.y = body->Position.y;

            if (!FixedRotation)
            {
                transform->Transform.Rotation.Roll = body->Rotation * kRadToDeg;
            }
        }
    }
}

void RigidBody2DComponent::SetLinearVelocity(const TEVector2 &velocity) { LinearVelocity = velocity; }

TEVector2 RigidBody2DComponent::GetLinearVelocity() const { return LinearVelocity; }

void RigidBody2DComponent::SetAngularVelocity(float omega) { AngularVelocity = omega; }

float RigidBody2DComponent::GetAngularVelocity() const { return AngularVelocity; }

void RigidBody2DComponent::ApplyForce(const TEVector2 &force)
{
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic)
    {
        PendingForce += force * GravityScale;
    }
}

void RigidBody2DComponent::ApplyImpulse(const TEVector2 &impulse, const TEVector2 &worldPoint)
{
    (void)worldPoint;
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic && Mass > 0.0f)
    {
        LinearVelocity += impulse * (1.0f / Mass);
        bIsSleeping = false;
    }
}

void RigidBody2DComponent::WakeBody(PhysicsWorld *physicsWorld)
{
    bIsSleeping = false;
    if (physicsWorld && VeloxEntityID != 0)
    {
        physicsWorld->WakeBody(VeloxEntityID);
    }
}

void RigidBody2DComponent::WakeTouching(PhysicsWorld *physicsWorld)
{
    bIsSleeping = false;
    if (physicsWorld && VeloxEntityID != 0)
    {
        physicsWorld->WakeTouching(VeloxEntityID);
    }
}

bool RigidBody2DComponent::IsSleeping() const { return bIsSleeping; }
