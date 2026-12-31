#pragma once
#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

TE_CLASS(Component, DisplayName = "Circle Collider Component", Category = "Physics", IconKey = "SpriteTools/CircleIcon")
class CircleColliderComponent
{
public:
    GENERATED_BODY(CircleColliderComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    ColliderHeader Collider;

    TE_PROPERTY(DisplayName = "Is Static", Category = "Collision")
    bool isStatic = false;

    TE_PROPERTY(DisplayName = "Is Trigger", Category = "Collision")
    bool isTrigger = false;

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Radius", Category = "Collision")
    float Radius = 0.5f;

    TE_PROPERTY(DisplayName = "Show Debug Outline", Category = "Collision")
    bool bShowDebugOutline = true;

    CircleColliderComponent() { Collider.shape.type = CollisionType::Circle; }

    TE_FUNCTION()
    void SetRadius(float radius) { Radius = Max(0.01f, radius); }

    TE_FUNCTION()
    float GetRadius() const { return Radius; }

    void OnUpdateShape(const TEMatrix4 &worldTransform)
    {
        Collider.shape.circle.center = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        Collider.shape.circle.radius = Radius * TEVector::Length(TEVector(worldTransform[0]));
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!renderer || !TECollisionDebug::ShouldDrawOutlines() || !bShowDebugOutline)
            return;
        const float kThickness = 0.03f;
        TEVector4 pos4 = worldTransform * TEVector4(Offset.x, Offset.y, 0.0f, 1.0f);
        float scaleX = TEVector::Length(TEVector(worldTransform[0]));
        float worldRadius = Max(0.01f, Radius * (scaleX > 0.0001f ? scaleX : 1.0f));
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.20f, 0.95f, 0.35f, 0.90f);
        renderer->DrawCircleOutline(TEVector2(pos4.x, pos4.y), worldRadius, kThickness, col);
    }
};

