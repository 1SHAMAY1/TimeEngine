#pragma once

#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"
#include "Renderer2D.hpp"

TE_CLASS(Component, DisplayName = "Sprite Collider Component", Category = "Physics", IconKey = "Assets/2D/SpriteIcon")
class TE_API SpriteColliderComponent
{
public:
    GENERATED_BODY(SpriteColliderComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent)

    ColliderHeader Collider;

    TE_PROPERTY(DisplayName = "Is Static", Category = "Collision")
    bool isStatic = false;

    TE_PROPERTY(DisplayName = "Is Trigger", Category = "Collision")
    bool isTrigger = false;

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Padding", Category = "Collision")
    TEVector2 Padding = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Use Alpha Bounds", Category = "Collision")
    bool UseAlphaBounds = true;

    TE_PROPERTY(DisplayName = "Sync From Sprite", Category = "Collision")
    bool SyncFromSprite = true;

    TE_PROPERTY(DisplayName = "Show Debug Outline", Category = "Collision")
    bool bShowDebugOutline = true;

    SpriteColliderComponent() { Collider.shape.type = CollisionType::AABB; }

    TE_FUNCTION()
    void SyncBoundsFromSize(const TEVector2 &spriteSize)
    {
        m_ComputedSize.x = Max(0.05f, spriteSize.x + Padding.x * 2.0f);
        m_ComputedSize.y = Max(0.05f, spriteSize.y + Padding.y * 2.0f);
    }

    TE_FUNCTION()
    TEVector2 GetComputedSize() const { return m_ComputedSize; }

    void OnUpdateShape(const TEMatrix4 &worldTransform)
    {
        TEVector2 pos = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        float scaleX = TEVector::Length(TEVector(worldTransform[0]));
        float scaleY = TEVector::Length(TEVector(worldTransform[1]));
        TEVector2 halfSize = {(m_ComputedSize.x + Padding.x * 2.0f) * 0.5f * scaleX,
                              (m_ComputedSize.y + Padding.y * 2.0f) * 0.5f * scaleY};
        Collider.shape.aabb.min = {pos.x - halfSize.x, pos.y - halfSize.y};
        Collider.shape.aabb.max = {pos.x + halfSize.x, pos.y + halfSize.y};
    }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                  const TERef<class Material> &material) const
    {
        (void)material;
        if (!renderer || !TECollisionDebug::ShouldDrawOutlines() || !bShowDebugOutline)
            return;
        const float kThickness = 0.03f;
        const float hx = (m_ComputedSize.x + Padding.x * 2.0f) * 0.5f;
        const float hy = (m_ComputedSize.y + Padding.y * 2.0f) * 0.5f;
        TEVector4 c0 = worldTransform * TEVector4(Offset.x - hx, Offset.y - hy, 0.0f, 1.0f);
        TEVector4 c1 = worldTransform * TEVector4(Offset.x + hx, Offset.y - hy, 0.0f, 1.0f);
        TEVector4 c2 = worldTransform * TEVector4(Offset.x + hx, Offset.y + hy, 0.0f, 1.0f);
        TEVector4 c3 = worldTransform * TEVector4(Offset.x - hx, Offset.y + hy, 0.0f, 1.0f);
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.25f, 0.90f, 0.85f, 0.90f);
        renderer->DrawLine(TEVector2(c0.x, c0.y), TEVector2(c1.x, c1.y), kThickness, col);
        renderer->DrawLine(TEVector2(c1.x, c1.y), TEVector2(c2.x, c2.y), kThickness, col);
        renderer->DrawLine(TEVector2(c2.x, c2.y), TEVector2(c3.x, c3.y), kThickness, col);
        renderer->DrawLine(TEVector2(c3.x, c3.y), TEVector2(c0.x, c0.y), kThickness, col);
    }

private:
    TEVector2 m_ComputedSize = TEVector2(1.0f, 1.0f);
};

