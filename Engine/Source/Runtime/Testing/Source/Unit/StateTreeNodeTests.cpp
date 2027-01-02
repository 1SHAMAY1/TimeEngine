#include "PreRequisites.h"
#include "AI/StateTreeEvaluator.hpp"
#include "AI/StateTreeConditions.hpp"
#include "AI/StateTreeTasks.hpp"
#include "Reflection/TEReflection.hpp"
#include "Scene.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

struct CustomTestTaskParams
{
    int Increment = 2;
    int *Counter = nullptr;
    int EnterCount = 0;
    int ExitCount = 0;
};

struct CustomTestCondParams
{
    const bool *Gate = nullptr;
};

static void CustomTestTask_Enter(CustomTestTaskParams &p, Entity) { ++p.EnterCount; }

static StateTaskStatus CustomTestTask_Tick(CustomTestTaskParams &p, Entity, float)
{
    if (p.Counter)
        *p.Counter += p.Increment;
    return StateTaskStatus::Running;
}

static void CustomTestTask_Exit(CustomTestTaskParams &p, Entity) { ++p.ExitCount; }

static bool CustomTestCond_Evaluate(const CustomTestCondParams &p, Entity) { return p.Gate && *p.Gate; }

TE_TEST_CASE(StateTreeNodeSuite, StateTreeRegistry_BuiltInNodesAndReflection)
{
    const TEArray<TEString> taskTypes = GetRegisteredStateTaskTypes();
    TE_CHECK(taskTypes.Num() >= 9u);

    const char *expectedTasks[] = {"STMoveToPositionTask", "STMoveToEntityTask", "STPlayAnimationTask",
                                   "STWaitTask",           "STLookAtTask",       "STPlaySoundTask",
                                   "STExecuteTScriptTask", "STSetTagTask",       "STDebugLogTask"};
    for (const char *id : expectedTasks)
    {
        const StateTreeTaskDesc *desc = StateTreeNodeRegistry::FindTask(id);
        TE_CHECK(desc != nullptr);
        if (desc)
        {
            TE_CHECK(!desc->DisplayName.IsEmpty());
            TE_CHECK(!desc->Category.IsEmpty());
            TE_CHECK(TEReflectionRegistry::Get().FindStruct(desc->StructTypeName) != nullptr);
        }
        StateTreeTaskInstance inst = CreateStateTaskByType(id);
        TE_CHECK(inst.IsValid());
        TE_CHECK_EQ(inst.GetTaskType(), TEString(id));
    }

    const TEArray<TEString> condTypes = GetRegisteredStateConditionTypes();
    TE_CHECK(condTypes.Num() >= 6u);

    const char *expectedConds[] = {"STDistanceCondition",       "STHealthCondition", "STHasTagCondition",
                                   "STHasLineOfSightCondition", "STTimerCondition",  "STTScriptCondition"};
    for (const char *id : expectedConds)
    {
        const StateTreeConditionDesc *desc = StateTreeNodeRegistry::FindCondition(id);
        TE_CHECK(desc != nullptr);
        if (desc)
        {
            TE_CHECK(!desc->DisplayName.IsEmpty());
            TE_CHECK(!desc->Category.IsEmpty());
            TE_CHECK(TEReflectionRegistry::Get().FindStruct(desc->StructTypeName) != nullptr);
        }
        StateTreeConditionInstance inst = CreateStateConditionByType(id);
        TE_CHECK(inst.IsValid());
        TE_CHECK_EQ(inst.GetConditionType(), TEString(id));
    }
}

TE_TEST_CASE(StateTreeNodeSuite, StateTreeRegistry_CustomDecentralizedLifecycle)
{
    const TEString customTaskId = "Test_CustomDecentralizedTask";
    const TEString customCondId = "Test_CustomDecentralizedCond";

    StateTreeNodeRegistry::RegisterTask(
        MakeStateTreeTaskDesc<CustomTestTaskParams>(customTaskId, "Custom Test Task", "Testing", "CustomTestTaskParams",
                                                    &CustomTestTask_Enter, &CustomTestTask_Tick, &CustomTestTask_Exit));
    StateTreeNodeRegistry::RegisterCondition(MakeStateTreeConditionDesc<CustomTestCondParams>(
        customCondId, "Custom Test Cond", "Testing", "CustomTestCondParams", &CustomTestCond_Evaluate));

    TE_CHECK(StateTreeNodeRegistry::FindTask(customTaskId) != nullptr);
    TE_CHECK(StateTreeNodeRegistry::FindCondition(customCondId) != nullptr);

    auto scene = CreateRef<Scene>("StateTreeTestScene");
    Entity agent = scene->CreateEntity("Agent");

    int counter = 0;
    bool gateOpen = false;

    auto graph = CreateRef<StateTreeGraph>("CustomGraph");
    auto root = graph->CreateRootNode({0.0f, 0.0f});
    auto active = graph->CreateState("Active", {200.0f, 0.0f});

    StateTreeTaskInstance taskInst = StateTreeNodeRegistry::CreateTaskInstance(customTaskId);
    TE_CHECK(taskInst.IsValid());
    auto *taskParams = taskInst.GetParams<CustomTestTaskParams>();
    TE_CHECK(taskParams != nullptr);
    taskParams->Counter = &counter;
    taskParams->Increment = 3;
    root->AddEnterTask(taskInst);
    root->AddTickTask(taskInst);
    root->AddExitTask(taskInst);

    StateTreeConditionInstance condInst = StateTreeNodeRegistry::CreateConditionInstance(customCondId);
    TE_CHECK(condInst.IsValid());
    condInst.GetParams<CustomTestCondParams>()->Gate = &gateOpen;
    graph->ConnectStates(root->ID, active->ID, condInst);

    StateTreeEvaluator eval;
    eval.Initialize(graph, agent);
    TE_CHECK(eval.IsInState("Root"));
    TE_CHECK_EQ(taskParams->EnterCount, 1);

    eval.Tick(0.1f);
    TE_CHECK(eval.IsInState("Root"));
    TE_CHECK_EQ(counter, 3);

    gateOpen = true;
    eval.Tick(0.1f);
    TE_CHECK(eval.IsInState("Active"));
    TE_CHECK_EQ(taskParams->ExitCount, 1);

    StateTreeNodeRegistry::UnregisterTask(customTaskId);
    StateTreeNodeRegistry::UnregisterCondition(customCondId);
    TE_CHECK(StateTreeNodeRegistry::FindTask(customTaskId) == nullptr);
    TE_CHECK(StateTreeNodeRegistry::FindCondition(customCondId) == nullptr);
}

TE_TEST_CASE(StateTreeNodeSuite, StateTreeGraph_DeepCloneIsolatesParams)
{
    auto graph = CreateRef<StateTreeGraph>("Original");
    auto root = graph->CreateRootNode({0.0f, 0.0f});
    StateTreeTaskInstance waitTask = StateTreeNodeRegistry::CreateTaskInstance("STWaitTask");
    TE_CHECK(waitTask.IsValid());
    waitTask.GetParams<STWaitTask>()->Duration = 2.5f;
    root->AddTickTask(waitTask);

    auto cloned = graph->Clone();
    TE_CHECK(cloned != nullptr);
    TE_CHECK_EQ(cloned->States.Num(), 1u);
    TE_CHECK_EQ(cloned->States[0]->TickTasks.Num(), 1u);

    auto *clonedWait = cloned->States[0]->TickTasks[0].GetParams<STWaitTask>();
    TE_CHECK(clonedWait != nullptr);
    TE_CHECK(clonedWait->Duration > 2.49f && clonedWait->Duration < 2.51f);

    clonedWait->Duration = 9.0f;
    TE_CHECK(waitTask.GetParams<STWaitTask>()->Duration > 2.49f && waitTask.GetParams<STWaitTask>()->Duration < 2.51f);
}
