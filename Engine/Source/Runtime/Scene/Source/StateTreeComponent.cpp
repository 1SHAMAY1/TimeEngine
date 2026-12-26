#include "PreRequisites.h"
#include "StateTreeComponent.hpp"
#include "AssetManager.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"

void StateTreeComponent::OnAttach(EntityManager *em, EntityID ownerID)
{
    if (StateTreeAssetHandle != 0)
    {
        if (auto *asset = AssetManager::GetAssetData<StateTreeAsset>(StateTreeAssetHandle))
        {
            if (asset->Graph)
            {
                Entity agent(ownerID, em);
                m_Evaluator.Initialize(asset->Graph, agent);
            }
        }
    }
}

void StateTreeComponent::SetStateTree(TERef<StateTreeGraph> graph)
{
    m_Evaluator.Initialize(graph, Entity());
}

void StateTreeComponent::Tick(float deltaTime, EntityManager *em, EntityID ownerID)
{
    if (!m_Evaluator.GetGraph() && StateTreeAssetHandle != 0)
    {
        if (auto *asset = AssetManager::GetAssetData<StateTreeAsset>(StateTreeAssetHandle))
        {
            if (asset->Graph)
            {
                Entity agent(ownerID, em);
                m_Evaluator.Initialize(asset->Graph, agent);
            }
        }
    }

    StateTreeEvaluator::SetActiveScriptEvaluator(&m_Evaluator);
    m_Evaluator.Tick(deltaTime);
    StateTreeEvaluator::SetActiveScriptEvaluator(nullptr);
}

const TEString &StateTreeComponent::GetActiveStateName() const
{
    static const TEString s_None = "None";
    if (m_Evaluator.GetGraph())
    {
        m_CachedActiveStateName = m_Evaluator.GetActiveStateName();
        return m_CachedActiveStateName;
    }
    return s_None;
}
