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

void TEBridgeRegisterComponentProperty(const TEString &className, const TEString &propName,
                                       const TEString &displayName, const TEString &typeName, size_t sizeBytes,
                                       uint32_t flags, TEContainerKind container,
                                       TEFunction<bool(void *)> condition,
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
