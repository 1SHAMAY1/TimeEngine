#include "PreRequisites.h"
#include "Area2DComponent.hpp"
#include "TransformComponent.hpp"
#include "Renderer2D.hpp"

Area2DComponent::Area2DComponent()
{
    Collider.isTrigger = true;
    Collider.isStatic = false;
    Collider.shape.type = CollisionType::AABB;
}

void Area2DComponent::OnAttach()
{
    Collider.isTrigger = true;
    Collider.isStatic = false;
}

void Area2DComponent::Tick(float deltaTime)
{
    (void)deltaTime;
    // Per-frame monitoring updates if needed
}

void Area2DComponent::OnUpdateShape(const TEMatrix4 &worldTransform)
{
    TEVector2 pos = {worldTransform[3].x, worldTransform[3].y};
    TEVector2 halfSize = {Size.x * 0.5f * TEVector::Length(TEVector(worldTransform[0])),
                          Size.y * 0.5f * TEVector::Length(TEVector(worldTransform[1]))};
    Collider.shape.aabb.min = {pos.x - halfSize.x, pos.y - halfSize.y};
    Collider.shape.aabb.max = {pos.x + halfSize.x, pos.y + halfSize.y};
}

void Area2DComponent::OnRender(Renderer2D *renderer, const TEMatrix4 &worldTransform,
                               const TERef<Material> &material) const
{
    if (!renderer)
        return;
    const float kThickness = 0.03f;
    const float hx = Size.x * 0.5f;
    const float hy = Size.y * 0.5f;
    TEVector4 c0 = worldTransform * TEVector4(-hx, -hy, 0.0f, 1.0f);
    TEVector4 c1 = worldTransform * TEVector4(hx, -hy, 0.0f, 1.0f);
    TEVector4 c2 = worldTransform * TEVector4(hx, hy, 0.0f, 1.0f);
    TEVector4 c3 = worldTransform * TEVector4(-hx, hy, 0.0f, 1.0f);
    TEColor col = MonitoringEnabled ? TEColor(1.0f, 0.80f, 0.18f, 0.85f) : TEColor(0.60f, 0.60f, 0.60f, 0.55f);
    renderer->DrawLine(TEVector2(c0.x, c0.y), TEVector2(c1.x, c1.y), kThickness, col);
    renderer->DrawLine(TEVector2(c1.x, c1.y), TEVector2(c2.x, c2.y), kThickness, col);
    renderer->DrawLine(TEVector2(c2.x, c2.y), TEVector2(c3.x, c3.y), kThickness, col);
    renderer->DrawLine(TEVector2(c3.x, c3.y), TEVector2(c0.x, c0.y), kThickness, col);
}

void Area2DComponent::UpdateOverlaps(const TEArray<EntityID> &newOverlaps, EntityID selfID)
{
    if (!MonitoringEnabled)
        return;

    TESet<EntityID> newSet;
    for (size_t i = 0; i < newOverlaps.Num(); ++i)
    {
        EntityID id = newOverlaps[i];
        if (selfID != NullEntity && id == selfID)
            continue;

        newSet.Add(id);

        if (!m_CurrentOverlaps.Contains(id))
        {
            // Entered
            if (OnAreaEntered)
                OnAreaEntered(id);
        }
    }

    for (EntityID id : m_CurrentOverlaps)
    {
        if (!newSet.Contains(id))
        {
            // Exited
            if (OnAreaExited)
                OnAreaExited(id);
        }
    }

    m_CurrentOverlaps = newSet;
}
