#include "PreRequisites.h"
#include "AI/StateTreeEvaluator.hpp"
#include "Log.h"

StateTreeEvaluator::~StateTreeEvaluator() { Reset(); }

void StateTreeEvaluator::Reset()
{
    if (m_ActiveNode && m_Agent.IsValid())
    {
        for (auto &task : m_ActiveNode->ExitTasks)
        {
            if (task.IsValid())
                StateTreeNodeRegistry::ExitTask(task, m_Agent);
        }
    }

    m_ActiveNode = nullptr;
    m_ActiveNodeID = 0;
    m_StateTime = 0.0f;
    m_History.Clear();
}

void StateTreeEvaluator::Initialize(TERef<StateTreeGraph> graph, Entity agent)
{
    Reset();
    m_Graph = graph;
    m_Agent = agent;

    if (!m_Graph)
        return;

    auto initial = m_Graph->GetInitialState();
    if (initial)
    {
        TransitionTo(initial->ID);
    }
}

TEString StateTreeEvaluator::GetActiveStateName() const
{
    if (m_ActiveNode)
        return m_ActiveNode->StateName;
    return "None";
}

bool StateTreeEvaluator::IsInState(const TEString &name) const
{
    if (m_ActiveNode)
        return m_ActiveNode->StateName == name;
    return false;
}

void StateTreeEvaluator::TransitionTo(uint64_t targetNodeId)
{
    if (!m_Graph)
        return;

    auto targetNode = m_Graph->FindStateByID(targetNodeId);
    if (!targetNode)
        return;

    // Exit active state
    if (m_ActiveNode && m_Agent.IsValid())
    {
        for (auto &task : m_ActiveNode->ExitTasks)
        {
            if (task.IsValid())
                StateTreeNodeRegistry::ExitTask(task, m_Agent);
        }
    }

    m_ActiveNode = targetNode;
    m_ActiveNodeID = targetNodeId;
    m_StateTime = 0.0f;

    m_History.Add(m_ActiveNode->StateName);
    if (m_History.size() > 20)
    {
        m_History.RemoveAt(0);
    }

    TE_CORE_INFO("[StateTreeEvaluator] Entity {0} transitioned to state '{1}'", m_Agent.IsValid() ? m_Agent.GetID() : 0,
                 m_ActiveNode->StateName.c_str());

    // Enter new state
    if (m_ActiveNode && m_Agent.IsValid())
    {
        for (auto &task : m_ActiveNode->EnterTasks)
        {
            if (task.IsValid())
                StateTreeNodeRegistry::EnterTask(task, m_Agent);
        }
    }
}

void StateTreeEvaluator::Tick(float dt)
{
    if (!m_Graph || !m_Agent.IsValid() || !m_ActiveNode)
        return;

    m_StateTime += dt;

    // Evaluate outgoing transitions first
    EvaluateTransitions();

    // Tick active tasks
    TickActiveTasks(dt);
}

void StateTreeEvaluator::EvaluateTransitions()
{
    if (!m_ActiveNode || !m_Graph || !m_Agent.IsValid())
        return;

    for (size_t i = 0; i < m_Graph->Transitions.size(); ++i)
    {
        const auto &tr = m_Graph->Transitions[i];
        if (tr.FromStateID != m_ActiveNodeID)
            continue;

        bool canTransition = true;
        if (tr.Condition.IsValid())
        {
            canTransition = StateTreeNodeRegistry::EvaluateCondition(tr.Condition, m_Agent);
        }

        if (canTransition)
        {
            TransitionTo(tr.ToStateID);
            break;
        }
    }
}

void StateTreeEvaluator::TickActiveTasks(float dt)
{
    if (!m_ActiveNode || !m_Agent.IsValid())
        return;

    for (auto &task : m_ActiveNode->TickTasks)
    {
        if (task.IsValid())
        {
            StateTreeNodeRegistry::TickTask(task, m_Agent, dt);
        }
    }
}

static StateTreeEvaluator *s_ActiveScriptEvaluator = nullptr;

StateTreeEvaluator *StateTreeEvaluator::GetActiveScriptEvaluator() { return s_ActiveScriptEvaluator; }
void StateTreeEvaluator::SetActiveScriptEvaluator(StateTreeEvaluator *eval) { s_ActiveScriptEvaluator = eval; }

void StateTreeEvaluator::TransitionToByName(const TEString &stateName)
{
    if (!m_Graph)
        return;
    if (auto state = m_Graph->FindStateByName(stateName))
    {
        TransitionTo(state->ID);
    }
}

bool StateTreeEvaluator::GetBlackboardBool(const TEString &key, bool fallback) const
{
    auto *val = m_BlackboardBools.Find(key);
    return val ? *val : fallback;
}

float StateTreeEvaluator::GetBlackboardFloat(const TEString &key, float fallback) const
{
    auto *val = m_BlackboardFloats.Find(key);
    return val ? *val : fallback;
}

TEString StateTreeEvaluator::GetBlackboardString(const TEString &key, const TEString &fallback) const
{
    auto *val = m_BlackboardStrings.Find(key);
    return val ? *val : fallback;
}

// =========================================================================
// StateTree.* TScript Function Library
// =========================================================================
static void StateTree_TransitionTo(const TEString &stateName)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        eval->TransitionToByName(stateName);
}

static TEString StateTree_GetCurrentState()
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        return eval->GetActiveStateName();
    return "None";
}

static float StateTree_GetTimeInState()
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        return eval->GetTimeInState();
    return 0.0f;
}

static void StateTree_SetBool(const TEString &key, bool val)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        eval->SetBlackboardBool(key, val);
}

static bool StateTree_GetBool(const TEString &key, bool fallback)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        return eval->GetBlackboardBool(key, fallback);
    return fallback;
}

static void StateTree_SetFloat(const TEString &key, float val)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        eval->SetBlackboardFloat(key, val);
}

static float StateTree_GetFloat(const TEString &key, float fallback)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        return eval->GetBlackboardFloat(key, fallback);
    return fallback;
}

static void StateTree_SetString(const TEString &key, const TEString &val)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        eval->SetBlackboardString(key, val);
}

static TEString StateTree_GetString(const TEString &key, const TEString &fallback)
{
    if (auto *eval = StateTreeEvaluator::GetActiveScriptEvaluator())
        return eval->GetBlackboardString(key, fallback);
    return fallback;
}
