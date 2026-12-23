#pragma once
#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

TE_CLASS()
class CircleColliderComponent : public CollisionComponent
{
public:
    GENERATED_BODY(CircleColliderComponent)

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Radius", Category = "Collision")
    float Radius = 0.5f;

    CircleColliderComponent() { shape.type = CollisionType::Circle; }

    TE_FUNCTION()
    void SetRadius(float radius) { Radius = Max(0.01f, radius); }

    TE_FUNCTION()
    float GetRadius() const { return Radius; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override
    {
        shape.circle.center = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        shape.circle.radius = Radius * TEVector::Length(TEVector(worldTransform[0]));
    }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                          const TERef<class Material> &material) const override
    {
        if (!renderer)
            return;
        const float kThickness = 0.03f;
        TEVector4 pos4 = worldTransform * TEVector4(Offset.x, Offset.y, 0.0f, 1.0f);
        float scaleX = TEVector::Length(TEVector(worldTransform[0]));
        float worldRadius = Max(0.01f, Radius * (scaleX > 0.0001f ? scaleX : 1.0f));
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.20f, 0.95f, 0.35f, 0.90f);
        renderer->DrawCircleOutline(TEVector2(pos4.x, pos4.y), worldRadius, kThickness, col);
    }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(CircleColliderComponent, "Circle Collider Component")
TE_REGISTER_PROPERTY(CircleColliderComponent, TEVector2, Offset, "Offset")
TE_REGISTER_PROPERTY(CircleColliderComponent, float, Radius, "Radius")
TE_REGISTER_PROPERTY(CircleColliderComponent, bool, isStatic, "Is Static")
TE_REGISTER_PROPERTY(CircleColliderComponent, bool, isTrigger, "Is Trigger")
TE_REGISTER_PRESET(CircleColliderComponent, "Circle Collider 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<CircleColliderComponent>(id); })
#endif
