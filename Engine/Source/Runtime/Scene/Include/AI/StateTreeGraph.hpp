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
    TERef<IStateCondition> Condition = nullptr;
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
    TEArray<TERef<IStateTask>> EnterTasks;
    TEArray<TERef<IStateTask>> TickTasks;
    TEArray<TERef<IStateTask>> ExitTasks;
    TEArray<TERef<IStateCondition>> TransitionConditions;

    void AddEnterTask(TERef<IStateTask> task) { EnterTasks.Add(task); }
    void AddTickTask(TERef<IStateTask> task) { TickTasks.Add(task); }
    void AddExitTask(TERef<IStateTask> task) { ExitTasks.Add(task); }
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

    TERef<StateNode> GetInitialState() const;
    TERef<StateNode> FindStateByID(uint64_t id) const;
    TERef<StateNode> FindStateByName(const TEString &name) const;

    TERef<StateNode> CreateState(const TEString &name, const TEVector2 &pos);
    TERef<StateNode> CreateRootNode(const TEVector2 &pos);

    bool ConnectStates(uint64_t fromStateNodeId, uint64_t toStateNodeId, TERef<IStateCondition> condition = nullptr);

private:
    uint64_t m_NextID = 1;
};
