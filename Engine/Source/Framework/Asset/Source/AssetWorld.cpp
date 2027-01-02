#include "PreRequisites.h"
#include "AssetWorld.hpp"

AssetWorld &AssetWorld::Get()
{
    static AssetWorld s_Instance;
    return s_Instance;
}

void AssetWorld::Clear()
{
    TEArray<EntityID> entities;
    entities.Reserve(m_EntityToHandle.size());
    for (const auto &kv : m_EntityToHandle)
    {
        entities.Add(kv.first);
    }
    m_HandleToEntity.clear();
    m_EntityToHandle.clear();
    for (size_t i = 0; i < entities.Num(); ++i)
    {
        m_ECS.DestroyEntity(Entity(entities[i], &m_ECS));
    }
}

EntityID AssetWorld::CreateAssetEntity(AssetHandle handle, AssetTypeID typeID, const TEString &typeName,
                                       const TEString &name, const TEString &path)
{
    if (handle == NullAssetHandle)
        return NullEntity;

    auto existing = m_HandleToEntity.find(handle);
    if (existing != m_HandleToEntity.end())
    {
        if (auto *meta = m_ECS.GetComponent<AssetMetaComponent>(existing->second))
        {
            meta->TypeID = typeID;
            meta->TypeName = typeName;
            if (!name.IsEmpty())
                meta->Name = name;
            if (!path.IsEmpty())
                meta->Path = path;
        }
        return existing->second;
    }

    EntityID entity = m_ECS.CreateEntity();
    m_HandleToEntity[handle] = entity;
    m_EntityToHandle[entity] = handle;

    auto *meta = m_ECS.AddComponent<AssetMetaComponent>(entity);
    if (meta)
    {
        meta->Handle = handle;
        meta->TypeID = typeID;
        meta->TypeName = typeName;
        meta->Name = name;
        meta->Path = path;
        meta->LoadState = EAssetLoadState::Unloaded;
        meta->Dirty = false;
        meta->RefCount = 0;
    }

    m_ECS.AddComponent<AssetDependencyComponent>(entity);
#if !defined(TE_DIST)
    m_ECS.AddComponent<EditorAssetMetaComponent>(entity);
#endif

    return entity;
}

bool AssetWorld::DestroyAssetEntity(AssetHandle handle)
{
    auto it = m_HandleToEntity.find(handle);
    if (it == m_HandleToEntity.end())
        return false;

    ClearDependencies(handle);
    EntityID entity = it->second;
    m_HandleToEntity.erase(it);
    m_EntityToHandle.erase(entity);
    m_ECS.DestroyEntity(Entity(entity, &m_ECS));
    return true;
}

bool AssetWorld::HasAssetEntity(AssetHandle handle) const
{
    return m_HandleToEntity.find(handle) != m_HandleToEntity.end();
}

EntityID AssetWorld::FindEntity(AssetHandle handle) const
{
    auto it = m_HandleToEntity.find(handle);
    return (it != m_HandleToEntity.end()) ? it->second : NullEntity;
}

AssetHandle AssetWorld::FindHandle(EntityID entity) const
{
    auto it = m_EntityToHandle.find(entity);
    return (it != m_EntityToHandle.end()) ? it->second : NullAssetHandle;
}

AssetMetaComponent *AssetWorld::GetMeta(AssetHandle handle)
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponent<AssetMetaComponent>(entity) : nullptr;
}

const AssetMetaComponent *AssetWorld::GetMeta(AssetHandle handle) const
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponent<AssetMetaComponent>(entity) : nullptr;
}

AssetDependencyComponent *AssetWorld::GetDependencies(AssetHandle handle)
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponent<AssetDependencyComponent>(entity) : nullptr;
}

const AssetDependencyComponent *AssetWorld::GetDependencies(AssetHandle handle) const
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponent<AssetDependencyComponent>(entity) : nullptr;
}

#if !defined(TE_DIST)
EditorAssetMetaComponent *AssetWorld::GetEditorMeta(AssetHandle handle)
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponent<EditorAssetMetaComponent>(entity) : nullptr;
}

const EditorAssetMetaComponent *AssetWorld::GetEditorMeta(AssetHandle handle) const
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponent<EditorAssetMetaComponent>(entity) : nullptr;
}
#endif

void AssetWorld::AddDependency(AssetHandle asset, AssetHandle dependency)
{
    if (asset == NullAssetHandle || dependency == NullAssetHandle || asset == dependency)
        return;

    if (auto *depComp = GetDependencies(asset))
    {
        bool found = false;
        for (size_t i = 0; i < depComp->Dependencies.Num(); ++i)
        {
            if (depComp->Dependencies[i] == dependency)
            {
                found = true;
                break;
            }
        }
        if (!found)
            depComp->Dependencies.Add(dependency);
    }

    if (auto *targetDep = GetDependencies(dependency))
    {
        bool found = false;
        for (size_t i = 0; i < targetDep->Dependents.Num(); ++i)
        {
            if (targetDep->Dependents[i] == asset)
            {
                found = true;
                break;
            }
        }
        if (!found)
            targetDep->Dependents.Add(asset);
    }
}

void AssetWorld::RemoveDependency(AssetHandle asset, AssetHandle dependency)
{
    if (auto *depComp = GetDependencies(asset))
    {
        for (size_t i = 0; i < depComp->Dependencies.Num(); ++i)
        {
            if (depComp->Dependencies[i] == dependency)
            {
                depComp->Dependencies.RemoveAt(i);
                break;
            }
        }
    }

    if (auto *targetDep = GetDependencies(dependency))
    {
        for (size_t i = 0; i < targetDep->Dependents.Num(); ++i)
        {
            if (targetDep->Dependents[i] == asset)
            {
                targetDep->Dependents.RemoveAt(i);
                break;
            }
        }
    }
}

void AssetWorld::ClearDependencies(AssetHandle asset)
{
    auto *depComp = GetDependencies(asset);
    if (!depComp)
        return;

    TEArray<AssetHandle> deps = depComp->Dependencies;
    depComp->Dependencies.Clear();
    for (size_t i = 0; i < deps.Num(); ++i)
    {
        if (auto *targetDep = GetDependencies(deps[i]))
        {
            for (size_t j = 0; j < targetDep->Dependents.Num(); ++j)
            {
                if (targetDep->Dependents[j] == asset)
                {
                    targetDep->Dependents.RemoveAt(j);
                    break;
                }
            }
        }
    }
}

void *AssetWorld::GetDataRaw(AssetHandle handle, ComponentID componentID)
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponentRaw(entity, componentID) : nullptr;
}

const void *AssetWorld::GetDataRaw(AssetHandle handle, ComponentID componentID) const
{
    EntityID entity = FindEntity(handle);
    return (entity != NullEntity) ? m_ECS.GetComponentRaw(entity, componentID) : nullptr;
}

void AssetWorld::GetAllHandles(TEArray<AssetHandle> &outHandles) const
{
    outHandles.Clear();
    outHandles.Reserve(m_HandleToEntity.size());
    for (const auto &kv : m_HandleToEntity)
    {
        outHandles.Add(kv.first);
    }
}
