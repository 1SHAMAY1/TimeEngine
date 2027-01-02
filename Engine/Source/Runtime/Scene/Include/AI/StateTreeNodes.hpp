#pragma once

#include "PreRequisites.h"
#include "Scene.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEString.hpp"

enum class StateTaskStatus : uint8_t
{
    Running = 0,
    Succeeded = 1,
    Failed = 2
};

/// Flat POD descriptor for any built-in, C++, or plugin StateTree task node.
/// Params live in a reflected TE_STRUCT so the Editor and serializers inspect
/// and configure every node automatically without touching engine code.
struct TE_API StateTreeTaskDesc
{
    TEString NodeId;
    TEString DisplayName;
    TEString Category = "General";
    TEString StructTypeName;

    TEFunction<TERef<void>()> CreateParamsFn;
    TEFunction<TERef<void>(const void *src)> CloneParamsFn;
    TEFunction<void(void *params, Entity agent)> EnterFn;
    TEFunction<StateTaskStatus(void *params, Entity agent, float dt)> TickFn;
    TEFunction<void(void *params, Entity agent)> ExitFn;
};

/// Flat POD descriptor for any built-in, C++, or plugin StateTree transition condition.
struct TE_API StateTreeConditionDesc
{
    TEString NodeId;
    TEString DisplayName;
    TEString Category = "General";
    TEString StructTypeName;

    TEFunction<TERef<void>()> CreateParamsFn;
    TEFunction<TERef<void>(const void *src)> CloneParamsFn;
    TEFunction<bool(const void *params, Entity agent)> EvaluateFn;
};

/// Value-semantic task node instance stored inside a StateNode (zero virtuals).
struct TE_API StateTreeTaskInstance
{
    TEString NodeId;
    TERef<void> Params;

    bool IsValid() const { return !NodeId.IsEmpty() && Params.IsValid(); }
    explicit operator bool() const { return IsValid(); }
    const TEString &GetTaskType() const { return NodeId; }

    template <typename T> T *GetParams() { return static_cast<T *>(Params.Get()); }
    template <typename T> const T *GetParams() const { return static_cast<const T *>(Params.Get()); }

    StateTreeTaskInstance Clone() const;
};

/// Value-semantic condition node instance stored on a StateTransition (zero virtuals).
struct TE_API StateTreeConditionInstance
{
    TEString NodeId;
    TERef<void> Params;

    bool IsValid() const { return !NodeId.IsEmpty() && Params.IsValid(); }
    explicit operator bool() const { return IsValid(); }
    const TEString &GetConditionType() const { return NodeId; }

    template <typename T> T *GetParams() { return static_cast<T *>(Params.Get()); }
    template <typename T> const T *GetParams() const { return static_cast<const T *>(Params.Get()); }

    StateTreeConditionInstance Clone() const;
};

/// Decentralized, plugin-safe registry & stateless dispatcher for StateTree tasks and conditions.
struct TE_API StateTreeNodeRegistry
{
    static void RegisterTask(const StateTreeTaskDesc &desc);
    static void UnregisterTask(const TEString &nodeId);
    static const StateTreeTaskDesc *FindTask(const TEString &nodeId);
    static const TEArray<StateTreeTaskDesc> &GetTasks();
    static TEArray<TEString> GetRegisteredTaskTypes();
    static StateTreeTaskInstance CreateTaskInstance(const TEString &nodeId);

    static void EnterTask(StateTreeTaskInstance &instance, Entity agent);
    static StateTaskStatus TickTask(StateTreeTaskInstance &instance, Entity agent, float dt);
    static void ExitTask(StateTreeTaskInstance &instance, Entity agent);

    static void RegisterCondition(const StateTreeConditionDesc &desc);
    static void UnregisterCondition(const TEString &nodeId);
    static const StateTreeConditionDesc *FindCondition(const TEString &nodeId);
    static const TEArray<StateTreeConditionDesc> &GetConditions();
    static TEArray<TEString> GetRegisteredConditionTypes();
    static StateTreeConditionInstance CreateConditionInstance(const TEString &nodeId);

    static bool EvaluateCondition(const StateTreeConditionInstance &instance, Entity agent);
};

/// Typed zero-boilerplate builder for C++ modules and plugins defining a StateTree task.
template <typename TParams>
inline StateTreeTaskDesc
MakeStateTreeTaskDesc(const TEString &nodeId, const TEString &displayName, const TEString &category,
                      const TEString &structTypeName, void (*enterFn)(TParams &, Entity),
                      StateTaskStatus (*tickFn)(TParams &, Entity, float), void (*exitFn)(TParams &, Entity))
{
    StateTreeTaskDesc desc;
    desc.NodeId = nodeId;
    desc.DisplayName = displayName;
    desc.Category = category;
    desc.StructTypeName = structTypeName;
    desc.CreateParamsFn = []() -> TERef<void> { return CreateRef<TParams>(); };
    desc.CloneParamsFn = [](const void *src) -> TERef<void>
    { return src ? CreateRef<TParams>(*static_cast<const TParams *>(src)) : CreateRef<TParams>(); };
    if (enterFn)
    {
        desc.EnterFn = [enterFn](void *params, Entity agent)
        {
            if (params)
                enterFn(*static_cast<TParams *>(params), agent);
        };
    }
    if (tickFn)
    {
        desc.TickFn = [tickFn](void *params, Entity agent, float dt) -> StateTaskStatus
        { return params ? tickFn(*static_cast<TParams *>(params), agent, dt) : StateTaskStatus::Failed; };
    }
    if (exitFn)
    {
        desc.ExitFn = [exitFn](void *params, Entity agent)
        {
            if (params)
                exitFn(*static_cast<TParams *>(params), agent);
        };
    }
    return desc;
}

/// Typed zero-boilerplate builder for C++ modules and plugins defining a StateTree condition.
template <typename TParams>
inline StateTreeConditionDesc MakeStateTreeConditionDesc(const TEString &nodeId, const TEString &displayName,
                                                         const TEString &category, const TEString &structTypeName,
                                                         bool (*evaluateFn)(const TParams &, Entity))
{
    StateTreeConditionDesc desc;
    desc.NodeId = nodeId;
    desc.DisplayName = displayName;
    desc.Category = category;
    desc.StructTypeName = structTypeName;
    desc.CreateParamsFn = []() -> TERef<void> { return CreateRef<TParams>(); };
    desc.CloneParamsFn = [](const void *src) -> TERef<void>
    { return src ? CreateRef<TParams>(*static_cast<const TParams *>(src)) : CreateRef<TParams>(); };
    if (evaluateFn)
    {
        desc.EvaluateFn = [evaluateFn](const void *params, Entity agent) -> bool
        { return params ? evaluateFn(*static_cast<const TParams *>(params), agent) : false; };
    }
    return desc;
}

template <typename TParams>
inline StateTreeTaskInstance MakeStateTreeTaskInstance(const TEString &nodeId, const TParams &params = TParams{})
{
    StateTreeTaskInstance inst;
    inst.NodeId = nodeId;
    inst.Params = CreateRef<TParams>(params);
    return inst;
}

template <typename TParams>
inline StateTreeConditionInstance MakeStateTreeConditionInstance(const TEString &nodeId,
                                                                 const TParams &params = TParams{})
{
    StateTreeConditionInstance inst;
    inst.NodeId = nodeId;
    inst.Params = CreateRef<TParams>(params);
    return inst;
}

#define TE_REGISTER_STATETREE_TASK(UniqueTag, BuilderExpr)                                                             \
    inline static bool s_TEStateTreeTaskReg_##UniqueTag = []()                                                         \
    {                                                                                                                  \
        StateTreeNodeRegistry::RegisterTask(BuilderExpr);                                                              \
        return true;                                                                                                   \
    }();

#define TE_REGISTER_STATETREE_CONDITION(UniqueTag, BuilderExpr)                                                        \
    inline static bool s_TEStateTreeCondReg_##UniqueTag = []()                                                         \
    {                                                                                                                  \
        StateTreeNodeRegistry::RegisterCondition(BuilderExpr);                                                         \
        return true;                                                                                                   \
    }();
