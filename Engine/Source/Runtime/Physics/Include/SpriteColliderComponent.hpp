#pragma once

#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"
#include "Renderer2D.hpp"

TE_CLASS()
class TE_API SpriteColliderComponent : public CollisionComponent
{
public:
    GENERATED_BODY(SpriteColliderComponent)

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Padding", Category = "Collision")
    TEVector2 Padding = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Use Alpha Bounds", Category = "Collision")
    bool UseAlphaBounds = true;

    TE_PROPERTY(DisplayName = "Sync From Sprite", Category = "Collision")
    bool SyncFromSprite = true;

    SpriteColliderComponent() { shape.type = CollisionType::AABB; }

    TE_FUNCTION()
    void SyncBoundsFromSize(const TEVector2 &spriteSize)
    {
        m_ComputedSize.x = Max(0.05f, spriteSize.x + Padding.x * 2.0f);
        m_ComputedSize.y = Max(0.05f, spriteSize.y + Padding.y * 2.0f);
    }

    TE_FUNCTION()
    TEVector2 GetComputedSize() const { return m_ComputedSize; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override
    {
        TEVector2 pos = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        float scaleX = TEVector::Length(TEVector(worldTransform[0]));
        float scaleY = TEVector::Length(TEVector(worldTransform[1]));
        TEVector2 halfSize = {(m_ComputedSize.x + Padding.x * 2.0f) * 0.5f * scaleX,
                              (m_ComputedSize.y + Padding.y * 2.0f) * 0.5f * scaleY};
        shape.aabb.min = {pos.x - halfSize.x, pos.y - halfSize.y};
        shape.aabb.max = {pos.x + halfSize.x, pos.y + halfSize.y};
    }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                          const TERef<class Material> &material) const override
    {
        if (!renderer)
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

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(SpriteColliderComponent, "Sprite Collider Component")
TE_REGISTER_PROPERTY(SpriteColliderComponent, TEVector2, Offset, "Offset")
TE_REGISTER_PROPERTY(SpriteColliderComponent, TEVector2, Padding, "Padding")
TE_REGISTER_PROPERTY(SpriteColliderComponent, bool, UseAlphaBounds, "Use Alpha Bounds")
TE_REGISTER_PROPERTY(SpriteColliderComponent, bool, SyncFromSprite, "Sync From Sprite")
TE_REGISTER_PROPERTY(SpriteColliderComponent, bool, isStatic, "Is Static")
TE_REGISTER_PROPERTY(SpriteColliderComponent, bool, isTrigger, "Is Trigger")
TE_REGISTER_PRESET(SpriteColliderComponent, "Sprite Collider 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<SpriteColliderComponent>(id); })
#endif
