#pragma once

#include "CollisionTypes.hpp"
#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"

TE_CLASS(Component, DisplayName = "Area 2D Component", Category = "Physics & Collisions")
class TE_API Area2DComponent
{
public:
    GENERATED_BODY(Area2DComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent | TScriptEventType::AreaEvent)

    ColliderHeader Collider;

    TE_PROPERTY(DisplayName = "Size")
    TEVector2 Size = TEVector2(100.0f, 100.0f);
    TE_PROPERTY(DisplayName = "Monitoring Enabled")
    bool MonitoringEnabled = true;

    TEFunction<void(EntityID)> OnAreaEntered;
    TEFunction<void(EntityID)> OnAreaExited;

    Area2DComponent();
    ~Area2DComponent() = default;

    void OnAttach();
    void Tick(float deltaTime);
    void OnUpdateShape(const TEMatrix4 &worldTransform);
    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                  const TERef<class Material> &material) const;

    void UpdateOverlaps(const TEArray<EntityID> &newOverlaps, EntityID selfID = NullEntity);
    const TESet<EntityID> &GetOverlappingEntities() const { return m_CurrentOverlaps; }
    bool HasOverlap(EntityID id) const { return m_CurrentOverlaps.Contains(id); }

private:
    TESet<EntityID> m_CurrentOverlaps;
};

