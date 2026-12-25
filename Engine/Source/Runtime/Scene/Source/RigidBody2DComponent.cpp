#include "PreRequisites.h"
#include "RigidBody2DComponent.hpp"
#include "BoxColliderComponent.hpp"
#include "CircleColliderComponent.hpp"
#include "PolygonColliderComponent.hpp"
#include "Scene.hpp"
#include "TransformComponent.hpp"
#include "MathUtils.hpp"

static constexpr float kRadToDeg = 57.2957795f;
static constexpr float kDegToRad = 0.0174532925f;

static void SyncColliderShapeToBody(Entity entity, RigidBody &body)
{
    if (auto *box = entity.GetComponent<BoxColliderComponent>())
    {
        body.Shape.type = CollisionType::AABB;
        TEVector2 half = {box->Size.x * 0.5f, box->Size.y * 0.5f};
        body.Shape.aabb.min = {box->Offset.x - half.x, box->Offset.y - half.y};
        body.Shape.aabb.max = {box->Offset.x + half.x, box->Offset.y + half.y};
        return;
    }
    if (auto *circle = entity.GetComponent<CircleColliderComponent>())
    {
        body.Shape.type = CollisionType::Circle;
        body.Shape.circle.center = circle->Offset;
        body.Shape.circle.radius = circle->Radius;
        return;
    }
    if (auto *poly = entity.GetComponent<PolygonColliderComponent>())
    {
        body.Shape.type = CollisionType::Polygon;
        body.Shape.polygon.points = poly->Vertices;
    }
}

RigidBody2DComponent::RigidBody2DComponent()
{
    m_InternalBody.Mass = Mass;
    m_InternalBody.InverseMass = (Mass > 0.0f) ? 1.0f / Mass : 0.0f;
    m_InternalBody.Restitution = Restitution;
    m_InternalBody.FixedRotation = FixedRotation;
    m_InternalBody.IsStatic = (GetRigidBodyType() == ERigidBodyType2D::Static);
}

void RigidBody2DComponent::OnAttach()
{
    Entity owner = GetOwnerEntity();
    m_InternalBody.OwnerEntityID = static_cast<uint64_t>(owner.GetID());
    m_InternalBody.Mass = Mass;
    m_InternalBody.InverseMass = (Mass > 0.0f && GetRigidBodyType() == ERigidBodyType2D::Dynamic) ? 1.0f / Mass : 0.0f;
    m_InternalBody.Restitution = Restitution;
    m_InternalBody.FixedRotation = FixedRotation;
    m_InternalBody.IsStatic = (GetRigidBodyType() == ERigidBodyType2D::Static);

    if (auto *transform = owner.GetComponent<TransformComponent>())
    {
        m_InternalBody.Position = {transform->Transform.Position.x, transform->Transform.Position.y};
        m_InternalBody.Rotation = transform->Transform.Rotation.Roll * kDegToRad;
    }
    SyncColliderShapeToBody(owner, m_InternalBody);
}

void RigidBody2DComponent::OnDetach()
{
    // Removal from PhysicsWorld is handled by Scene when entity is destroyed or runtime stops
}

void RigidBody2DComponent::OnPropertyChanged(const TEString &propertyName)
{
    (void)propertyName;
    Entity owner = GetOwnerEntity();
    m_InternalBody.Mass = Mass;
    m_InternalBody.InverseMass = (Mass > 0.0f && GetRigidBodyType() == ERigidBodyType2D::Dynamic) ? 1.0f / Mass : 0.0f;
    m_InternalBody.Restitution = Restitution;
    m_InternalBody.FixedRotation = FixedRotation;
    m_InternalBody.IsStatic = (GetRigidBodyType() == ERigidBodyType2D::Static);
    SyncColliderShapeToBody(owner, m_InternalBody);
}

void RigidBody2DComponent::Tick(float deltaTime)
{
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic)
    {
        if (LinearDamping > 0.0f)
        {
            m_InternalBody.Velocity *= Max(0.0f, 1.0f - LinearDamping * deltaTime);
        }
        if (AngularDamping > 0.0f)
        {
            m_AngularVelocity *= Max(0.0f, 1.0f - AngularDamping * deltaTime);
        }
    }
}

void RigidBody2DComponent::SyncToPhysics(PhysicsWorld *physicsWorld)
{
    Entity owner = GetOwnerEntity();
    m_InternalBody.OwnerEntityID = static_cast<uint64_t>(owner.GetID());
    m_InternalBody.FixedRotation = FixedRotation;
    m_InternalBody.Restitution = Restitution;
    m_InternalBody.IsStatic = (GetRigidBodyType() == ERigidBodyType2D::Static);
    m_InternalBody.Mass = Mass;
    m_InternalBody.InverseMass = (Mass > 0.0f && GetRigidBodyType() == ERigidBodyType2D::Dynamic) ? 1.0f / Mass : 0.0f;
    m_InternalBody.LinearDamping = LinearDamping;
    m_InternalBody.AngularDamping = AngularDamping;

    SyncColliderShapeToBody(owner, m_InternalBody);

    if (auto *transform = owner.GetComponent<TransformComponent>())
    {
        m_InternalBody.Position = {transform->Transform.Position.x, transform->Transform.Position.y};
        m_InternalBody.Rotation = transform->Transform.Rotation.Roll * kDegToRad;

        if (physicsWorld && m_InternalBody.m_VeloxEntityID != 0)
        {
            physicsWorld->SetBodyTransform(m_InternalBody.m_VeloxEntityID, m_InternalBody.Position,
                                           m_InternalBody.Rotation);
            physicsWorld->SetBodyFixedRotation(m_InternalBody.m_VeloxEntityID, FixedRotation);
            physicsWorld->SetBodyVelocity(m_InternalBody.m_VeloxEntityID, m_InternalBody.Velocity);
        }
    }
}

void RigidBody2DComponent::SyncFromPhysics(PhysicsWorld *physicsWorld)
{
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic)
    {
        auto *transform = GetOwnerEntity().GetComponent<TransformComponent>();
        if (transform)
        {
            transform->Transform.Position.x = m_InternalBody.Position.x;
            transform->Transform.Position.y = m_InternalBody.Position.y;

            if (!FixedRotation)
            {
                transform->Transform.Rotation.Roll = m_InternalBody.Rotation * kRadToDeg;
                m_AngularVelocity = m_InternalBody.AngularVelocity;
            }
        }
    }
}

void RigidBody2DComponent::SetLinearVelocity(const TEVector2 &velocity) { m_InternalBody.Velocity = velocity; }

TEVector2 RigidBody2DComponent::GetLinearVelocity() const { return m_InternalBody.Velocity; }

void RigidBody2DComponent::SetAngularVelocity(float omega) { m_AngularVelocity = omega; }

float RigidBody2DComponent::GetAngularVelocity() const { return m_AngularVelocity; }

void RigidBody2DComponent::ApplyForce(const TEVector2 &force)
{
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic)
    {
        m_InternalBody.ApplyForce(force * GravityScale);
    }
}

void RigidBody2DComponent::ApplyImpulse(const TEVector2 &impulse, const TEVector2 &worldPoint)
{
    if (GetRigidBodyType() == ERigidBodyType2D::Dynamic && m_InternalBody.InverseMass > 0.0f)
    {
        m_InternalBody.Velocity += impulse * m_InternalBody.InverseMass;
        m_InternalBody.IsSleeping = false;
    }
}

void RigidBody2DComponent::WakeBody(PhysicsWorld *physicsWorld)
{
    m_InternalBody.IsSleeping = false;
    if (physicsWorld && m_InternalBody.m_VeloxEntityID != 0)
    {
        physicsWorld->WakeBody(m_InternalBody.m_VeloxEntityID);
    }
}

void RigidBody2DComponent::WakeTouching(PhysicsWorld *physicsWorld)
{
    m_InternalBody.IsSleeping = false;
    if (physicsWorld && m_InternalBody.m_VeloxEntityID != 0)
    {
        physicsWorld->WakeTouching(m_InternalBody.m_VeloxEntityID);
    }
}

bool RigidBody2DComponent::IsSleeping() const { return m_InternalBody.IsSleeping; }
