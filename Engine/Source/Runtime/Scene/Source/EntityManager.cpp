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
    TEClass cls(className, "", sizeBytes, nullptr, isPlugin ? TETypeSource::Plugin : TETypeSource::Native);
    TEReflectionRegistry::Get().RegisterType(cls);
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

    if (cls->FindProperty(propName) != nullptr)
        return;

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

TEPropertyDrawerRegistry &TEPropertyDrawerRegistry::Get()
{
    static TEPropertyDrawerRegistry s_Instance;
    static bool s_BuiltinsRegistered = false;
    if (!s_BuiltinsRegistered)
    {
        s_BuiltinsRegistered = true;
        s_Instance.RegisterTypeDrawerByName("TEString", &TEPropertyDrawer<TEString>::Draw);
        s_Instance.RegisterTypeDrawerByName("bool", &TEPropertyDrawer<bool>::Draw);
        s_Instance.RegisterTypeDrawerByName("float", &TEPropertyDrawer<float32>::Draw);
        s_Instance.RegisterTypeDrawerByName("float32", &TEPropertyDrawer<float32>::Draw);
        s_Instance.RegisterTypeDrawerByName("int", &TEPropertyDrawer<int32>::Draw);
        s_Instance.RegisterTypeDrawerByName("int32", &TEPropertyDrawer<int32>::Draw);
        s_Instance.RegisterTypeDrawerByName("uint64", &TEPropertyDrawer<uint64>::Draw);
        s_Instance.RegisterTypeDrawerByName("TEVector2", &TEPropertyDrawer<TEVector2>::Draw);
        s_Instance.RegisterTypeDrawerByName("TEVector", &TEPropertyDrawer<TEVector>::Draw);
        s_Instance.RegisterTypeDrawerByName("TEVector4", &TEPropertyDrawer<TEVector4>::Draw);
        s_Instance.RegisterTypeDrawerByName("TEColor", &TEPropertyDrawer<TEColor>::Draw);
    }
    return s_Instance;
}

void TEPropertyDrawerRegistry::RegisterTypeDrawer(TETypeId typeId, TEPropertyDrawFn drawFn)
{
    if (typeId == TE_INVALID_TYPE_ID)
        return;
    if (typeId >= m_DrawersByTypeId.Num())
        m_DrawersByTypeId.Resize(typeId + 1);
    m_DrawersByTypeId[typeId] = TEMove(drawFn);
}

void TEPropertyDrawerRegistry::RegisterTypeDrawerByName(const TEString &typeName, TEPropertyDrawFn drawFn)
{
    if (typeName.IsEmpty())
        return;
    TETypeId id = TEReflectionRegistry::Get().InternTypeId(typeName);
    RegisterTypeDrawer(id, TEMove(drawFn));
}

void TEPropertyDrawerRegistry::RegisterKindDrawer(uint8_t typeKind, TEPropertyKindDrawFn drawFn)
{
    if (typeKind < 5)
        m_KindDrawers[typeKind] = TEMove(drawFn);
}

void TEPropertyDrawerRegistry::RegisterContainerDrawer(TEContainerKind containerKind, TEPropertyContainerDrawFn drawFn)
{
    uint8_t idx = static_cast<uint8_t>(containerKind);
    if (idx < 4)
        m_ContainerDrawers[idx] = TEMove(drawFn);
}

bool TEPropertyDrawerRegistry::DrawByTypeId(TETypeId typeId, void *addr, const TEString &displayName,
                                            TEContainerKind container, TETypeId keyTypeId) const
{
    if (container != TEContainerKind::Single)
    {
        uint8_t cIdx = static_cast<uint8_t>(container);
        if (cIdx < 4 && m_ContainerDrawers[cIdx])
            return m_ContainerDrawers[cIdx](keyTypeId, typeId, addr, displayName);
        return false;
    }

    if (typeId > 0 && typeId < m_DrawersByTypeId.Num() && m_DrawersByTypeId[typeId])
        return m_DrawersByTypeId[typeId](addr, displayName);

    const TETypeDescriptor *desc = TEReflectionRegistry::Get().FindDescriptor(typeId);
    if (desc)
    {
        uint8_t kIdx = static_cast<uint8_t>(desc->Kind);
        if (kIdx < 5 && m_KindDrawers[kIdx])
            return m_KindDrawers[kIdx](typeId, addr, displayName);
    }
    return false;
}

bool TEPropertyDrawerRegistry::DrawByTypeName(const TEString &typeName, void *addr, const TEString &displayName,
                                              TEContainerKind container) const
{
    if (typeName.IsEmpty())
        return false;
    TETypeId id = TEReflectionRegistry::Get().FindTypeId(typeName);
    if (id == TE_INVALID_TYPE_ID)
        return false;
    return DrawByTypeId(id, addr, displayName, container);
}

bool TEPropertyDrawerRegistry::HasTypeDrawer(TETypeId typeId) const
{
    return typeId > 0 && typeId < m_DrawersByTypeId.Num() && m_DrawersByTypeId[typeId] != nullptr;
}

void TEPropertyDrawerRegistry::Clear()
{
    m_DrawersByTypeId.Clear();
    for (int i = 0; i < 5; ++i)
        m_KindDrawers[i] = nullptr;
    for (int i = 0; i < 4; ++i)
        m_ContainerDrawers[i] = nullptr;
}
