#pragma once

#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

class TE_API CapsuleColliderComponent : public CollisionComponent
{
public:
    GENERATED_BODY(CapsuleColliderComponent)

    TE_PROPERTY(TEVector2, Offset, "Offset", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(float, Radius, "Radius", 0.5f)
    TE_PROPERTY(float, Height, "Height", 1.0f)

    CapsuleColliderComponent() { shape.type = CollisionType::Capsule; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override
    {
        TEVector2 pos = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        float scaleY = TEVector::Length(TEVector(worldTransform[1]));
        float scaleX = TEVector::Length(TEVector(worldTransform[0]));
        float worldRadius = Radius * scaleX;
        float halfSegment = Max(0.0f, (Height * scaleY - worldRadius * 2.0f) * 0.5f);

        shape.capsule.point1 = {pos.x, pos.y - halfSegment};
        shape.capsule.point2 = {pos.x, pos.y + halfSegment};
        shape.capsule.radius = worldRadius;

        // Approximate AABB for broadphase
        shape.aabb.min = {pos.x - worldRadius, pos.y - halfSegment - worldRadius};
        shape.aabb.max = {pos.x + worldRadius, pos.y + halfSegment + worldRadius};
    }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(CapsuleColliderComponent, "Capsule Collider Component")
TE_REGISTER_PROPERTY(CapsuleColliderComponent, TEVector2, Offset, "Offset")
TE_REGISTER_PROPERTY(CapsuleColliderComponent, float, Radius, "Radius")
TE_REGISTER_PROPERTY(CapsuleColliderComponent, float, Height, "Height")
TE_REGISTER_PROPERTY(CapsuleColliderComponent, bool, isStatic, "Is Static")
TE_REGISTER_PROPERTY(CapsuleColliderComponent, bool, isTrigger, "Is Trigger")
TE_REGISTER_PRESET(CapsuleColliderComponent, "Capsule Collider 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<CapsuleColliderComponent>(id); })
#endif
