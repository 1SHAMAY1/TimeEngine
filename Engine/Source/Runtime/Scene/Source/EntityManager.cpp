#include "PreRequisites.h"
#include "EntityManager.hpp"
#include "TComponent.hpp"
#include "TransformComponent.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Reflection/TEReflection.hpp"

Entity TComponent::GetOwnerEntity() const { return Entity((EntityID)Owner, Manager); }

EntityManager::EntityManager()
{
    TEBitSet<MaxComponentTypes> emptyMask;
    TEArray<ComponentTypeInfo> emptyTypes;
    m_Archetypes.Add(Archetype(emptyMask, emptyTypes));
    m_MaskToArchetype[emptyMask] = 0;
}

Entity EntityManager::CreateEntity()
{
    EntityID id = m_NextEntityID++;
    m_AliveEntities.Add(id);

    size_t row = m_Archetypes[0].AddEntity(id);
    m_EntityLocations[id] = {0, row};

    return Entity(id, this);
}

Entity EntityManager::CreateEntityWithID(EntityID id)
{
    if (IsValid(id))
        return CreateEntity();

    if (id >= m_NextEntityID)
        m_NextEntityID = id + 1;

    m_AliveEntities.Add(id);

    size_t row = m_Archetypes[0].AddEntity(id);
    m_EntityLocations[id] = {0, row};

    return Entity(id, this);
}

void EntityManager::DestroyEntity(Entity entity)
{
    EntityID id = entity.GetID();
    if (!IsValid(id))
        return;

    m_AliveEntities.Remove(id);
    const EntityLocation *locPtr = m_EntityLocations.Find(id);
    if (locPtr)
    {
        EntityLocation loc = *locPtr;
        EntityID movedEntity = m_Archetypes[loc.ArchetypeIndex].RemoveEntitySwapLast(loc.Row);
        if (movedEntity != NullEntity)
        {
            m_EntityLocations[movedEntity].Row = loc.Row;
        }
        m_EntityLocations.Remove(id);
    }
}

void EntityManager::RemoveAllComponents(EntityID entityID)
{
    if (!IsValid(entityID))
        return;

    const EntityLocation *locPtr = m_EntityLocations.Find(entityID);
    if (!locPtr || locPtr->ArchetypeIndex == 0)
        return;

    MoveEntity(entityID, 0);
}

void EntityManager::RemoveComponentInstance(EntityID entityID, TComponent *instance)
{
    if (!instance || !IsValid(entityID))
        return;

    const EntityLocation *locPtr = m_EntityLocations.Find(entityID);
    if (!locPtr)
        return;

    EntityLocation loc = *locPtr;
    Archetype &arch = m_Archetypes[loc.ArchetypeIndex];

    for (const auto &typeInfo : arch.GetTypeInfos())
    {
        void *compPtr = arch.GetComponentRaw(typeInfo.ID, loc.Row);
        if (compPtr == static_cast<void *>(instance))
        {
            TEBitSet<MaxComponentTypes> newMask = arch.GetMask();
            newMask.Reset(typeInfo.ID);

            TEArray<ComponentTypeInfo> newTypes;
            for (const auto &t : arch.GetTypeInfos())
            {
                if (t.ID != typeInfo.ID)
                    newTypes.Add(t);
            }

            size_t targetIdx = GetOrCreateArchetype(newMask, newTypes);
            MoveEntity(entityID, targetIdx);
            break;
        }
    }
}

TEArray<TComponent *> EntityManager::GetAllComponents(EntityID entityID) const
{
    TEArray<TComponent *> results;
    const EntityLocation *locPtr = m_EntityLocations.Find(entityID);
    if (!locPtr)
        return results;

    const EntityLocation &loc = *locPtr;
    if (loc.ArchetypeIndex >= m_Archetypes.Num())
        return results;

    const auto &arch = m_Archetypes[loc.ArchetypeIndex];
    for (const auto &typeInfo : arch.GetTypeInfos())
    {
        void *raw = const_cast<Archetype &>(arch).GetComponentRaw(typeInfo.ID, loc.Row);
        if (raw)
        {
            results.Add(static_cast<TComponent *>(raw));
        }
    }
    return results;
}

TEArray<Archetype *> EntityManager::GetArchetypesMatching(const TEBitSet<MaxComponentTypes> &mask)
{
    TEArray<Archetype *> matches;
    for (auto &arch : m_Archetypes)
    {
        if ((arch.GetMask() & mask) == mask)
        {
            matches.Add(&arch);
        }
    }
    return matches;
}

size_t EntityManager::GetOrCreateArchetype(const TEBitSet<MaxComponentTypes> &mask, const TEArray<ComponentTypeInfo> &typeInfos)
{
    if (const size_t *found = m_MaskToArchetype.Find(mask))
    {
        return *found;
    }

    size_t newIdx = m_Archetypes.Num();
    m_Archetypes.Add(Archetype(mask, typeInfos));
    m_MaskToArchetype[mask] = newIdx;
    return newIdx;
}

void EntityManager::MoveEntity(EntityID entityID, size_t targetArchetypeIndex)
{
    const EntityLocation *locPtr = m_EntityLocations.Find(entityID);
    if (!locPtr)
        return;

    EntityLocation srcLoc = *locPtr;
    if (srcLoc.ArchetypeIndex == targetArchetypeIndex)
        return;

    Archetype &srcArch = m_Archetypes[srcLoc.ArchetypeIndex];
    Archetype &dstArch = m_Archetypes[targetArchetypeIndex];

    size_t dstRow = dstArch.AddEntity(entityID);

    for (const auto &srcType : srcArch.GetTypeInfos())
    {
        if (dstArch.HasComponent(srcType.ID))
        {
            void *srcPtr = srcArch.GetComponentRaw(srcType.ID, srcLoc.Row);
            void *dstPtr = dstArch.GetComponentRaw(srcType.ID, dstRow);
            if (srcType.MoveConstructFn)
            {
                srcType.MoveConstructFn(dstPtr, srcPtr);
            }
        }
    }

    EntityID movedEntity = srcArch.RemoveEntitySwapLast(srcLoc.Row);
    if (movedEntity != NullEntity)
    {
        m_EntityLocations[movedEntity].Row = srcLoc.Row;
    }

    m_EntityLocations[entityID] = {targetArchetypeIndex, dstRow};
}

TETransform &Entity::GetTransform()
{
    static TETransform s_DefaultTransform;
    if (!m_Manager)
        return s_DefaultTransform;

    auto *tc = m_Manager->GetComponent<TransformComponent>(m_ID);
    if (tc)
        return tc->Transform;

    return s_DefaultTransform;
}

const TETransform &Entity::GetTransform() const
{
    static const TETransform s_DefaultTransform;
    if (!m_Manager)
        return s_DefaultTransform;

    auto *tc = m_Manager->GetComponent<TransformComponent>(m_ID);
    if (tc)
        return tc->Transform;

    return s_DefaultTransform;
}

TEArray<TScriptInstance> &Entity::GetScripts()
{
    static TEArray<TScriptInstance> s_Empty;
    if (!m_Manager)
        return s_Empty;

    auto *sc = m_Manager->GetComponent<ScriptComponent>(m_ID);
    if (sc)
        return sc->Scripts;

    return s_Empty;
}

const TEArray<TScriptInstance> &Entity::GetScripts() const
{
    static const TEArray<TScriptInstance> s_Empty;
    if (!m_Manager)
        return s_Empty;

    auto *sc = m_Manager->GetComponent<ScriptComponent>(m_ID);
    if (sc)
        return sc->Scripts;

    return s_Empty;
}

void TEBridgeRegisterEnum(const TEString &name, const TEArray<TEPair<TEString, int>> &values, bool isBitmask,
                          bool isPlugin)
{
    TEReflectedEnum reflected(name, isPlugin ? TETypeSource::Plugin : TETypeSource::Native);
    reflected.IsBitmask = isBitmask;
    for (size_t i = 0; i < values.Num(); ++i)
    {
        reflected.AddEntry(values[i].Key, static_cast<int64_t>(values[i].Value), values[i].Key);
    }
    TEReflectionRegistry::Get().RegisterEnum(reflected);
}

void TEBridgeRegisterComponent(const TEString &className, size_t sizeBytes, bool isPlugin)
{
    TEClass cls(className, "TComponent", sizeBytes, nullptr,
                isPlugin ? TETypeSource::Plugin : TETypeSource::Native);
    TEReflectionRegistry::Get().RegisterType(cls);
}
