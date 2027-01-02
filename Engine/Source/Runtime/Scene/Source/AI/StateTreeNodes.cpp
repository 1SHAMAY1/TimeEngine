#include "PreRequisites.h"
#include "AI/StateTreeNodes.hpp"
#include "EngineTypes/TEMap.hpp"

struct StateTreeNodeRegistryStorage
{
    TEArray<StateTreeTaskDesc> Tasks;
    TEMap<TEString, size_t> TaskIndexById;

    TEArray<StateTreeConditionDesc> Conditions;
    TEMap<TEString, size_t> ConditionIndexById;

    void RebuildTaskIndex()
    {
        TaskIndexById.Clear();
        for (size_t i = 0; i < Tasks.Num(); ++i)
            TaskIndexById[Tasks[i].NodeId] = i;
    }

    void RebuildConditionIndex()
    {
        ConditionIndexById.Clear();
        for (size_t i = 0; i < Conditions.Num(); ++i)
            ConditionIndexById[Conditions[i].NodeId] = i;
    }
};

static StateTreeNodeRegistryStorage &GetStateTreeRegistryStorage()
{
    static StateTreeNodeRegistryStorage s_Storage;
    return s_Storage;
}

StateTreeTaskInstance StateTreeTaskInstance::Clone() const
{
    StateTreeTaskInstance copy;
    copy.NodeId = NodeId;
    if (const StateTreeTaskDesc *desc = StateTreeNodeRegistry::FindTask(NodeId))
    {
        if (desc->CloneParamsFn)
            copy.Params = desc->CloneParamsFn(Params.Get());
        else if (desc->CreateParamsFn)
            copy.Params = desc->CreateParamsFn();
    }
    return copy;
}

StateTreeConditionInstance StateTreeConditionInstance::Clone() const
{
    StateTreeConditionInstance copy;
    copy.NodeId = NodeId;
    if (const StateTreeConditionDesc *desc = StateTreeNodeRegistry::FindCondition(NodeId))
    {
        if (desc->CloneParamsFn)
            copy.Params = desc->CloneParamsFn(Params.Get());
        else if (desc->CreateParamsFn)
            copy.Params = desc->CreateParamsFn();
    }
    return copy;
}

void StateTreeNodeRegistry::RegisterTask(const StateTreeTaskDesc &desc)
{
    if (desc.NodeId.IsEmpty())
        return;
    auto &storage = GetStateTreeRegistryStorage();
    if (size_t *existingIdx = storage.TaskIndexById.Find(desc.NodeId))
    {
        storage.Tasks[*existingIdx] = desc;
        return;
    }
    storage.TaskIndexById[desc.NodeId] = storage.Tasks.Num();
    storage.Tasks.Add(desc);
}

void StateTreeNodeRegistry::UnregisterTask(const TEString &nodeId)
{
    auto &storage = GetStateTreeRegistryStorage();
    size_t *existingIdx = storage.TaskIndexById.Find(nodeId);
    if (!existingIdx)
        return;
    storage.Tasks.RemoveAt(*existingIdx);
    storage.RebuildTaskIndex();
}

const StateTreeTaskDesc *StateTreeNodeRegistry::FindTask(const TEString &nodeId)
{
    if (nodeId.IsEmpty())
        return nullptr;
    auto &storage = GetStateTreeRegistryStorage();
    size_t *existingIdx = storage.TaskIndexById.Find(nodeId);
    if (!existingIdx || *existingIdx >= storage.Tasks.Num())
        return nullptr;
    return &storage.Tasks[*existingIdx];
}

const TEArray<StateTreeTaskDesc> &StateTreeNodeRegistry::GetTasks() { return GetStateTreeRegistryStorage().Tasks; }

TEArray<TEString> StateTreeNodeRegistry::GetRegisteredTaskTypes()
{
    TEArray<TEString> out;
    const auto &tasks = GetStateTreeRegistryStorage().Tasks;
    for (size_t i = 0; i < tasks.Num(); ++i)
        out.Add(tasks[i].NodeId);
    return out;
}

StateTreeTaskInstance StateTreeNodeRegistry::CreateTaskInstance(const TEString &nodeId)
{
    StateTreeTaskInstance inst;
    const StateTreeTaskDesc *desc = FindTask(nodeId);
    if (!desc)
        return inst;
    inst.NodeId = desc->NodeId;
    if (desc->CreateParamsFn)
        inst.Params = desc->CreateParamsFn();
    return inst;
}

void StateTreeNodeRegistry::EnterTask(StateTreeTaskInstance &instance, Entity agent)
{
    if (!instance.IsValid())
        return;
    if (const StateTreeTaskDesc *desc = FindTask(instance.NodeId); desc && desc->EnterFn)
        desc->EnterFn(instance.Params.Get(), agent);
}

StateTaskStatus StateTreeNodeRegistry::TickTask(StateTreeTaskInstance &instance, Entity agent, float dt)
{
    if (!instance.IsValid())
        return StateTaskStatus::Failed;
    if (const StateTreeTaskDesc *desc = FindTask(instance.NodeId); desc && desc->TickFn)
        return desc->TickFn(instance.Params.Get(), agent, dt);
    return StateTaskStatus::Running;
}

void StateTreeNodeRegistry::ExitTask(StateTreeTaskInstance &instance, Entity agent)
{
    if (!instance.IsValid())
        return;
    if (const StateTreeTaskDesc *desc = FindTask(instance.NodeId); desc && desc->ExitFn)
        desc->ExitFn(instance.Params.Get(), agent);
}

void StateTreeNodeRegistry::RegisterCondition(const StateTreeConditionDesc &desc)
{
    if (desc.NodeId.IsEmpty())
        return;
    auto &storage = GetStateTreeRegistryStorage();
    if (size_t *existingIdx = storage.ConditionIndexById.Find(desc.NodeId))
    {
        storage.Conditions[*existingIdx] = desc;
        return;
    }
    storage.ConditionIndexById[desc.NodeId] = storage.Conditions.Num();
    storage.Conditions.Add(desc);
}

void StateTreeNodeRegistry::UnregisterCondition(const TEString &nodeId)
{
    auto &storage = GetStateTreeRegistryStorage();
    size_t *existingIdx = storage.ConditionIndexById.Find(nodeId);
    if (!existingIdx)
        return;
    storage.Conditions.RemoveAt(*existingIdx);
    storage.RebuildConditionIndex();
}

const StateTreeConditionDesc *StateTreeNodeRegistry::FindCondition(const TEString &nodeId)
{
    if (nodeId.IsEmpty())
        return nullptr;
    auto &storage = GetStateTreeRegistryStorage();
    size_t *existingIdx = storage.ConditionIndexById.Find(nodeId);
    if (!existingIdx || *existingIdx >= storage.Conditions.Num())
        return nullptr;
    return &storage.Conditions[*existingIdx];
}

const TEArray<StateTreeConditionDesc> &StateTreeNodeRegistry::GetConditions()
{
    return GetStateTreeRegistryStorage().Conditions;
}

TEArray<TEString> StateTreeNodeRegistry::GetRegisteredConditionTypes()
{
    TEArray<TEString> out;
    const auto &conds = GetStateTreeRegistryStorage().Conditions;
    for (size_t i = 0; i < conds.Num(); ++i)
        out.Add(conds[i].NodeId);
    return out;
}

StateTreeConditionInstance StateTreeNodeRegistry::CreateConditionInstance(const TEString &nodeId)
{
    StateTreeConditionInstance inst;
    const StateTreeConditionDesc *desc = FindCondition(nodeId);
    if (!desc)
        return inst;
    inst.NodeId = desc->NodeId;
    if (desc->CreateParamsFn)
        inst.Params = desc->CreateParamsFn();
    return inst;
}

bool StateTreeNodeRegistry::EvaluateCondition(const StateTreeConditionInstance &instance, Entity agent)
{
    if (!instance.IsValid())
        return true;
    if (const StateTreeConditionDesc *desc = FindCondition(instance.NodeId); desc && desc->EvaluateFn)
        return desc->EvaluateFn(instance.Params.Get(), agent);
    return false;
}
