#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

class TE_API SubSceneComponent : public TComponent
{
public:
    GENERATED_BODY(SubSceneComponent)

    T_PROPERTY(TEString, ScenePath, "Scene Path", "")
    T_PROPERTY(bool, bAutoLoad, "Auto Load", true)
    T_PROPERTY(bool, bLiveReload, "Live Reload", false)

    SubSceneComponent() = default;
    virtual ~SubSceneComponent() override = default;

    virtual void OnAttach() override;
    virtual void OnDetach() override;

    bool Instantiate();
    void ClearInstance();
    bool Reload();

    const TEArray<EntityID> &GetSpawnedRoots() const { return m_SpawnedRoots; }
    const TEArray<EntityID> &GetAllSpawnedEntities() const { return m_AllSpawnedEntities; }
    bool IsInstantiated() const { return !m_AllSpawnedEntities.IsEmpty(); }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TEArray<EntityID> m_SpawnedRoots;
    TEArray<EntityID> m_AllSpawnedEntities;
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(SubSceneComponent, "SubScene Component")
T_REGISTER_PROPERTY(SubSceneComponent, TEString, ScenePath, "Scene Path")
T_REGISTER_PROPERTY(SubSceneComponent, bool, bAutoLoad, "Auto Load")
T_REGISTER_PROPERTY(SubSceneComponent, bool, bLiveReload, "Live Reload")
T_REGISTER_PRESET(SubSceneComponent, "Sub-Scene", "Scene",
                  [](EntityID id, EntityManager *em) { em->AddComponent<SubSceneComponent>(id); })
#endif
