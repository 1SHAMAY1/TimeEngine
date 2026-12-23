#pragma once
#include "PreRequisites.h"
#include "TFunctionLibrary.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"
#include "EntityManager.hpp"
#include "CollisionTypes.hpp"
#include "TScriptValue.hpp"

class Scene;
class Entity;
class EntityManager;
class TComponent;

// ==========================================
// Managed Memory Allocation & Lifetime Helpers (Global Scope)
// ==========================================
template <typename T, typename... Args> inline TEScope<T> NewScope(Args &&...args)
{
    return CreateScope<T>(TEForward<Args>(args)...);
}

template <typename T, typename... Args> inline TERef<T> NewRef(Args &&...args)
{
    return CreateRef<T>(TEForward<Args>(args)...);
}

// ==========================================
// Spatial Query & Sweep Result Structure
// ==========================================
TE_STRUCT()
struct TESpatialHitResult
{
    TE_PROPERTY()
    bool Hit = false;
    TE_PROPERTY()
    TEVector2 Point = {0.0f, 0.0f};
    TE_PROPERTY()
    TEVector2 Normal = {0.0f, 0.0f};
    TE_PROPERTY()
    float Distance = 0.0f;
    TE_PROPERTY()
    float Fraction = 1.0f;
    TE_PROPERTY()
    uint32_t EntityID = 0;
    TE_PROPERTY()
    TEString EntityName;
    TE_PROPERTY()
    TEString EntityTag;
    class TComponent *Component = nullptr;
    TE_PROPERTY()
    bool StartPenetrating = false;

    constexpr explicit operator bool() const noexcept { return Hit; }
};

// ==========================================
// GameplayUtils - Gameplay & Scene Utilities
// ==========================================
TE_CLASS()
class TE_API GameplayUtils : public TFunctionLibrary
{
public:
    inline static const TEString StaticClassName = "GameplayUtils";

    // ── Build & Packaging Environment Queries ───────────────────────────
    TE_FUNCTION(Static, Public)
    static bool IsShippingBuild();

    TE_FUNCTION(Static, Public)
    static bool IsDevelopmentBuild();

    TE_FUNCTION(Static, Public)
    static bool IsEditor();

    TE_FUNCTION(Static, Public)
    static bool IsStandalone();

    // ── Container helpers ───────────────────────────────────────────────
    template <typename Container, typename Predicate>
    static auto FindFirst(Container &container, Predicate pred) -> decltype(container.Data())
    {
        for (size_t i = 0; i < container.Num(); ++i)
        {
            if (pred(container[i]))
                return &container[i];
        }
        return nullptr;
    }

    template <typename T> static bool Equals(const T &a, const T &b) { return a == b; }

    // ── Entity helpers ──────────────────────────────────────────────────
    TE_FUNCTION(Static, Public)
    static TEString GetEntityDisplayName(class EntityManager &mgr, Entity entity);
    TE_FUNCTION(Static, Public)
    static bool EntityContainsPoint(class EntityManager &mgr, Entity entity, const TEVector2 &worldPoint);
    TE_FUNCTION(Static, Public)
    static TEMatrix4 ResolveWorldTransform(class EntityManager &mgr, Entity entity, class TComponent *comp);
    TE_FUNCTION(Static, Public)
    static Entity PickEntity(Scene &scene, const TEVector2 &worldPoint);
    TE_FUNCTION(Static, Public)
    static Entity FindEntity(Scene &scene, const TEString &name);
    TE_FUNCTION(Static, Public)
    static bool AddComponentByName(Scene &scene, uint64_t entityID, const TEString &compName);
    TE_FUNCTION(Static, Public)
    static TScriptValue GetComponentProperty(Scene &scene, uint64_t entityID, const TEString &compName,
                                             const TEString &propName);
    TE_FUNCTION(Static, Public)
    static bool SetComponentProperty(Scene &scene, uint64_t entityID, const TEString &compName,
                                     const TEString &propName, const TScriptValue &val);
    TE_FUNCTION(Static, Public)
    static TEVector2 ViewportPixelToWorld(TEVector2 pixelPos, TEVector2 viewportSize, TEVector2 cameraPos,
                                          float cameraZoom);

    TE_FUNCTION(Static, Public)
    static TEVector2 WorldToViewportPixel(TEVector2 worldPos, TEVector2 viewportSize, TEVector2 cameraPos,
                                          float cameraZoom);

    // ── Spawning, Lifecycle & Application Helpers ─────────────────────────
    TE_FUNCTION(Static, Public)
    static Entity SpawnEntity(Scene &scene, const TEString &name = "SpawnedEntity",
                              const TEVector2 &position = {0.0f, 0.0f});

    template <typename T, typename... Args>
    static Entity Spawn(Scene &scene, const TEString &name = "SpawnedEntity", const TEVector2 &position = {0.0f, 0.0f},
                        Args &&...args)
    {
        Entity entity = SpawnEntity(scene, name, position);
        if constexpr (!TEIsSame_v<T, void>)
        {
            entity.template AddComponent<T>(TEForward<Args>(args)...);
        }
        return entity;
    }

    TE_FUNCTION(Static, Public)
    static void Destroy(Scene &scene, Entity entity);

    TE_FUNCTION(Static, Public)
    static void QuitGame();

    TE_FUNCTION(Static, Public)
    static TScriptValue Cast(const TScriptValue &val, const TEString &targetType);

    TE_FUNCTION(Static, Public)
    static Entity SpawnControllableGameObject(Scene &scene, const TEString &name = "ControllableObject",
                                              const TEVector2 &position = {0.0f, 0.0f});
    TE_FUNCTION(Static, Public)
    static TERef<class UIWidget> CreateWidget(const TEString &uiAssetPath);

    // ── Spatial Sweep Pipeline ───────────────────────────────────────────
    TE_FUNCTION(Static, Public)
    static TESpatialHitResult SweepLine(const TEVector2 &start, const TEVector2 &end, Scene *scene = nullptr,
                                        bool drawDebug = false, float debugDuration = 0.0f,
                                        const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                        const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION(Static, Public)
    static TEArray<TESpatialHitResult> MultiSweepLine(const TEVector2 &start, const TEVector2 &end,
                                                      Scene *scene = nullptr, bool drawDebug = false,
                                                      float debugDuration = 0.0f,
                                                      const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                      const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));

    TE_FUNCTION(Static, Public)
    static TESpatialHitResult SweepCircle(const TEVector2 &start, const TEVector2 &end,
                                          const TEVector2 &radius = {1.0f, 1.0f}, float angleRadians = 0.0f,
                                          Scene *scene = nullptr, bool drawDebug = false, float debugDuration = 0.0f,
                                          const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                          const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION(Static, Public)
    static TEArray<TESpatialHitResult> MultiSweepCircle(const TEVector2 &start, const TEVector2 &end,
                                                        const TEVector2 &radius = {1.0f, 1.0f},
                                                        float angleRadians = 0.0f, Scene *scene = nullptr,
                                                        bool drawDebug = false, float debugDuration = 0.0f,
                                                        const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                        const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));

    TE_FUNCTION(Static, Public)
    static TESpatialHitResult SweepBox(const TEVector2 &start, const TEVector2 &end, const TEVector2 &halfExtents,
                                       float angleRadians = 0.0f, Scene *scene = nullptr, bool drawDebug = false,
                                       float debugDuration = 0.0f,
                                       const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                       const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION(Static, Public)
    static TEArray<TESpatialHitResult> MultiSweepBox(const TEVector2 &start, const TEVector2 &end,
                                                     const TEVector2 &halfExtents, float angleRadians = 0.0f,
                                                     Scene *scene = nullptr, bool drawDebug = false,
                                                     float debugDuration = 0.0f,
                                                     const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                     const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));

    TE_FUNCTION(Static, Public)
    static TESpatialHitResult SweepCustom(const TEVector2 &start, const TEVector2 &end,
                                          const CollisionShape &shape, float angleRadians = 0.0f,
                                          Scene *scene = nullptr, bool drawDebug = false, float debugDuration = 0.0f,
                                          const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                          const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION(Static, Public)
    static TEArray<TESpatialHitResult> MultiSweepCustom(const TEVector2 &start, const TEVector2 &end,
                                                        const CollisionShape &shape, float angleRadians = 0.0f,
                                                        Scene *scene = nullptr, bool drawDebug = false,
                                                        float debugDuration = 0.0f,
                                                        const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                        const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
};
