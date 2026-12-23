#pragma once
#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"

TE_CLASS()
class BoxColliderComponent : public CollisionComponent
{
public:
    GENERATED_BODY(BoxColliderComponent)

    TE_PROPERTY(DisplayName = "Offset", Category = "Collision")
    TEVector2 Offset = TEVector2(0.0f, 0.0f);

    TE_PROPERTY(DisplayName = "Size", Category = "Collision")
    TEVector2 Size = TEVector2(1.0f, 1.0f);

    BoxColliderComponent() { shape.type = CollisionType::AABB; }

    TE_FUNCTION()
    void SetBoxSize(const TEVector2 &size) { Size = size; }

    TE_FUNCTION()
    TEVector2 GetBoxSize() const { return Size; }

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override
    {
        TEVector2 pos = {worldTransform[3].x + Offset.x, worldTransform[3].y + Offset.y};
        TEVector2 halfSize = {Size.x * 0.5f * TEVector::Length(TEVector(worldTransform[0])),
                              Size.y * 0.5f * TEVector::Length(TEVector(worldTransform[1]))};
        shape.aabb.min = {pos.x - halfSize.x, pos.y - halfSize.y};
        shape.aabb.max = {pos.x + halfSize.x, pos.y + halfSize.y};
    }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                          const TERef<class Material> &material) const override
    {
        if (!renderer)
            return;
        const float kThickness = 0.03f;
        const float hx = Size.x * 0.5f;
        const float hy = Size.y * 0.5f;
        TEVector4 c0 = worldTransform * TEVector4(Offset.x - hx, Offset.y - hy, 0.0f, 1.0f);
        TEVector4 c1 = worldTransform * TEVector4(Offset.x + hx, Offset.y - hy, 0.0f, 1.0f);
        TEVector4 c2 = worldTransform * TEVector4(Offset.x + hx, Offset.y + hy, 0.0f, 1.0f);
        TEVector4 c3 = worldTransform * TEVector4(Offset.x - hx, Offset.y + hy, 0.0f, 1.0f);
        TEColor col = isTrigger ? TEColor(1.0f, 0.85f, 0.15f, 0.90f) : TEColor(0.20f, 0.95f, 0.35f, 0.90f);
        renderer->DrawLine(TEVector2(c0.x, c0.y), TEVector2(c1.x, c1.y), kThickness, col);
        renderer->DrawLine(TEVector2(c1.x, c1.y), TEVector2(c2.x, c2.y), kThickness, col);
        renderer->DrawLine(TEVector2(c2.x, c2.y), TEVector2(c3.x, c3.y), kThickness, col);
        renderer->DrawLine(TEVector2(c3.x, c3.y), TEVector2(c0.x, c0.y), kThickness, col);
    }
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(BoxColliderComponent, "Box Collider Component")
TE_REGISTER_PROPERTY(BoxColliderComponent, TEVector2, Offset, "Offset")
TE_REGISTER_PROPERTY(BoxColliderComponent, TEVector2, Size, "Size")
TE_REGISTER_PROPERTY(BoxColliderComponent, bool, isStatic, "Is Static")
TE_REGISTER_PROPERTY(BoxColliderComponent, bool, isTrigger, "Is Trigger")
TE_REGISTER_PRESET(BoxColliderComponent, "Box Collider 2D", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<BoxColliderComponent>(id); })
#endif
