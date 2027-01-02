#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"
#include "TScriptInstance.hpp"
#include "ECS/ComponentTypeID.hpp"
#include "ECS/ComponentMask.hpp"
#include "ECS/EntityHandle.hpp"
#include "ECS/Archetype.hpp"
#include "ECS/Query.hpp"
#include "ECS/ScriptComponent.hpp"

class TransformComponent;
class EntityManager;

// Entity wrapper with convenience methods
class TE_API Entity
{
public:
    Entity() : m_ID(0), m_Manager(nullptr) {}
    explicit Entity(EntityID id, EntityManager *mgr = nullptr) : m_ID(id), m_Manager(mgr) {}

    EntityID GetID() const { return m_ID; }
    bool IsValid() const;

    template <typename T, typename... Args> T *AddComponent(Args &&...args);
    template <typename T> T *GetComponent() const;
    template <typename T> bool HasComponent() const;
    template <typename T> TEArray<T *> GetComponents() const;
    template <typename T> void RemoveComponent();

    EntityManager *GetEntityManager() const { return m_Manager; }
    TETransform &GetTransform();
    const TETransform &GetTransform() const;
    TEArray<TScriptInstance> &GetScripts();
    const TEArray<TScriptInstance> &GetScripts() const;

    bool operator==(const Entity &other) const { return m_ID == other.m_ID; }
    bool operator!=(const Entity &other) const { return m_ID != other.m_ID; }
    operator EntityID() const { return m_ID; }

private:
    EntityID m_ID;
    EntityManager *m_Manager;
};

class TE_API EntityManager
{
public:
    EntityManager();
    ~EntityManager() = default;
    EntityManager(const EntityManager &) = delete;
    EntityManager &operator=(const EntityManager &) = delete;

    // Entity lifecycle
    Entity CreateEntity();
    Entity CreateEntityWithID(EntityID id);
    void DestroyEntity(Entity entity);
    [[nodiscard]] bool IsValid(EntityID id) const { return m_SlotTable.IsValid(id); }
    [[nodiscard]] size_t GetAliveCount() const { return m_SlotTable.GetAliveCount(); }

    template <typename Func> void ForEachAliveEntity(Func &&func) const
    {
        m_SlotTable.ForEachAlive(TEForward<Func>(func));
    }

    // Direct Archetype Instantiation (Fast-Path for Multi-Component Spawning)
    template <typename... Components> Entity CreateEntityWith();

    // Pure ECS Component Management
    template <typename Component, typename... Args> Component *AddComponent(EntityID entityID, Args &&...args);
    template <typename Component> Component *GetComponent(EntityID entityID) const;
    template <typename Component> bool HasComponent(EntityID entityID) const;
    template <typename Component> TEArray<Component *> GetComponents(EntityID entityID) const;
    template <typename Component> void RemoveComponent(EntityID entityID);

    // Non-allocating type-erased component access (used by Editor, Serializer, DynamicSchema, C-ABI plugins)
    void GetAllComponentIDs(EntityID entityID, TEArray<ComponentID> &outIDs) const;
    [[nodiscard]] void *GetComponentRaw(EntityID entityID, ComponentID compID);
    [[nodiscard]] const void *GetComponentRaw(EntityID entityID, ComponentID compID) const;
    void *AddComponentByID(EntityID entityID, ComponentID compID);
    void RemoveComponentByID(EntityID entityID, ComponentID compID);

    void RegisterComponentTypeInfo(const ComponentTypeInfo &info);
    [[nodiscard]] const ComponentTypeInfo *FindComponentTypeInfo(ComponentID compID) const;

    void RemoveAllComponents(EntityID entityID);
    template <typename Component> TEArray<Component *> GetAllComponents() const;

    // ECS Archetype Internals
    TEArray<Archetype> &GetArchetypes() { return m_Archetypes; }
    const TEArray<Archetype> &GetArchetypes() const { return m_Archetypes; }
    [[nodiscard]] uint64 GetArchetypeVersion() const { return m_ArchetypeVersion; }

    TEArray<Archetype *> GetArchetypesMatching(const ComponentMask &mask);

private:
    size_t GetOrCreateArchetype(const ComponentMask &mask, const TEArray<ComponentTypeInfo> &typeInfos);
    size_t ResolveAddArchetype(size_t srcArchIdx, ComponentID compID, const ComponentTypeInfo &info);
    size_t ResolveRemoveArchetype(size_t srcArchIdx, ComponentID compID);
    void MoveEntity(EntityID entityID, size_t targetArchetypeIndex, ComponentID skipConstructID = NullComponentID);

    EntitySlotTable m_SlotTable;
    TEArray<Archetype> m_Archetypes;
    TEMap<ComponentMask, size_t> m_MaskToArchetype;
    TEMap<ComponentID, ComponentTypeInfo> m_RegisteredTypeInfos;
    uint64 m_ArchetypeVersion = 1;
};

// --- Template Implementations ---

inline bool Entity::IsValid() const { return m_Manager && m_Manager->IsValid(m_ID); }

template <typename... Components> Entity EntityManager::CreateEntityWith()
{
    ComponentMask mask = MakeComponentMask<Components...>();
    TEArray<ComponentTypeInfo> typeInfos;
    if constexpr (sizeof...(Components) > 0)
    {
        ((m_RegisteredTypeInfos[ComponentTypeID::Get<Components>()] = ComponentTypeInfo::Create<Components>(),
          typeInfos.Add(m_RegisteredTypeInfos[ComponentTypeID::Get<Components>()])),
         ...);
    }

    size_t archIdx = GetOrCreateArchetype(mask, typeInfos);
    EntityID id = m_SlotTable.Allocate(static_cast<uint32>(archIdx), 0, 0);
    ChunkLocation loc = m_Archetypes[archIdx].AddEntity(id);
    m_SlotTable.UpdateLocation(id, static_cast<uint32>(archIdx), loc.ChunkIndex, loc.Row);

    return Entity(id, this);
}

template <typename T, typename... Args> T *Entity::AddComponent(Args &&...args)
{
    return m_Manager->AddComponent<T>(m_ID, TEForward<Args>(args)...);
}

template <typename T> T *Entity::GetComponent() const { return m_Manager->GetComponent<T>(m_ID); }

template <typename T> bool Entity::HasComponent() const { return m_Manager->HasComponent<T>(m_ID); }

template <typename T> TEArray<T *> Entity::GetComponents() const { return m_Manager->GetComponents<T>(m_ID); }

template <typename T> void Entity::RemoveComponent() { m_Manager->RemoveComponent<T>(m_ID); }

template <typename Component, typename... Args>
Component *EntityManager::AddComponent(EntityID entityID, Args &&...args)
{
    const EntitySlot *slotPtr = m_SlotTable.GetSlot(entityID);
    if (!slotPtr)
        return nullptr;

    const uint32 srcArchIdx = slotPtr->ArchetypeIndex;
    const uint32 srcChunkIdx = slotPtr->ChunkIndex;
    const uint32 srcRow = slotPtr->Row;
    const ComponentID compID = ComponentTypeID::Get<Component>();

    if (m_Archetypes[srcArchIdx].HasComponent(compID))
    {
        return m_Archetypes[srcArchIdx].GetComponent<Component>(srcChunkIdx, srcRow);
    }

    ComponentTypeInfo info = ComponentTypeInfo::Create<Component>();
    m_RegisteredTypeInfos[compID] = info;

    size_t targetArchIdx = ResolveAddArchetype(srcArchIdx, compID, info);
    // Skip default construction for compID so we perform a single placement-new below (no double-construction)
    MoveEntity(entityID, targetArchIdx, compID);

    const EntitySlot *newSlot = m_SlotTable.GetSlot(entityID);
    if (!newSlot)
        return nullptr;

    Component *comp = m_Archetypes[newSlot->ArchetypeIndex].GetComponent<Component>(newSlot->ChunkIndex, newSlot->Row);
    if (comp)
    {
        new (comp) Component(TEForward<Args>(args)...);
    }
    return comp;
}

template <typename Component> Component *EntityManager::GetComponent(EntityID entityID) const
{
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return nullptr;

    return const_cast<Archetype &>(m_Archetypes[slot->ArchetypeIndex])
        .GetComponent<Component>(slot->ChunkIndex, slot->Row);
}

template <typename Component> bool EntityManager::HasComponent(EntityID entityID) const
{
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return false;

    return m_Archetypes[slot->ArchetypeIndex].HasComponent(ComponentTypeID::Get<Component>());
}

template <typename Component> TEArray<Component *> EntityManager::GetComponents(EntityID entityID) const
{
    TEArray<Component *> results;
    Component *c = GetComponent<Component>(entityID);
    if (c)
        results.Add(c);
    return results;
}

template <typename Component> void EntityManager::RemoveComponent(EntityID entityID)
{
    RemoveComponentByID(entityID, ComponentTypeID::Get<Component>());
}

template <typename Component> inline TEArray<Component *> EntityManager::GetAllComponents() const
{
    TEArray<Component *> results;
    ComponentID id = ComponentTypeID::Get<Component>();
    for (size_t a = 0; a < m_Archetypes.Num(); ++a)
    {
        const Archetype &arch = m_Archetypes[a];
        if (!arch.HasComponent(id))
            continue;
        const size_t chunkCount = arch.GetChunkCount();
        for (size_t c = 0; c < chunkCount; ++c)
        {
            const ArchetypeChunk &chunk = arch.GetChunk(c);
            Component *col = const_cast<Archetype &>(arch).GetChunkColumnData<Component>(c);
            if (!col)
                continue;
            for (uint32 r = 0; r < chunk.Count; ++r)
            {
                results.Add(&col[r]);
            }
        }
    }
    return results;
}

// ComponentQuery implementation
template <typename... Components>
ComponentQuery<Components...>::ComponentQuery(EntityManager &manager)
    : m_Manager(manager), m_RequiredMask(MakeComponentMask<TERemoveConst_t<Components>...>())
{
}

template <typename... Components> void ComponentQuery<Components...>::RefreshCache()
{
    const uint64 currentVersion = m_Manager.GetArchetypeVersion();
    if (m_CachedVersion == currentVersion)
        return;

    const TEArray<Archetype> &allArchs = m_Manager.GetArchetypes();
    for (size_t i = m_LastScannedCount; i < allArchs.Num(); ++i)
    {
        const ComponentMask &archMask = allArchs[i].GetMask();
        if (archMask.ContainsAll(m_RequiredMask) && !archMask.Intersects(m_ExcludedMask))
        {
            m_CachedArchetypes.Add(i);
        }
    }
    m_LastScannedCount = allArchs.Num();
    m_CachedVersion = currentVersion;
}

template <typename... Components> TEArray<Archetype> &ComponentQuery<Components...>::GetAllArchetypes()
{
    return m_Manager.GetArchetypes();
}

template <> struct TEHash<Entity>
{
    size_t operator()(const Entity &entity) const noexcept { return TECast<size_t>(entity.GetID()); }
};
