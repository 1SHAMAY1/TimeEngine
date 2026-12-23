#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

TE_CLASS(Component, DisplayName = "SubScene Component")
class TE_API SubSceneComponent : public TComponent
{
public:
    GENERATED_BODY(SubSceneComponent)

    TE_PROPERTY(TEString, ScenePath, "Scene Path", "")
    TE_PROPERTY(bool, bAutoLoad, "Auto Load", true)
    TE_PROPERTY(bool, bLiveReload, "Live Reload", false)

    SubSceneComponent() = default;
    virtual ~SubSceneComponent() override = default;

    virtual void OnAttach() override;
    virtual void OnDetach() override;
    virtual void OnPropertyChanged(const TEString &propertyName) override;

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
TE_REGISTER_PRESET(SubSceneComponent, "Sub-Scene", "Scene",
                   [](EntityID id, EntityManager *em) { em->AddComponent<SubSceneComponent>(id); })
#endif
