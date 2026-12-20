#pragma once
#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

class TriangleColliderComponent : public CollisionComponent
{
public:
    GENERATED_BODY(TriangleColliderComponent)

    TE_PROPERTY(TEVector2, Offset, "Offset", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(TEVector2, Vertices0, "V1", TEVector2(-0.5f, -0.5f))
    TE_PROPERTY(TEVector2, Vertices1, "V2", TEVector2(0.5f, -0.5f))
    TE_PROPERTY(TEVector2, Vertices2, "V3", TEVector2(0.0f, 0.5f))

    TriangleColliderComponent() { shape.type = CollisionType::Triangle; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override
    {
        TEVector2 pts[3] = {Vertices0, Vertices1, Vertices2};
        for (int i = 0; i < 3; i++)
        {
            TEVector4 p = worldTransform * TEVector4(pts[i].x + Offset.x, pts[i].y + Offset.y, 0.0f, 1.0f);
            shape.triangle.points[i] = {p.x, p.y};
        }
    }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                          const TERef<class Material> &material) const override
    {
        if (!renderer)
            return;
        const float kThickness = 0.03f;
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.20f, 0.95f, 0.35f, 0.90f);
        TEVector4 p0 = worldTransform * TEVector4(Vertices0.x + Offset.x, Vertices0.y + Offset.y, 0.0f, 1.0f);
        TEVector4 p1 = worldTransform * TEVector4(Vertices1.x + Offset.x, Vertices1.y + Offset.y, 0.0f, 1.0f);
        TEVector4 p2 = worldTransform * TEVector4(Vertices2.x + Offset.x, Vertices2.y + Offset.y, 0.0f, 1.0f);
        renderer->DrawLine(TEVector2(p0.x, p0.y), TEVector2(p1.x, p1.y), kThickness, col);
        renderer->DrawLine(TEVector2(p1.x, p1.y), TEVector2(p2.x, p2.y), kThickness, col);
        renderer->DrawLine(TEVector2(p2.x, p2.y), TEVector2(p0.x, p0.y), kThickness, col);
    }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(TriangleColliderComponent, "Triangle Collider Component")
TE_REGISTER_PROPERTY(TriangleColliderComponent, TEVector2, Offset, "Offset")
TE_REGISTER_PROPERTY(TriangleColliderComponent, TEVector2, Vertices0, "V1")
TE_REGISTER_PROPERTY(TriangleColliderComponent, TEVector2, Vertices1, "V2")
TE_REGISTER_PROPERTY(TriangleColliderComponent, TEVector2, Vertices2, "V3")
TE_REGISTER_PROPERTY(TriangleColliderComponent, bool, isStatic, "Is Static")
TE_REGISTER_PROPERTY(TriangleColliderComponent, bool, isTrigger, "Is Trigger")
TE_REGISTER_PRESET(TriangleColliderComponent, "Triangle Collider 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<TriangleColliderComponent>(id); })
#endif
