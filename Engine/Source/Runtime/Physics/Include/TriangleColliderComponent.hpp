#pragma once
#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

TE_CLASS(Component, DisplayName = "Triangle Collider Component", Category = "Physics",
         IconKey = "SpriteTools/TriangleIcon")
class TriangleColliderComponent
{
public:
    GENERATED_BODY(TriangleColliderComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    ColliderHeader Collider;

    TE_PROPERTY(DisplayName = "Is Static", Category = "Collision")
    bool isStatic = false;

    TE_PROPERTY(DisplayName = "Is Trigger", Category = "Collision")
    bool isTrigger = false;

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Point 1", Category = "Collision")
    TEVector2 Vertices0 = TEVector2(-0.5f, -0.5f);
    TE_PROPERTY(DisplayName = "Point 2", Category = "Collision")
    TEVector2 Vertices1 = TEVector2(0.5f, -0.5f);
    TE_PROPERTY(DisplayName = "Point 3", Category = "Collision")
    TEVector2 Vertices2 = TEVector2(0.0f, 0.5f);

    TE_PROPERTY(DisplayName = "Show Debug Outline", Category = "Collision")
    bool bShowDebugOutline = true;

    TriangleColliderComponent() { Collider.shape.type = CollisionType::Triangle; }

    void OnUpdateShape(const TEMatrix4 &worldTransform)
    {
        TEVector2 pts[3] = {Vertices0, Vertices1, Vertices2};
        for (int i = 0; i < 3; i++)
        {
            TEVector4 p = worldTransform * TEVector4(pts[i].x + Offset.x, pts[i].y + Offset.y, 0.0f, 1.0f);
            Collider.shape.triangle.points[i] = {p.x, p.y};
        }
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!renderer || !TECollisionDebug::ShouldDrawOutlines() || !bShowDebugOutline)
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
