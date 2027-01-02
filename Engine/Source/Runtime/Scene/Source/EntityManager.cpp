#include "PreRequisites.h"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "ECS/ScriptComponent.hpp"
#include "Reflection/TEReflection.hpp"

EntityManager::EntityManager()
{
    ComponentMask emptyMask;
    TEArray<ComponentTypeInfo> emptyTypes;
    m_Archetypes.Add(Archetype(emptyMask, emptyTypes));
    m_MaskToArchetype[emptyMask] = 0;
}

Entity EntityManager::CreateEntity()
{
    EntityID id = m_SlotTable.Allocate(0, 0, 0);
    ChunkLocation loc = m_Archetypes[0].AddEntity(id);
    m_SlotTable.UpdateLocation(id, 0, loc.ChunkIndex, loc.Row);
    return Entity(id, this);
}

Entity EntityManager::CreateEntityWithID(EntityID id)
{
    EntityID assigned = m_SlotTable.AllocateWithID(id, 0, 0, 0);
    ChunkLocation loc = m_Archetypes[0].AddEntity(assigned);
    m_SlotTable.UpdateLocation(assigned, 0, loc.ChunkIndex, loc.Row);
    return Entity(assigned, this);
}

void EntityManager::DestroyEntity(Entity entity)
{
    EntityID id = entity.GetID();
    const EntitySlot *slotPtr = m_SlotTable.GetSlot(id);
    if (!slotPtr)
        return;

    const uint32 archIdx = slotPtr->ArchetypeIndex;
    const uint32 chunkIdx = slotPtr->ChunkIndex;
    const uint32 row = slotPtr->Row;

    EntityID movedEntity = m_Archetypes[archIdx].RemoveEntitySwapLast(chunkIdx, row);
    if (movedEntity != NullEntity)
    {
        m_SlotTable.UpdateLocation(movedEntity, archIdx, chunkIdx, row);
    }

    m_SlotTable.Free(id);
}

void EntityManager::RemoveAllComponents(EntityID entityID)
{
    const EntitySlot *slotPtr = m_SlotTable.GetSlot(entityID);
    if (!slotPtr || slotPtr->ArchetypeIndex == 0)
        return;

    MoveEntity(entityID, 0);
}

void EntityManager::GetAllComponentIDs(EntityID entityID, TEArray<ComponentID> &outIDs) const
{
    outIDs.Clear();
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return;

    const auto &typeInfos = m_Archetypes[slot->ArchetypeIndex].GetTypeInfos();
    outIDs.Reserve(typeInfos.Num());
    for (size_t i = 0; i < typeInfos.Num(); ++i)
    {
        outIDs.Add(typeInfos[i].ID);
    }
}

void *EntityManager::GetComponentRaw(EntityID entityID, ComponentID compID)
{
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return nullptr;

    return m_Archetypes[slot->ArchetypeIndex].GetComponentRaw(compID, slot->ChunkIndex, slot->Row);
}

const void *EntityManager::GetComponentRaw(EntityID entityID, ComponentID compID) const
{
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return nullptr;

    return m_Archetypes[slot->ArchetypeIndex].GetComponentRaw(compID, slot->ChunkIndex, slot->Row);
}

void *EntityManager::AddComponentByID(EntityID entityID, ComponentID compID)
{
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return nullptr;

    const uint32 srcArchIdx = slot->ArchetypeIndex;
    if (m_Archetypes[srcArchIdx].HasComponent(compID))
    {
        return m_Archetypes[srcArchIdx].GetComponentRaw(compID, slot->ChunkIndex, slot->Row);
    }

    const ComponentTypeInfo *info = m_RegisteredTypeInfos.Find(compID);
    if (!info)
        return nullptr;

    size_t targetArchIdx = ResolveAddArchetype(srcArchIdx, compID, *info);
    MoveEntity(entityID, targetArchIdx);

    const EntitySlot *newSlot = m_SlotTable.GetSlot(entityID);
    if (!newSlot)
        return nullptr;
    return m_Archetypes[newSlot->ArchetypeIndex].GetComponentRaw(compID, newSlot->ChunkIndex, newSlot->Row);
}

void EntityManager::RemoveComponentByID(EntityID entityID, ComponentID compID)
{
    const EntitySlot *slot = m_SlotTable.GetSlot(entityID);
    if (!slot || slot->ArchetypeIndex >= m_Archetypes.Num())
        return;

    const uint32 srcArchIdx = slot->ArchetypeIndex;
    if (!m_Archetypes[srcArchIdx].HasComponent(compID))
        return;

    size_t targetArchIdx = ResolveRemoveArchetype(srcArchIdx, compID);
    MoveEntity(entityID, targetArchIdx);
}

void EntityManager::RegisterComponentTypeInfo(const ComponentTypeInfo &info)
{
    if (info.ID != NullComponentID)
        m_RegisteredTypeInfos[info.ID] = info;
}

const ComponentTypeInfo *EntityManager::FindComponentTypeInfo(ComponentID compID) const
{
    return m_RegisteredTypeInfos.Find(compID);
}

TEArray<Archetype *> EntityManager::GetArchetypesMatching(const ComponentMask &mask)
{
    TEArray<Archetype *> matches;
    for (auto &arch : m_Archetypes)
    {
        if (arch.GetMask().ContainsAll(mask))
        {
            matches.Add(&arch);
        }
    }
    return matches;
}

size_t EntityManager::GetOrCreateArchetype(const ComponentMask &mask, const TEArray<ComponentTypeInfo> &typeInfos)
{
    if (const size_t *found = m_MaskToArchetype.Find(mask))
    {
        return *found;
    }

    size_t newIdx = m_Archetypes.Num();
    m_Archetypes.Add(Archetype(mask, typeInfos));
    m_MaskToArchetype[mask] = newIdx;
    ++m_ArchetypeVersion;
    return newIdx;
}

size_t EntityManager::ResolveAddArchetype(size_t srcArchIdx, ComponentID compID, const ComponentTypeInfo &info)
{
    size_t edge = m_Archetypes[srcArchIdx].FindAddEdge(compID);
    if (edge != static_cast<size_t>(-1))
        return edge;

    ComponentMask newMask = m_Archetypes[srcArchIdx].GetMask();
    newMask.Set(compID);

    TEArray<ComponentTypeInfo> newTypes = m_Archetypes[srcArchIdx].GetTypeInfos();
    newTypes.Add(info);

    size_t targetIdx = GetOrCreateArchetype(newMask, newTypes);
    m_Archetypes[srcArchIdx].SetAddEdge(compID, targetIdx);
    m_Archetypes[targetIdx].SetRemoveEdge(compID, srcArchIdx);
    return targetIdx;
}

size_t EntityManager::ResolveRemoveArchetype(size_t srcArchIdx, ComponentID compID)
{
    size_t edge = m_Archetypes[srcArchIdx].FindRemoveEdge(compID);
    if (edge != static_cast<size_t>(-1))
        return edge;

    ComponentMask newMask = m_Archetypes[srcArchIdx].GetMask();
    newMask.Reset(compID);

    TEArray<ComponentTypeInfo> newTypes;
    const auto &srcTypes = m_Archetypes[srcArchIdx].GetTypeInfos();
    newTypes.Reserve(srcTypes.Num());
    for (size_t i = 0; i < srcTypes.Num(); ++i)
    {
        if (srcTypes[i].ID != compID)
            newTypes.Add(srcTypes[i]);
    }

    size_t targetIdx = GetOrCreateArchetype(newMask, newTypes);
    m_Archetypes[srcArchIdx].SetRemoveEdge(compID, targetIdx);
    m_Archetypes[targetIdx].SetAddEdge(compID, srcArchIdx);
    return targetIdx;
}

void EntityManager::MoveEntity(EntityID entityID, size_t targetArchetypeIndex, ComponentID skipConstructID)
{
    const EntitySlot *slotPtr = m_SlotTable.GetSlot(entityID);
    if (!slotPtr)
        return;

    const uint32 srcArchIdx = slotPtr->ArchetypeIndex;
    const uint32 srcChunkIdx = slotPtr->ChunkIndex;
    const uint32 srcRow = slotPtr->Row;

    if (srcArchIdx == targetArchetypeIndex)
        return;

    Archetype &srcArch = m_Archetypes[srcArchIdx];
    Archetype &dstArch = m_Archetypes[targetArchetypeIndex];

    ChunkLocation dstLoc = dstArch.AddEntityUninitialized(entityID);

    const auto &dstTypes = dstArch.GetTypeInfos();
    for (size_t i = 0; i < dstTypes.Num(); ++i)
    {
        const ComponentTypeInfo &dstType = dstTypes[i];
        void *dstPtr = dstArch.GetComponentRaw(dstType.ID, dstLoc.ChunkIndex, dstLoc.Row);

        if (srcArch.HasComponent(dstType.ID))
        {
            void *srcPtr = srcArch.GetComponentRaw(dstType.ID, srcChunkIdx, srcRow);
            dstType.MoveConstruct(dstPtr, srcPtr);
        }
        else if (dstType.ID != skipConstructID)
        {
            dstType.Construct(dstPtr);
        }
    }

    EntityID movedEntity = srcArch.RemoveEntitySwapLast(srcChunkIdx, srcRow);
    if (movedEntity != NullEntity)
    {
        m_SlotTable.UpdateLocation(movedEntity, srcArchIdx, srcChunkIdx, srcRow);
    }

    m_SlotTable.UpdateLocation(entityID, static_cast<uint32>(targetArchetypeIndex), dstLoc.ChunkIndex, dstLoc.Row);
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

bool TEBridgeGetEnumMetadata(const TEString &name, TEArray<TEPair<TEString, int>> &outValues, bool &outIsBitmask)
{
    const TEReflectedEnum *reflected = TEReflectionRegistry::Get().FindEnum(name);
    if (!reflected)
        return false;
    outIsBitmask = reflected->IsBitmask;
    outValues.Clear();
    for (size_t i = 0; i < reflected->Entries.Num(); ++i)
    {
        outValues.Add({reflected->Entries[i].Name, static_cast<int>(reflected->Entries[i].Value)});
    }
    return !outValues.IsEmpty();
}

void TEBridgeRegisterComponent(const TEString &className, size_t sizeBytes, bool isPlugin)
{
    auto &reg = TEReflectionRegistry::Get();
    if (reg.FindClass(className) != nullptr)
        return; // Preserve TEHT-generated TEClass with native member offsets, codecs, and UI metadata
    TEClass cls(className, "", sizeBytes, nullptr, isPlugin ? TETypeSource::Plugin : TETypeSource::Native);
    reg.RegisterType(cls);
}

void TEBridgeRegisterComponentProperty(const TEString &className, const TEString &propName, const TEString &displayName,
                                       const TEString &typeName, size_t sizeBytes, uint32_t flags,
                                       TEContainerKind container, TEFunction<bool(void *)> condition,
                                       TEFunction<bool(void *, const TEString &)> drawFn,
                                       TEFunction<void(void *, const void *)> onRepFn)
{
    auto &reg = TEReflectionRegistry::Get();
    TEClass *cls = reg.FindClassMutable(className);
    if (!cls)
        return;

    if (TEProperty *existing = cls->FindPropertyMutable(propName))
    {
        if (onRepFn && !existing->HasOnRep())
            existing->SetOnRepCallback(TEMove(onRepFn));
#if !defined(TE_SHIPPING)
        if (condition)
            existing->SetEditCondition(TEMove(condition));
        if (drawFn && !existing->HasDrawFunc())
            existing->SetDrawFunc(TEMove(drawFn));
#else
        (void)condition;
        (void)drawFn;
#endif
        return;
    }

    TEProperty prop(propName, typeName, 0, sizeBytes, nullptr, nullptr, container, "", flags, displayName);
    if (!typeName.IsEmpty())
        prop.SetTypeId(reg.InternTypeId(typeName));
    if (onRepFn)
        prop.SetNetCodecs(nullptr, nullptr, TEMove(onRepFn));
#if !defined(TE_SHIPPING)
    if (condition)
        prop.SetEditCondition(TEMove(condition));
    if (drawFn)
        prop.SetDrawFunc(TEMove(drawFn));
#else
    (void)condition;
    (void)drawFn;
#endif
    cls->AddProperty(prop);
}
