#include "PreRequisites.h"
#include "SubSceneComponent.hpp"
#include "Scene.hpp"
#include "SceneManager.hpp"
#include "SceneSerializer.hpp"
#include "EntityManager.hpp"
#include "TransformComponent.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

namespace
{
TEArray<TEString> &GetActiveInstantiationStack()
{
    static TEArray<TEString> s_Stack;
    return s_Stack;
}
} // namespace

void SubSceneComponent::OnAttach(EntityManager *em, EntityID ownerID)
{
    if (bAutoLoad && !ScenePath.IsEmpty() && !IsInstantiated())
    {
        Instantiate(em, ownerID);
    }
}

void SubSceneComponent::OnDetach(EntityManager *em, EntityID) { ClearInstance(em); }

void SubSceneComponent::OnPropertyChanged(EntityManager *em, EntityID ownerID, const TEString &propertyName)
{
    if (propertyName == "ScenePath" && bAutoLoad)
    {
        if (!ScenePath.IsEmpty())
            Reload(em, ownerID);
        else
            ClearInstance(em);
    }
}

bool SubSceneComponent::Instantiate(EntityManager *em, EntityID ownerID)
{
    if (ScenePath.IsEmpty())
        return false;

    if (!TEFileSystem::Exists(ScenePath))
    {
        TE_CORE_WARN("SubSceneComponent: Scene file not found: %s", ScenePath.c_str());
        return false;
    }

    auto &stack = GetActiveInstantiationStack();
    for (const auto &activePath : stack)
    {
        if (activePath == ScenePath)
        {
            TE_CORE_ERROR("SubSceneComponent: Cyclic sub-scene reference detected: %s", ScenePath.c_str());
            return false;
        }
    }

    TERef<Scene> activeScene = SceneManager::Get().GetActiveScene();
    if (!em || !activeScene)
        return false;

    ClearInstance(em);

    stack.Add(ScenePath);
    SceneSerializer serializer(activeScene);
    bool ok = serializer.DeserializeInto(ScenePath, ownerID, m_SpawnedRoots, m_AllSpawnedEntities);
    if (!stack.IsEmpty())
    {
        stack.RemoveAt(stack.Num() - 1);
    }

    if (!ok)
    {
        TE_CORE_ERROR("SubSceneComponent: Failed to instantiate sub-scene: %s", ScenePath.c_str());
        return false;
    }

    for (EntityID spawnedID : m_AllSpawnedEntities)
    {
        if (auto *tc = em->GetComponent<TransformComponent>(spawnedID))
        {
            tc->bIsSubSceneInstance = true;
        }
    }

    return true;
}

void SubSceneComponent::ClearInstance(EntityManager *em)
{
    if (!em)
    {
        m_SpawnedRoots.Clear();
        m_AllSpawnedEntities.Clear();
        return;
    }

    for (EntityID rootID : m_SpawnedRoots)
    {
        if (em->IsValid(rootID))
        {
            TETransformHierarchyUnlinkChild(*em, rootID);
        }
    }

    for (EntityID spawnedID : m_AllSpawnedEntities)
    {
        if (em->IsValid(spawnedID))
        {
            em->DestroyEntity(Entity(spawnedID, em));
        }
    }

    m_SpawnedRoots.Clear();
    m_AllSpawnedEntities.Clear();
}

bool SubSceneComponent::Reload(EntityManager *em, EntityID ownerID)
{
    ClearInstance(em);
    return Instantiate(em, ownerID);
}

static const bool s_SubSceneEditorActionsRegistered = []()
{
    auto &compReg = ComponentRegistry::Get();
    compReg.RegisterEditorAction<SubSceneComponent>(
        "SubSceneComponent", "Reload Sub-Scene",
        [](EntityManager *em, EntityID id, SubSceneComponent *ss) { ss->Reload(em, id); }, "",
        "Clear and re-instantiate this sub-scene");
    compReg.RegisterEditorAction<SubSceneComponent>(
        "SubSceneComponent", "Clear Instance",
        [](EntityManager *em, EntityID, SubSceneComponent *ss) { ss->ClearInstance(em); }, "",
        "Destroy all entities spawned by this sub-scene");
    return true;
}();
