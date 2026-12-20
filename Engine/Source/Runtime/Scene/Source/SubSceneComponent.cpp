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
}

void SubSceneComponent::OnAttach()
{
    if (bAutoLoad && !ScenePath.IsEmpty() && !IsInstantiated())
    {
        Instantiate();
    }
}

void SubSceneComponent::OnDetach()
{
    ClearInstance();
}

void SubSceneComponent::OnPropertyChanged(const TEString &propertyName)
{
    if (propertyName == "ScenePath" && bAutoLoad)
    {
        if (!ScenePath.IsEmpty())
            Reload();
        else
            ClearInstance();
    }
}

bool SubSceneComponent::Instantiate()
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

    Entity owner = GetOwnerEntity();
    EntityManager *em = owner.GetEntityManager();
    TERef<Scene> activeScene = SceneManager::Get().GetActiveScene();
    if (!em || !activeScene)
        return false;

    ClearInstance();

    stack.Add(ScenePath);
    SceneSerializer serializer(activeScene);
    bool ok = serializer.DeserializeInto(ScenePath, owner.GetID(), m_SpawnedRoots, m_AllSpawnedEntities);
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

void SubSceneComponent::ClearInstance()
{
    Entity owner = GetOwnerEntity();
    EntityManager *em = owner.GetEntityManager();
    if (!em)
    {
        m_SpawnedRoots.Clear();
        m_AllSpawnedEntities.Clear();
        return;
    }

    if (auto *ownerTC = em->GetComponent<TransformComponent>(owner.GetID()))
    {
        for (EntityID rootID : m_SpawnedRoots)
        {
            for (size_t i = 0; i < ownerTC->Children.Num(); ++i)
            {
                if (ownerTC->Children[i] == rootID)
                {
                    ownerTC->Children.RemoveAt(i);
                    break;
                }
            }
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

bool SubSceneComponent::Reload()
{
    ClearInstance();
    return Instantiate();
}
