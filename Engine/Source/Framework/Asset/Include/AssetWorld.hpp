#pragma once

#include "PreRequisites.h"
#include "EntityManager.hpp"
#include "MathUtils.hpp"

using AssetTypeID = uint64;
inline constexpr AssetTypeID NullAssetTypeID = 0;

enum class EAssetLoadState : uint8
{
    Unloaded = 0,
    Loading,
    Loaded,
    Failed
};

struct TE_API AssetMetaComponent
{
    AssetHandle Handle = NullAssetHandle;
    AssetTypeID TypeID = NullAssetTypeID;
    TEString TypeName;
    TEString Name;
    TEString Path;
    EAssetLoadState LoadState = EAssetLoadState::Unloaded;
    bool Dirty = false;
    uint32 RefCount = 0;
};

struct TE_API AssetDependencyComponent
{
    TEArray<AssetHandle> Dependencies;
    TEArray<AssetHandle> Dependents;
};

#if !defined(TE_DIST)
struct TE_API EditorAssetMetaComponent
{
    TEString HoverDescription;
    TEString IconPath = "Resources/Editor/Icons/Assets/Core/FileIcon.png";
    TEVector2 IconSize = {64.0f, 64.0f};
    AssetHandle ThumbnailHandle = NullAssetHandle;
};
#endif

// Handle-backed payload component for assets stored in runtime pools (RHI / Audio / Scene / TScript)
// or shared asset data objects without any OOP Asset base class.
template <typename T> struct AssetPayloadRef
{
    TERef<T> Ref;
};

class TE_API AssetWorld
{
public:
    static AssetWorld &Get();

    AssetWorld() = default;
    ~AssetWorld() = default;

    void Clear();

    EntityID CreateAssetEntity(AssetHandle handle, AssetTypeID typeID, const TEString &typeName,
                               const TEString &name = "", const TEString &path = "");
    bool DestroyAssetEntity(AssetHandle handle);
    bool HasAssetEntity(AssetHandle handle) const;
    EntityID FindEntity(AssetHandle handle) const;
    AssetHandle FindHandle(EntityID entity) const;

    AssetMetaComponent *GetMeta(AssetHandle handle);
    const AssetMetaComponent *GetMeta(AssetHandle handle) const;

    AssetDependencyComponent *GetDependencies(AssetHandle handle);
    const AssetDependencyComponent *GetDependencies(AssetHandle handle) const;

#if !defined(TE_DIST)
    EditorAssetMetaComponent *GetEditorMeta(AssetHandle handle);
    const EditorAssetMetaComponent *GetEditorMeta(AssetHandle handle) const;
#endif

    void AddDependency(AssetHandle asset, AssetHandle dependency);
    void RemoveDependency(AssetHandle asset, AssetHandle dependency);
    void ClearDependencies(AssetHandle asset);

    template <typename T> T *AddData(AssetHandle handle)
    {
        EntityID entity = FindEntity(handle);
        if (entity == NullEntity)
            return nullptr;
        return m_ECS.AddComponent<T>(entity);
    }

    template <typename T> T *GetData(AssetHandle handle)
    {
        EntityID entity = FindEntity(handle);
        if (entity == NullEntity)
            return nullptr;
        return m_ECS.GetComponent<T>(entity);
    }

    template <typename T> const T *GetData(AssetHandle handle) const
    {
        EntityID entity = FindEntity(handle);
        if (entity == NullEntity)
            return nullptr;
        return m_ECS.GetComponent<T>(entity);
    }

    template <typename T> bool HasData(AssetHandle handle) const
    {
        EntityID entity = FindEntity(handle);
        if (entity == NullEntity)
            return false;
        return m_ECS.HasComponent<T>(entity);
    }

    template <typename T> void SetPayloadRef(AssetHandle handle, const TERef<T> &ref)
    {
        auto *slot = GetData<AssetPayloadRef<T>>(handle);
        if (!slot)
            slot = AddData<AssetPayloadRef<T>>(handle);
        if (slot)
            slot->Ref = ref;
    }

    template <typename T> TERef<T> GetPayloadRef(AssetHandle handle) const
    {
        const auto *slot = GetData<AssetPayloadRef<T>>(handle);
        return slot ? slot->Ref : nullptr;
    }

    void *GetDataRaw(AssetHandle handle, ComponentID componentID);
    const void *GetDataRaw(AssetHandle handle, ComponentID componentID) const;

    void GetAllHandles(TEArray<AssetHandle> &outHandles) const;
    size_t GetAssetCount() const { return m_HandleToEntity.size(); }

    EntityManager &GetECS() { return m_ECS; }
    const EntityManager &GetECS() const { return m_ECS; }

private:
    EntityManager m_ECS;
    TEMap<AssetHandle, EntityID> m_HandleToEntity;
    TEMap<EntityID, AssetHandle> m_EntityToHandle;
};
