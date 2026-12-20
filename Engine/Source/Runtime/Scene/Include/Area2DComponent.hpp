#pragma once

#include "CollisionComponent.hpp"
#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"

class TE_API Area2DComponent : public CollisionComponent
{
public:
    GENERATED_BODY(Area2DComponent)
    TE_EVENT_VISIBLE(TScriptEventType::CollisionEvent | TScriptEventType::AreaEvent)

    TE_PROPERTY(TEVector2, Size, "Size", TEVector2(100.0f, 100.0f))
    TE_PROPERTY(bool, MonitoringEnabled, "Monitoring Enabled", true)

    TEFunction<void(EntityID)> OnAreaEntered;
    TEFunction<void(EntityID)> OnAreaExited;

    Area2DComponent();
    virtual ~Area2DComponent() override = default;

    virtual void OnAttach() override;
    virtual void Tick(float deltaTime) override;
    virtual void OnUpdateShape(const TEMatrix4 &worldTransform) override;
    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldTransform,
                          const TERef<class Material> &material) const override;

    void UpdateOverlaps(const TEArray<EntityID> &newOverlaps);
    const TESet<EntityID> &GetOverlappingEntities() const { return m_CurrentOverlaps; }
    bool HasOverlap(EntityID id) const { return m_CurrentOverlaps.Contains(id); }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TESet<EntityID> m_CurrentOverlaps;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(Area2DComponent, "Area 2D Component")
TE_REGISTER_PROPERTY(Area2DComponent, TEVector2, Size, "Size")
TE_REGISTER_PROPERTY(Area2DComponent, bool, MonitoringEnabled, "Monitoring Enabled")
TE_REGISTER_PRESET(Area2DComponent, "Area 2D (Trigger)", "Physics & Collisions",
                  [](EntityID id, EntityManager *em) { em->AddComponent<Area2DComponent>(id); })
#endif
