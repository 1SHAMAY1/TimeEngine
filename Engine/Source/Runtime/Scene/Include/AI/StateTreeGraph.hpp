#pragma once

#include "AI/StateTreeConditions.hpp"
#include "AI/StateTreeTasks.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"

struct StateTransition
{
    uint64_t FromStateID = 0;
    uint64_t ToStateID = 0;
    StateTreeConditionInstance Condition;
};

class TE_API StateNode
{
public:
    StateNode() = default;
    ~StateNode() = default;

    uint64_t ID = 0;
    TEString StateName = "State";
    TEVector2 Position = {0.0f, 0.0f};
    uint64_t ParentStateID = 0;
    TEArray<StateTreeTaskInstance> EnterTasks;
    TEArray<StateTreeTaskInstance> TickTasks;
    TEArray<StateTreeTaskInstance> ExitTasks;
    TEArray<StateTreeConditionInstance> TransitionConditions;

    void AddEnterTask(StateTreeTaskInstance task) { EnterTasks.Add(TEMove(task)); }
    void AddTickTask(StateTreeTaskInstance task) { TickTasks.Add(TEMove(task)); }
    void AddExitTask(StateTreeTaskInstance task) { ExitTasks.Add(TEMove(task)); }
};

class TE_API StateTreeGraph
{
public:
    StateTreeGraph(const TEString &name = "Untitled State Tree");
    ~StateTreeGraph() = default;

    TEString Name;
    uint64_t InitialStateNodeID = 0;
    TEArray<TERef<StateNode>> States;
    TEArray<StateTransition> Transitions;

    void Clear();
    TERef<StateTreeGraph> Clone() const;

    TERef<StateNode> GetInitialState() const;
    TERef<StateNode> FindStateByID(uint64_t id) const;
    TERef<StateNode> FindStateByName(const TEString &name) const;

    TERef<StateNode> CreateState(const TEString &name, const TEVector2 &pos);
    TERef<StateNode> CreateRootNode(const TEVector2 &pos);

    bool ConnectStates(uint64_t fromStateNodeId, uint64_t toStateNodeId,
                       StateTreeConditionInstance condition = StateTreeConditionInstance{});

private:
    uint64_t m_NextID = 1;
};
