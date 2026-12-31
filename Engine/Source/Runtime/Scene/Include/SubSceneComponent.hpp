#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS(Component, DisplayName = "SubScene Component", Category = "Scene", IconKey = "Assets/Core/SceneIcon")
class TE_API SubSceneComponent
{
public:
    GENERATED_BODY(SubSceneComponent)

    TE_PROPERTY(DisplayName = "Scene Path")
    TEString ScenePath = "";
    TE_PROPERTY(DisplayName = "Auto Load")
    bool bAutoLoad = true;
    TE_PROPERTY(DisplayName = "Live Reload")
    bool bLiveReload = false;

    SubSceneComponent() = default;
    ~SubSceneComponent() = default;

    void OnAttach(EntityManager *em, EntityID ownerID);
    void OnDetach(EntityManager *em, EntityID ownerID);
    void OnPropertyChanged(EntityManager *em, EntityID ownerID, const TEString &propertyName);

    bool Instantiate(EntityManager *em, EntityID ownerID);
    void ClearInstance(EntityManager *em);
    bool Reload(EntityManager *em, EntityID ownerID);

    const TEArray<EntityID> &GetSpawnedRoots() const { return m_SpawnedRoots; }
    const TEArray<EntityID> &GetAllSpawnedEntities() const { return m_AllSpawnedEntities; }
    bool IsInstantiated() const { return !m_AllSpawnedEntities.IsEmpty(); }

private:
    TEArray<EntityID> m_SpawnedRoots;
    TEArray<EntityID> m_AllSpawnedEntities;
};

