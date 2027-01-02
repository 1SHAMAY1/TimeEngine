#pragma once
#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

TE_CLASS(Component, DisplayName = "Polygon Collider Component", Category = "Physics",
         IconKey = "SpriteTools/PolygonIcon")
class PolygonColliderComponent
{
public:
    GENERATED_BODY(PolygonColliderComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    ColliderHeader Collider;

    TE_PROPERTY(DisplayName = "Is Static", Category = "Collision")
    bool isStatic = false;

    TE_PROPERTY(DisplayName = "Is Trigger", Category = "Collision")
    bool isTrigger = false;

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Show Debug Outline", Category = "Collision")
    bool bShowDebugOutline = true;

    TEArray<TEVector2> Vertices;

    PolygonColliderComponent() { Collider.shape.type = CollisionType::Polygon; }

    void OnUpdateShape(const TEMatrix4 &worldTransform)
    {
        Collider.shape.polygon.points.Clear();
        for (const auto &v : Vertices)
        {
            TEVector4 p = worldTransform * TEVector4(v.x + Offset.x, v.y + Offset.y, 0.0f, 1.0f);
            Collider.shape.polygon.points.Add({p.x, p.y});
        }
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!renderer || !TECollisionDebug::ShouldDrawOutlines() || !bShowDebugOutline || Vertices.Num() < 2)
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
