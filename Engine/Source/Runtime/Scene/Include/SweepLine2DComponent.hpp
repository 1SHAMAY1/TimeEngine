#pragma once

#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Sweep Line 2D Component", Category = "Physics & Spatial Query")
class TE_API SweepLine2DComponent
{
public:
    GENERATED_BODY(SweepLine2DComponent)

    TE_PROPERTY(DisplayName = "Direction")
    TEVector2 Direction = TEVector2(0.0f, 1.0f);
    TE_PROPERTY(DisplayName = "Length")
    float Length = 100.0f;
    TE_PROPERTY(DisplayName = "Enabled")
    bool Enabled = true;
    TE_PROPERTY(DisplayName = "Draw Debug")
    bool DrawDebug = true;

    // Standard engine spatial query hit result
    TESpatialHitResult HitResult;

    SweepLine2DComponent() = default;
    ~SweepLine2DComponent() = default;

    void Tick(float deltaTime);

    bool PerformSweep(Scene *scene, EntityID ownerID = NullEntity);

    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const;
};

