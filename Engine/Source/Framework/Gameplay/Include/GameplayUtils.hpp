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
    inline static const TEStringView StaticClassName = "GameplayUtils";

    // ── Build & Packaging Environment Queries ───────────────────────────
    TE_FUNCTION()
    static bool IsShippingBuild();

    TE_FUNCTION()
    static bool IsDevelopmentBuild();

    TE_FUNCTION()
    static bool IsEditor();

    TE_FUNCTION()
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
    TE_FUNCTION()
    static TEString GetEntityDisplayName(class EntityManager &mgr, Entity entity);
    TE_FUNCTION()
    static bool EntityContainsPoint(class EntityManager &mgr, Entity entity, const TEVector2 &worldPoint);
    TE_FUNCTION()
    static TEMatrix4 ResolveWorldTransform(class EntityManager &mgr, Entity entity);
    TE_FUNCTION()
    static Entity PickEntity(Scene &scene, const TEVector2 &worldPoint);
    TE_FUNCTION()
    static Entity FindEntity(Scene &scene, const TEString &name);
    TE_FUNCTION()
    static bool AddComponentByName(Scene &scene, uint64_t entityID, const TEString &compName);
    TE_FUNCTION()
    static TScriptValue GetComponent(Scene &scene, uint64_t entityID, const TEString &compName);
    TE_FUNCTION()
    static bool HasComponent(Scene &scene, uint64_t entityID, const TEString &compName);
    TE_FUNCTION()
    static bool RemoveComponent(Scene &scene, uint64_t entityID, const TEString &compName);
    TE_FUNCTION()
    static TEString GetComponentTypeName(const TScriptValue &obj);
    TE_FUNCTION()
    static bool IsComponentType(const TScriptValue &obj, const TEString &compName);
    TE_FUNCTION()
    static TEArray<TEString> GetComponentNames(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static TScriptValue GetComponentProperty(Scene &scene, uint64_t entityID, const TEString &compName,
                                             const TEString &propName);
    TE_FUNCTION()
    static bool SetComponentProperty(Scene &scene, uint64_t entityID, const TEString &compName,
                                     const TEString &propName, const TScriptValue &val);
    TE_FUNCTION()
    static TScriptValue GetActiveScene();
    TE_FUNCTION()
    static bool EntityExists(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static uint64_t GetEntityID(Entity entity);
    TE_FUNCTION()
    static bool SetParent(Scene &scene, uint64_t childID, uint64_t parentID);
    TE_FUNCTION()
    static uint64_t GetParent(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static TEString GetEntityTag(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static bool SetEntityTag(Scene &scene, uint64_t entityID, const TEString &tag);
    TE_FUNCTION()
    static TEArray<Entity> FindEntitiesByTag(Scene &scene, const TEString &tag);
    TE_FUNCTION()
    static TEArray<Entity> GetEntitiesWithComponent(Scene &scene, const TEString &compName);
    TE_FUNCTION()
    static TEVector GetEntityPosition(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static bool SetEntityPosition(Scene &scene, uint64_t entityID, const TEVector &pos);
    TE_FUNCTION()
    static TEVector GetEntityRotationDeg(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static bool SetEntityRotationDeg(Scene &scene, uint64_t entityID, const TEVector &rotDeg);
    TE_FUNCTION()
    static TEVector GetEntityScale(Scene &scene, uint64_t entityID);
    TE_FUNCTION()
    static bool SetEntityScale(Scene &scene, uint64_t entityID, const TEVector &scale);
    TE_FUNCTION()
    static uint64_t LoadAssetHandle(const TEString &assetPath);
    TE_FUNCTION()
    static TEVector2 ViewportPixelToWorld(TEVector2 pixelPos, TEVector2 viewportSize, TEVector2 cameraPos,
                                          float cameraZoom);

    TE_FUNCTION()
    static TEVector2 WorldToViewportPixel(TEVector2 worldPos, TEVector2 viewportSize, TEVector2 cameraPos,
                                          float cameraZoom);

    // ── Spawning, Lifecycle & Application Helpers ─────────────────────────
    TE_FUNCTION()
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

    TE_FUNCTION()
    static void Destroy(Scene &scene, Entity entity);

    TE_FUNCTION()
    static void QuitGame();

    TE_FUNCTION()
    static TScriptValue Cast(const TScriptValue &val, const TEString &targetType);

    TE_FUNCTION()
    static Entity SpawnUI(Scene &scene, const TEString &uiAssetPath);

    // ── Spatial Sweep Pipeline ───────────────────────────────────────────
    TE_FUNCTION()
    static TESpatialHitResult SweepLine(const TEVector2 &start, const TEVector2 &end, Scene *scene = nullptr,
                                        bool drawDebug = false, float debugDuration = 0.0f,
                                        const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                        const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION()
    static TEArray<TESpatialHitResult> MultiSweepLine(const TEVector2 &start, const TEVector2 &end,
                                                      Scene *scene = nullptr, bool drawDebug = false,
                                                      float debugDuration = 0.0f,
                                                      const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                      const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));

    TE_FUNCTION()
    static TESpatialHitResult SweepCircle(const TEVector2 &start, const TEVector2 &end,
                                          const TEVector2 &radius = {1.0f, 1.0f}, float angleRadians = 0.0f,
                                          Scene *scene = nullptr, bool drawDebug = false, float debugDuration = 0.0f,
                                          const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                          const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION()
    static TEArray<TESpatialHitResult> MultiSweepCircle(const TEVector2 &start, const TEVector2 &end,
                                                        const TEVector2 &radius = {1.0f, 1.0f},
                                                        float angleRadians = 0.0f, Scene *scene = nullptr,
                                                        bool drawDebug = false, float debugDuration = 0.0f,
                                                        const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                        const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));

    TE_FUNCTION()
    static TESpatialHitResult SweepBox(const TEVector2 &start, const TEVector2 &end, const TEVector2 &halfExtents,
                                       float angleRadians = 0.0f, Scene *scene = nullptr, bool drawDebug = false,
                                       float debugDuration = 0.0f,
                                       const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                       const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION()
    static TEArray<TESpatialHitResult> MultiSweepBox(const TEVector2 &start, const TEVector2 &end,
                                                     const TEVector2 &halfExtents, float angleRadians = 0.0f,
                                                     Scene *scene = nullptr, bool drawDebug = false,
                                                     float debugDuration = 0.0f,
                                                     const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                     const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));

    TE_FUNCTION()
    static TESpatialHitResult SweepCustom(const TEVector2 &start, const TEVector2 &end, const CollisionShape &shape,
                                          float angleRadians = 0.0f, Scene *scene = nullptr, bool drawDebug = false,
                                          float debugDuration = 0.0f,
                                          const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                          const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
    TE_FUNCTION()
    static TEArray<TESpatialHitResult> MultiSweepCustom(const TEVector2 &start, const TEVector2 &end,
                                                        const CollisionShape &shape, float angleRadians = 0.0f,
                                                        Scene *scene = nullptr, bool drawDebug = false,
                                                        float debugDuration = 0.0f,
                                                        const TEColor &traceColor = TEColor(0.0f, 1.0f, 0.0f, 1.0f),
                                                        const TEColor &hitColor = TEColor(1.0f, 0.0f, 0.0f, 1.0f));
};
