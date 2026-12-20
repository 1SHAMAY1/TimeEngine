#pragma once
#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

class PolygonColliderComponent : public CollisionComponent
{
public:
    GENERATED_BODY(PolygonColliderComponent)

    TE_PROPERTY(TEVector2, Offset, "Offset", TEVector2(0.0f, 0.0f))

    TEArray<TEVector2> Vertices;

    PolygonColliderComponent() { shape.type = CollisionType::Polygon; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override
    {
        shape.polygon.points.Clear();
        for (const auto &v : Vertices)
        {
            TEVector4 p = worldTransform * TEVector4(v.x + Offset.x, v.y + Offset.y, 0.0f, 1.0f);
            shape.polygon.points.Add({p.x, p.y});
        }
    }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                          const TERef<class Material> &material) const override
    {
        if (!renderer || Vertices.Num() < 2)
            return;
        const float kThickness = 0.03f;
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.20f, 0.95f, 0.35f, 0.90f);
        size_t count = Vertices.Num();
        for (size_t i = 0; i < count; ++i)
        {
            const TEVector2 &v0 = Vertices[i];
            const TEVector2 &v1 = Vertices[(i + 1) % count];
            TEVector4 p0 = worldTransform * TEVector4(v0.x + Offset.x, v0.y + Offset.y, 0.0f, 1.0f);
            TEVector4 p1 = worldTransform * TEVector4(v1.x + Offset.x, v1.y + Offset.y, 0.0f, 1.0f);
            renderer->DrawLine(TEVector2(p0.x, p0.y), TEVector2(p1.x, p1.y), kThickness, col);
        }
    }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(PolygonColliderComponent, "Polygon Collider Component")
TE_REGISTER_PROPERTY(PolygonColliderComponent, TEVector2, Offset, "Offset")
TE_REGISTER_PROPERTY(PolygonColliderComponent, bool, isStatic, "Is Static")
TE_REGISTER_PROPERTY(PolygonColliderComponent, bool, isTrigger, "Is Trigger")
TE_REGISTER_PRESET(PolygonColliderComponent, "Polygon Collider 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<PolygonColliderComponent>(id); })
#endif
