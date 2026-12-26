#pragma once

#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"
#include "Renderer2D.hpp"

TE_CLASS(Component, DisplayName = "Capsule Collider Component", Category = "Physics & Collisions")
class TE_API CapsuleColliderComponent
{
public:
    GENERATED_BODY(CapsuleColliderComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    ColliderHeader Collider;

    TE_PROPERTY(DisplayName = "Is Static", Category = "Collision")
    bool isStatic = false;

    TE_PROPERTY(DisplayName = "Is Trigger", Category = "Collision")
    bool isTrigger = false;

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Radius", Category = "Collision")
    float Radius = 0.4f;

    TE_PROPERTY(DisplayName = "Height", Category = "Collision")
    float Height = 1.8f;

    TE_PROPERTY(DisplayName = "Show Debug Outline", Category = "Collision")
    bool bShowDebugOutline = true;

    CapsuleColliderComponent() { Collider.shape.type = CollisionType::Capsule; }

    TE_FUNCTION()
    void SetCapsuleSize(float radius, float height)
    {
        Radius = Max(0.01f, radius);
        Height = Max(Radius * 2.0f, height);
    }

    TE_FUNCTION()
    float GetRadius() const { return Radius; }

    TE_FUNCTION()
    float GetHeight() const { return Height; }

    void OnUpdateShape(const TEMatrix4 &worldTransform)
    {
        TEVector2 pos = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        float scaleY = TEVector::Length(TEVector(worldTransform[1]));
        float scaleX = TEVector::Length(TEVector(worldTransform[0]));
        float worldRadius = Radius * scaleX;
        float halfSegment = Max(0.0f, (Height * scaleY - worldRadius * 2.0f) * 0.5f);

        Collider.shape.capsule.point1 = {pos.x, pos.y - halfSegment};
        Collider.shape.capsule.point2 = {pos.x, pos.y + halfSegment};
        Collider.shape.capsule.radius = worldRadius;

        // Approximate AABB for broadphase
        Collider.shape.aabb.min = {pos.x - worldRadius, pos.y - halfSegment - worldRadius};
        Collider.shape.aabb.max = {pos.x + worldRadius, pos.y + halfSegment + worldRadius};
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!renderer || !TECollisionDebug::ShouldDrawOutlines() || !bShowDebugOutline)
            return;
        const float kThickness = 0.03f;
        const float kPi = 3.14159265f;
        const int kArcSegments = 16;
        float r = Max(0.01f, Radius);
        float halfSeg = Max(0.0f, (Height - r * 2.0f) * 0.5f);
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.20f, 0.95f, 0.35f, 0.90f);

        // Straight side segments in local space transformed into world space
        TEVector4 tl = worldTransform * TEVector4(Offset.x - r, Offset.y + halfSeg, 0.0f, 1.0f);
        TEVector4 bl = worldTransform * TEVector4(Offset.x - r, Offset.y - halfSeg, 0.0f, 1.0f);
        TEVector4 tr = worldTransform * TEVector4(Offset.x + r, Offset.y + halfSeg, 0.0f, 1.0f);
        TEVector4 br = worldTransform * TEVector4(Offset.x + r, Offset.y - halfSeg, 0.0f, 1.0f);
        renderer->DrawLine(TEVector2(tl.x, tl.y), TEVector2(bl.x, bl.y), kThickness, col);
        renderer->DrawLine(TEVector2(tr.x, tr.y), TEVector2(br.x, br.y), kThickness, col);

        // Top and bottom semicircular caps
        for (int i = 0; i < kArcSegments; ++i)
        {
            float a0 = kPi * TECast<float>(i) / TECast<float>(kArcSegments);
            float a1 = kPi * TECast<float>(i + 1) / TECast<float>(kArcSegments);
            TEVector4 top0 =
                worldTransform * TEVector4(Offset.x + Cos(a0) * r, Offset.y + halfSeg + Sin(a0) * r, 0.0f, 1.0f);
            TEVector4 top1 =
                worldTransform * TEVector4(Offset.x + Cos(a1) * r, Offset.y + halfSeg + Sin(a1) * r, 0.0f, 1.0f);
            renderer->DrawLine(TEVector2(top0.x, top0.y), TEVector2(top1.x, top1.y), kThickness, col);

            TEVector4 bot0 =
                worldTransform * TEVector4(Offset.x + Cos(a0) * r, Offset.y - halfSeg - Sin(a0) * r, 0.0f, 1.0f);
            TEVector4 bot1 =
                worldTransform * TEVector4(Offset.x + Cos(a1) * r, Offset.y - halfSeg - Sin(a1) * r, 0.0f, 1.0f);
            renderer->DrawLine(TEVector2(bot0.x, bot0.y), TEVector2(bot1.x, bot1.y), kThickness, col);
        }
    }
};

