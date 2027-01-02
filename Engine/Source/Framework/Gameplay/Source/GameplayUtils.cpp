#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "Application.hpp"
#include "Plugin/PluginManager.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"
#include "TagComponent.hpp"
#include "TransformComponent.hpp"
#include "UIAsset.hpp"
#include "PhysicsWorld.hpp"
#include "Renderer2D.hpp"
#include "SceneManager.hpp"
#include "AssetManager.hpp"
#include "SpriteComponent.hpp"
#include "FlipBookComponent.hpp"
#include "AnimationStateMachine2DComponent.hpp"
#include "Texture.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

// ── Build & Packaging Environment Queries ────────────────────────────────────
bool GameplayUtils::IsShippingBuild()
{
#if defined(TE_SHIPPING)
    return true;
#else
    return false;
#endif
}

bool GameplayUtils::IsDevelopmentBuild() { return !IsShippingBuild(); }

bool GameplayUtils::IsEditor()
{
#if defined(TE_EDITOR)
    return true;
#else
    return false;
#endif
}

bool GameplayUtils::IsStandalone() { return !IsEditor(); }

TEString GameplayUtils::GetEntityDisplayName(EntityManager &mgr, Entity entity)
{
    if (auto *tag = mgr.GetComponent<TagComponent>(entity))
    {
        if (!tag->Tag.empty())
            return tag->Tag;
    }
    return TEString("Entity ") + TEString::FromInt64((uint64_t)entity);
}

TEMatrix4 GameplayUtils::ResolveWorldTransform(EntityManager &mgr, Entity entity)
{
    // Accumulate entity world transform by walking up the entity parent chain
    TEMatrix4 entityWorldModel(1.0f);
    TEArray<TEMatrix4> entityMatrices;

    Entity currEntity = entity;
    int depthGuard = 0;
    while (currEntity.IsValid() && depthGuard++ < 64)
    {
        if (auto *tc = mgr.GetComponent<TransformComponent>(currEntity))
        {
            entityMatrices.push_back(tc->Transform.GetMatrix());
            if (tc->Parent != 0 && mgr.IsValid(tc->Parent))
            {
                currEntity = Entity(tc->Parent, &mgr);
            }
            else
            {
                break;
            }
        }
        else
        {
            break;
        }
    }

    entityMatrices.Reverse();
    for (const auto &mat : entityMatrices)
    {
        entityWorldModel = entityWorldModel * mat;
    }

    return entityWorldModel;
}

bool GameplayUtils::EntityContainsPoint(EntityManager &mgr, Entity entity, const TEVector2 &worldPoint)
{
    TEMatrix4 worldModel = ResolveWorldTransform(mgr, entity);
    TEArray<ComponentID> compIDs;
    mgr.GetAllComponentIDs(entity.GetID(), compIDs);

    auto &registry = ComponentRegistry::Get();
    for (size_t i = 0; i < compIDs.Num(); ++i)
    {
        const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]);
        if (!meta || !meta->GeometryOps.ContainsPoint)
            continue;

        const void *raw = mgr.GetComponentRaw(entity.GetID(), compIDs[i]);
        if (raw && meta->GeometryOps.ContainsPoint(raw, worldModel, worldPoint))
        {
            TE_CORE_INFO("[PickEntity] Hit component '{0}' on entity '{1}'", meta->ClassName,
                         GetEntityDisplayName(mgr, entity));
            return true;
        }
    }

    // Fallback: proximity check on transform origin
    if (mgr.GetComponent<TransformComponent>(entity))
    {
        TEVector2 pos = {worldModel[3][0], worldModel[3][1]};
        float d = Distance(worldPoint, pos);
        if (d <= 0.5f)
        {
            TE_CORE_INFO("[PickEntity] Hit proximity (dist={0}) on entity '{1}'", d, GetEntityDisplayName(mgr, entity));
            return true;
        }
    }

    return false;
}

Entity GameplayUtils::PickEntity(Scene &scene, const TEVector2 &worldPoint)
{
    auto &entityManager = scene.GetEntityManager();
    Entity result; // invalid by default
    entityManager.ForEachAliveEntity(
        [&](EntityID id)
        {
            Entity e(id, &entityManager);
            if (EntityContainsPoint(entityManager, e, worldPoint))
                result = e; // last hit wins (topmost drawn last)
        });
    return result;
}

TEVector2 GameplayUtils::ViewportPixelToWorld(TEVector2 pixelPos, TEVector2 viewportSize, TEVector2 cameraPos,
                                              float cameraZoom)
{
    float aspect = (viewportSize.y > 0) ? viewportSize.x / viewportSize.y : 1.0f;
    float vpW = (viewportSize.x > 0) ? viewportSize.x : 1.0f;
    float vpH = (viewportSize.y > 0) ? viewportSize.y : 1.0f;

    TEVector2 world;
    world.x = ((pixelPos.x / vpW) * 2.0f - 1.0f) * aspect * cameraZoom + cameraPos.x;
    world.y = (1.0f - (pixelPos.y / vpH) * 2.0f) * cameraZoom + cameraPos.y;
    return world;
}

TEVector2 GameplayUtils::WorldToViewportPixel(TEVector2 worldPos, TEVector2 viewportSize, TEVector2 cameraPos,
                                              float cameraZoom)
{
    float aspect = (viewportSize.y > 0) ? viewportSize.x / viewportSize.y : 1.0f;
    float vpW = (viewportSize.x > 0) ? viewportSize.x : 1.0f;
    float vpH = (viewportSize.y > 0) ? viewportSize.y : 1.0f;

    float denomX = (aspect * cameraZoom);
    if (denomX == 0.0f)
        denomX = 1.0f;
    float denomY = cameraZoom;
    if (denomY == 0.0f)
        denomY = 1.0f;

    TEVector2 pixel;
    pixel.x = (((worldPos.x - cameraPos.x) / denomX) + 1.0f) * 0.5f * vpW;
    pixel.y = (1.0f - ((worldPos.y - cameraPos.y) / denomY)) * 0.5f * vpH;
    return pixel;
}

Entity GameplayUtils::FindEntity(Scene &scene, const TEString &name)
{
    auto &em = scene.GetEntityManager();
    Entity found;
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (found.IsValid())
                return;
            auto *tag = em.GetComponent<TagComponent>(id);
            if (tag && tag->Tag == name)
                found = Entity(id, &em);
        });
    return found;
}

bool GameplayUtils::AddComponentByName(Scene &scene, uint64_t entityID, const TEString &compName)
{
    if (entityID == 0)
        return false;
    const auto *meta = ComponentRegistry::Get().GetMetadata(compName);
    if (meta && meta->Factory)
        return meta->Factory(&scene.GetEntityManager(), entityID) != nullptr;
    return false;
}

TScriptValue GameplayUtils::GetComponent(Scene &scene, uint64_t entityID, const TEString &compName)
{
    if (entityID == 0 || !scene.GetEntityManager().IsValid(entityID))
        return TScriptValue::Nil();
    ComponentID compID = ComponentTypeRegistry::Get().FindByName(TEStringView(compName.c_str(), compName.Len()));
    if (compID == NullComponentID)
        return TScriptValue::Nil();
    void *rawComp = scene.GetEntityManager().GetComponentRaw(entityID, compID);
    if (!rawComp)
        return TScriptValue::Nil();

    TETypeId typeId = TEReflectionRegistry::Get().FindTypeId(compName);
    if (typeId == TE_INVALID_TYPE_ID)
        typeId = TEReflectionRegistry::Get().InternTypeId(compName);
    return TScriptValue::ObjectRef(reinterpret_cast<uint64_t>(rawComp), typeId);
}

bool GameplayUtils::HasComponent(Scene &scene, uint64_t entityID, const TEString &compName)
{
    if (entityID == 0 || !scene.GetEntityManager().IsValid(entityID))
        return false;
    ComponentID compID = ComponentTypeRegistry::Get().FindByName(TEStringView(compName.c_str(), compName.Len()));
    if (compID == NullComponentID)
        return false;
    return scene.GetEntityManager().GetComponentRaw(entityID, compID) != nullptr;
}

bool GameplayUtils::RemoveComponent(Scene &scene, uint64_t entityID, const TEString &compName)
{
    if (entityID == 0 || !scene.GetEntityManager().IsValid(entityID))
        return false;
    ComponentID compID = ComponentTypeRegistry::Get().FindByName(TEStringView(compName.c_str(), compName.Len()));
    if (compID == NullComponentID)
        return false;
    if (!scene.GetEntityManager().GetComponentRaw(entityID, compID))
        return false;
    scene.GetEntityManager().RemoveComponentByID(entityID, compID);
    return true;
}

TEString GameplayUtils::GetComponentTypeName(const TScriptValue &obj)
{
    if (obj.type != EScriptValueType::ObjectRef || obj.handleVal.typeId == TE_INVALID_TYPE_ID)
        return "";
    return TEReflectionRegistry::Get().GetTypeName(obj.handleVal.typeId);
}

bool GameplayUtils::IsComponentType(const TScriptValue &obj, const TEString &compName)
{
    if (obj.type != EScriptValueType::ObjectRef || obj.handleVal.typeId == TE_INVALID_TYPE_ID)
        return false;
    const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(obj.handleVal.typeId);
    if (typeName == compName)
        return true;
    const TETypeId targetId = TEReflectionRegistry::Get().FindTypeId(compName);
    return (targetId != TE_INVALID_TYPE_ID) &&
           TEReflectionRegistry::Get().IsTypeAssignableTo(obj.handleVal.typeId, targetId);
}

TEArray<TEString> GameplayUtils::GetComponentNames(Scene &scene, uint64_t entityID)
{
    TEArray<TEString> out;
    if (entityID == 0 || !scene.GetEntityManager().IsValid(entityID))
        return out;
    TEArray<ComponentID> compIDs;
    scene.GetEntityManager().GetAllComponentIDs(entityID, compIDs);
    const auto &registry = ComponentRegistry::Get();
    for (size_t i = 0; i < compIDs.Num(); ++i)
    {
        if (const ComponentMetadata *meta = registry.GetMetadataByID(compIDs[i]))
            out.Add(meta->ClassName);
    }
    return out;
}

TScriptValue GameplayUtils::GetActiveScene()
{
    TERef<Scene> active = SceneManager::GetCurrentScene();
    if (!active)
        return TScriptValue::Nil();
    TETypeId sceneTypeId = TEReflectionRegistry::Get().FindTypeId("Scene");
    if (sceneTypeId == TE_INVALID_TYPE_ID)
        sceneTypeId = TEReflectionRegistry::Get().InternTypeId("Scene");
    return TScriptValue::ObjectRef(reinterpret_cast<uint64_t>(active.get()), sceneTypeId);
}

bool GameplayUtils::EntityExists(Scene &scene, uint64_t entityID)
{
    return entityID != 0 && scene.GetEntityManager().IsValid(entityID);
}

uint64_t GameplayUtils::GetEntityID(Entity entity) { return entity.IsValid() ? entity.GetID() : 0; }

bool GameplayUtils::SetParent(Scene &scene, uint64_t childID, uint64_t parentID)
{
    auto &em = scene.GetEntityManager();
    if (childID == 0 || !em.IsValid(childID))
        return false;
    if (parentID != 0 && !em.IsValid(parentID))
        return false;
    scene.SetParent(Entity(childID, &em), parentID != 0 ? Entity(parentID, &em) : Entity());
    return true;
}

uint64_t GameplayUtils::GetParent(Scene &scene, uint64_t entityID)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return 0;
    const auto *tc = em.GetComponent<TransformComponent>(entityID);
    return tc ? tc->Parent : 0;
}

TEString GameplayUtils::GetEntityTag(Scene &scene, uint64_t entityID)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return "";
    const auto *tag = em.GetComponent<TagComponent>(entityID);
    return tag ? tag->Tag : TEString("");
}

bool GameplayUtils::SetEntityTag(Scene &scene, uint64_t entityID, const TEString &tag)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return false;
    auto *tagComp = em.GetComponent<TagComponent>(entityID);
    if (!tagComp)
        tagComp = em.AddComponent<TagComponent>(entityID);
    if (!tagComp)
        return false;
    tagComp->Tag = tag;
    return true;
}

TEArray<Entity> GameplayUtils::FindEntitiesByTag(Scene &scene, const TEString &tag)
{
    TEArray<Entity> out;
    auto &em = scene.GetEntityManager();
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            const auto *tagComp = em.GetComponent<TagComponent>(id);
            if (tagComp && tagComp->Tag == tag)
                out.Add(Entity(id, &em));
        });
    return out;
}

TEArray<Entity> GameplayUtils::GetEntitiesWithComponent(Scene &scene, const TEString &compName)
{
    TEArray<Entity> out;
    ComponentID compID = ComponentTypeRegistry::Get().FindByName(TEStringView(compName.c_str(), compName.Len()));
    if (compID == NullComponentID)
        return out;
    auto &em = scene.GetEntityManager();
    em.ForEachAliveEntity(
        [&](EntityID id)
        {
            if (em.GetComponentRaw(id, compID) != nullptr)
                out.Add(Entity(id, &em));
        });
    return out;
}

TEVector GameplayUtils::GetEntityPosition(Scene &scene, uint64_t entityID)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return TEVector(0.0f, 0.0f, 0.0f);
    const auto *tc = em.GetComponent<TransformComponent>(entityID);
    return tc ? tc->Transform.Position : TEVector(0.0f, 0.0f, 0.0f);
}

bool GameplayUtils::SetEntityPosition(Scene &scene, uint64_t entityID, const TEVector &pos)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return false;
    auto *tc = em.GetComponent<TransformComponent>(entityID);
    if (!tc)
        return false;
    tc->Transform.Position = pos;
    return true;
}

TEVector GameplayUtils::GetEntityRotationDeg(Scene &scene, uint64_t entityID)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return TEVector(0.0f, 0.0f, 0.0f);
    const auto *tc = em.GetComponent<TransformComponent>(entityID);
    return tc ? tc->Transform.Rotation.ToVec3() : TEVector(0.0f, 0.0f, 0.0f);
}

bool GameplayUtils::SetEntityRotationDeg(Scene &scene, uint64_t entityID, const TEVector &rotDeg)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return false;
    auto *tc = em.GetComponent<TransformComponent>(entityID);
    if (!tc)
        return false;
    tc->Transform.Rotation = TERotator(rotDeg.x, rotDeg.y, rotDeg.z);
    return true;
}

TEVector GameplayUtils::GetEntityScale(Scene &scene, uint64_t entityID)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return TEVector(1.0f, 1.0f, 1.0f);
    const auto *tc = em.GetComponent<TransformComponent>(entityID);
    return tc ? tc->Transform.Scale.Scale : TEVector(1.0f, 1.0f, 1.0f);
}

bool GameplayUtils::SetEntityScale(Scene &scene, uint64_t entityID, const TEVector &scale)
{
    auto &em = scene.GetEntityManager();
    if (entityID == 0 || !em.IsValid(entityID))
        return false;
    auto *tc = em.GetComponent<TransformComponent>(entityID);
    if (!tc)
        return false;
    tc->Transform.Scale.Scale = scale;
    return true;
}

uint64_t GameplayUtils::LoadAssetHandle(const TEString &assetPath)
{
    return assetPath.IsEmpty() ? 0ull : static_cast<uint64_t>(AssetManager::LoadAsset(assetPath));
}

TScriptValue GameplayUtils::GetComponentProperty(Scene &scene, uint64_t entityID, const TEString &compName,
                                                 const TEString &propName)
{
    if (entityID == 0)
        return TScriptValue::Nil();
    const auto *meta = ComponentRegistry::Get().GetMetadata(compName);
    if (!meta)
        return TScriptValue::Nil();
    ComponentID compID = ComponentTypeRegistry::Get().FindByName(TEStringView(compName.c_str(), compName.Len()));
    void *rawComp = (compID != NullComponentID) ? scene.GetEntityManager().GetComponentRaw(entityID, compID) : nullptr;
    if (rawComp)
    {
        for (const auto &prop : meta->Properties)
        {
            if (prop.Name == propName && prop.SerializeFunc)
            {
                TEString raw = prop.SerializeFunc(rawComp);
                if (raw == "true")
                    return TScriptValue::Bool(true);
                if (raw == "false")
                    return TScriptValue::Bool(false);
                if (!raw.IsEmpty())
                {
                    bool isNumeric = true;
                    bool hasDigit = false;
                    size_t start = (raw[0] == '-' || raw[0] == '+') ? 1 : 0;
                    bool hasDot = false;
                    for (size_t i = start; i < raw.Length(); ++i)
                    {
                        if (raw[i] >= '0' && raw[i] <= '9')
                            hasDigit = true;
                        else if (raw[i] == '.' && !hasDot)
                            hasDot = true;
                        else
                        {
                            isNumeric = false;
                            break;
                        }
                    }
                    if (isNumeric && hasDigit)
                    {
                        float64 num = raw.ToDouble();
                        return TScriptValue::Number(num);
                    }
                }
                return TScriptValue::String(raw);
            }
        }
    }
    return TScriptValue::Nil();
}

bool GameplayUtils::SetComponentProperty(Scene &scene, uint64_t entityID, const TEString &compName,
                                         const TEString &propName, const TScriptValue &val)
{
    if (entityID == 0)
        return false;
    const auto *meta = ComponentRegistry::Get().GetMetadata(compName);
    if (!meta)
        return false;
    TEString serializedVal = val.ToString();
    ComponentID compID = ComponentTypeRegistry::Get().FindByName(TEStringView(compName.c_str(), compName.Len()));
    void *rawComp = (compID != NullComponentID) ? scene.GetEntityManager().GetComponentRaw(entityID, compID) : nullptr;
    if (rawComp)
    {
        for (const auto &prop : meta->Properties)
        {
            if (prop.Name == propName && prop.DeserializeFunc)
            {
                prop.DeserializeFunc(rawComp, serializedVal);
                return true;
            }
        }
    }
    return false;
}

Entity GameplayUtils::SpawnEntity(Scene &scene, const TEString &name, const TEVector2 &position)
{
    Entity entity = scene.CreateEntity(name);
    auto *transform = entity.GetComponent<TransformComponent>();
    if (transform)
    {
        transform->Transform.Position.x = position.x;
        transform->Transform.Position.y = position.y;
    }
    return entity;
}

void GameplayUtils::Destroy(Scene &scene, Entity entity)
{
    if (entity.IsValid())
    {
        scene.DestroyEntity(entity);
    }
}

void GameplayUtils::QuitGame() { Application::Get().Close(); }

TScriptValue GameplayUtils::Cast(const TScriptValue &val, const TEString &targetType)
{
    if (targetType.Equals("Int", ESearchCase::IgnoreCase) || targetType.Equals("int32", ESearchCase::IgnoreCase))
        return TScriptValue::Number(static_cast<double>(static_cast<int32_t>(val.AsNumber())));
    if (targetType.Equals("Float", ESearchCase::IgnoreCase) || targetType.Equals("Double", ESearchCase::IgnoreCase))
        return TScriptValue::Number(val.AsNumber());
    if (targetType.Equals("Bool", ESearchCase::IgnoreCase))
        return TScriptValue::Bool(val.IsTruthy());
    if (targetType.Equals("String", ESearchCase::IgnoreCase))
        return TScriptValue::String(val.ToString());
    if (const TEReflectedEnum *en = TEReflectionRegistry::Get().FindEnum(targetType))
    {
        if (val.IsString())
        {
            int64_t enumVal = 0;
            if (en->FindValueByName(val.AsString(), enumVal))
                return TScriptValue::Number(static_cast<double>(enumVal));
        }
        return TScriptValue::Number(val.AsNumber());
    }
    return val;
}

Entity GameplayUtils::SpawnUI(Scene &scene, const TEString &uiAssetPath)
{
    const EntityID rootId = UIAsset::SpawnAssetIntoECS(scene.GetEntityManager(), uiAssetPath);
    return rootId != 0 ? Entity(rootId, &scene.GetEntityManager()) : Entity();
}

static void DrawDebugSweepInternal(const TEVector2 &start, const TEVector2 &end, const TESpatialHitResult &hit,
                                   const TEColor &traceColor, const TEColor &hitColor)
{
    // If future persistent duration debug system is wired, debugDuration can register timer;
    // for direct frame debug, submit lines to active Renderer2D if available or active pipeline.
    (void)traceColor;
    (void)hitColor;
    (void)start;
    (void)end;
    (void)hit;
}

TESpatialHitResult GameplayUtils::SweepLine(const TEVector2 &start, const TEVector2 &end, Scene *scene, bool drawDebug,
                                            float debugDuration, const TEColor &traceColor, const TEColor &hitColor)
{
    TESpatialHitResult result{};
    if (scene && scene->GetPhysicsWorld())
    {
        result = scene->GetPhysicsWorld()->SweepLine(start, end);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        DrawDebugSweepInternal(start, end, result, traceColor, hitColor);
    }
    return result;
}

TEArray<TESpatialHitResult> GameplayUtils::MultiSweepLine(const TEVector2 &start, const TEVector2 &end, Scene *scene,
                                                          bool drawDebug, float debugDuration,
                                                          const TEColor &traceColor, const TEColor &hitColor)
{
    TEArray<TESpatialHitResult> results{};
    if (scene && scene->GetPhysicsWorld())
    {
        results = scene->GetPhysicsWorld()->MultiSweepLine(start, end);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        for (const auto &hit : results)
        {
            DrawDebugSweepInternal(start, end, hit, traceColor, hitColor);
        }
    }
    return results;
}

TESpatialHitResult GameplayUtils::SweepCircle(const TEVector2 &start, const TEVector2 &end, const TEVector2 &radius,
                                              float angleRadians, Scene *scene, bool drawDebug, float debugDuration,
                                              const TEColor &traceColor, const TEColor &hitColor)
{
    TESpatialHitResult result{};
    if (scene && scene->GetPhysicsWorld())
    {
        result = scene->GetPhysicsWorld()->SweepCircle(start, end, radius, angleRadians);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        DrawDebugSweepInternal(start, end, result, traceColor, hitColor);
    }
    return result;
}

TEArray<TESpatialHitResult> GameplayUtils::MultiSweepCircle(const TEVector2 &start, const TEVector2 &end,
                                                            const TEVector2 &radius, float angleRadians, Scene *scene,
                                                            bool drawDebug, float debugDuration,
                                                            const TEColor &traceColor, const TEColor &hitColor)
{
    TEArray<TESpatialHitResult> results{};
    if (scene && scene->GetPhysicsWorld())
    {
        results = scene->GetPhysicsWorld()->MultiSweepCircle(start, end, radius, angleRadians);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        for (const auto &hit : results)
        {
            DrawDebugSweepInternal(start, end, hit, traceColor, hitColor);
        }
    }
    return results;
}

TESpatialHitResult GameplayUtils::SweepBox(const TEVector2 &start, const TEVector2 &end, const TEVector2 &halfExtents,
                                           float angleRadians, Scene *scene, bool drawDebug, float debugDuration,
                                           const TEColor &traceColor, const TEColor &hitColor)
{
    TESpatialHitResult result{};
    if (scene && scene->GetPhysicsWorld())
    {
        result = scene->GetPhysicsWorld()->SweepBox(start, end, halfExtents, angleRadians);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        DrawDebugSweepInternal(start, end, result, traceColor, hitColor);
    }
    return result;
}

TEArray<TESpatialHitResult> GameplayUtils::MultiSweepBox(const TEVector2 &start, const TEVector2 &end,
                                                         const TEVector2 &halfExtents, float angleRadians, Scene *scene,
                                                         bool drawDebug, float debugDuration, const TEColor &traceColor,
                                                         const TEColor &hitColor)
{
    TEArray<TESpatialHitResult> results{};
    if (scene && scene->GetPhysicsWorld())
    {
        results = scene->GetPhysicsWorld()->MultiSweepBox(start, end, halfExtents, angleRadians);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        for (const auto &hit : results)
        {
            DrawDebugSweepInternal(start, end, hit, traceColor, hitColor);
        }
    }
    return results;
}

TESpatialHitResult GameplayUtils::SweepCustom(const TEVector2 &start, const TEVector2 &end, const CollisionShape &shape,
                                              float angleRadians, Scene *scene, bool drawDebug, float debugDuration,
                                              const TEColor &traceColor, const TEColor &hitColor)
{
    TESpatialHitResult result{};
    if (scene && scene->GetPhysicsWorld())
    {
        result = scene->GetPhysicsWorld()->SweepCustom(start, end, shape, angleRadians);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        DrawDebugSweepInternal(start, end, result, traceColor, hitColor);
    }
    return result;
}

TEArray<TESpatialHitResult> GameplayUtils::MultiSweepCustom(const TEVector2 &start, const TEVector2 &end,
                                                            const CollisionShape &shape, float angleRadians,
                                                            Scene *scene, bool drawDebug, float debugDuration,
                                                            const TEColor &traceColor, const TEColor &hitColor)
{
    TEArray<TESpatialHitResult> results{};
    if (scene && scene->GetPhysicsWorld())
    {
        results = scene->GetPhysicsWorld()->MultiSweepCustom(start, end, shape, angleRadians);
    }
    if (drawDebug)
    {
        (void)debugDuration;
        for (const auto &hit : results)
        {
            DrawDebugSweepInternal(start, end, hit, traceColor, hitColor);
        }
    }
    return results;
}
