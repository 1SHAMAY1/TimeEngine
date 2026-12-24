#include "PreRequisites.h"
#include "StateTreeComponent.hpp"
#include "AssetManager.hpp"
#include "EntityManager.hpp"
#include "Scene.hpp"

void StateTreeComponent::OnAttach()
{
    if (StateTreeAssetHandle != 0)
    {
        m_Asset = AssetManager::GetAsset<StateTreeAsset>(StateTreeAssetHandle);
        if (m_Asset && m_Asset->GetGraph())
        {
            Entity agent = GetOwnerEntity();
            m_Evaluator.Initialize(m_Asset->GetGraph(), agent);
        }
    }
}

void StateTreeComponent::SetStateTree(TERef<StateTreeGraph> graph)
{
    Entity agent = GetOwnerEntity();
    m_Evaluator.Initialize(graph, agent);
}

void StateTreeComponent::Tick(float deltaTime)
{
    if (!m_Evaluator.GetGraph() && StateTreeAssetHandle != 0)
    {
        m_Asset = AssetManager::GetAsset<StateTreeAsset>(StateTreeAssetHandle);
        if (m_Asset && m_Asset->GetGraph())
        {
            Entity agent = GetOwnerEntity();
            m_Evaluator.Initialize(m_Asset->GetGraph(), agent);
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
