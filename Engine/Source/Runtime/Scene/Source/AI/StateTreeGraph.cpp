#include "PreRequisites.h"
#include "AI/StateTreeGraph.hpp"

StateTreeGraph::StateTreeGraph(const TEString &name) : Name(name) {}

void StateTreeGraph::Clear()
{
    States.Clear();
    Transitions.Clear();
    InitialStateNodeID = 0;
    m_NextID = 1;
}

TERef<StateTreeGraph> StateTreeGraph::Clone() const
{
    auto copy = CreateRef<StateTreeGraph>(Name);
    copy->InitialStateNodeID = InitialStateNodeID;
    copy->m_NextID = m_NextID;

    for (const auto &state : States)
    {
        if (!state)
            continue;
        auto cloned = CreateRef<StateNode>();
        cloned->ID = state->ID;
        cloned->StateName = state->StateName;
        cloned->Position = state->Position;
        cloned->ParentStateID = state->ParentStateID;
        for (const auto &t : state->EnterTasks)
            cloned->EnterTasks.Add(t.Clone());
        for (const auto &t : state->TickTasks)
            cloned->TickTasks.Add(t.Clone());
        for (const auto &t : state->ExitTasks)
            cloned->ExitTasks.Add(t.Clone());
        for (const auto &c : state->TransitionConditions)
            cloned->TransitionConditions.Add(c.Clone());
        copy->States.Add(cloned);
    }

    for (const auto &tr : Transitions)
    {
        StateTransition clonedTr;
        clonedTr.FromStateID = tr.FromStateID;
        clonedTr.ToStateID = tr.ToStateID;
        clonedTr.Condition = tr.Condition.Clone();
        copy->Transitions.Add(TEMove(clonedTr));
    }

    return copy;
}

TERef<StateNode> StateTreeGraph::GetInitialState() const { return FindStateByID(InitialStateNodeID); }

TERef<StateNode> StateTreeGraph::FindStateByID(uint64_t id) const
{
    for (const auto &state : States)
    {
        if (state && state->ID == id)
            return state;
    }
    return nullptr;
}

TERef<StateNode> StateTreeGraph::FindStateByName(const TEString &name) const
{
    for (const auto &state : States)
    {
        if (state && state->StateName == name)
            return state;
    }
    return nullptr;
}

TERef<StateNode> StateTreeGraph::CreateState(const TEString &name, const TEVector2 &pos)
{
    auto node = CreateRef<StateNode>();
    node->ID = m_NextID++;
    node->StateName = name;
    node->Position = pos;
    States.Add(node);
    return node;
}

TERef<StateNode> StateTreeGraph::CreateRootNode(const TEVector2 &pos)
{
    auto root = CreateState("Root", pos);
    if (InitialStateNodeID == 0)
        InitialStateNodeID = root->ID;
    return root;
}

bool StateTreeGraph::ConnectStates(uint64_t fromStateNodeId, uint64_t toStateNodeId,
                                   StateTreeConditionInstance condition)
{
    if (!FindStateByID(fromStateNodeId) || !FindStateByID(toStateNodeId))
        return false;

    StateTransition transition;
    transition.FromStateID = fromStateNodeId;
    transition.ToStateID = toStateNodeId;
    transition.Condition = condition;
    Transitions.Add(transition);

    if (auto from = FindStateByID(fromStateNodeId))
    {
        if (condition.IsValid())
            from->TransitionConditions.Add(condition);
    }
    return true;
}
