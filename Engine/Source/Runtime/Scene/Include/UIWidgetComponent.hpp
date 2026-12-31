#pragma once

#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

class EntityManager;

enum class EWidgetSpace : uint8_t
{
    Screen = 0,
    World = 1
};

TE_CLASS(Component, DisplayName = "UI Widget Component", Category = "UI & HUD", IconKey = "Assets/2D/UIAssetIcon")
class TE_API UIWidgetComponent
{
public:
    GENERATED_BODY(UIWidgetComponent)

    TE_PROPERTY(DisplayName = "Widget Space")
    int Space = static_cast<int>(EWidgetSpace::Screen);
    TE_PROPERTY(DisplayName = "Draw Size")
    TEVector2 DrawSize = TEVector2(200.0f, 100.0f);
    TE_PROPERTY(DisplayName = "Pivot")
    TEVector2 Pivot = TEVector2(0.5f, 0.5f);
    TE_PROPERTY(DisplayName = "Visible")
    bool Visible = true;
    TE_PROPERTY(DisplayName = "Interactable")
    bool Interactable = true;
    TE_PROPERTY(DisplayName = "UI Asset Path")
    TEString UIAssetPath = "";

    UIWidgetComponent() = default;
    ~UIWidgetComponent() = default;

    void OnAttach();
    void OnDetach();
    void Tick(float deltaTime);
    void OnPropertyChanged(const TEString &propertyName);

    /// Spawns UIAssetPath into pure-ECS HUD entities inside em (idempotent if already spawned).
    EntityID EnsureSpawned(EntityManager &em, EntityID ownerEntity);
    void Despawn(EntityManager &em);
    void SyncRuntimeState(EntityManager &em);
    EntityID GetSpawnedRootEntity() const { return m_SpawnedRootEntity; }

    EWidgetSpace GetWidgetSpace() const { return static_cast<EWidgetSpace>(Space); }
    void SetWidgetSpace(EWidgetSpace space) { Space = static_cast<int>(space); }

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const;

private:
    EntityID m_SpawnedRootEntity = 0;
    TEString m_SpawnedAssetPath;
};
