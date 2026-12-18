#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"
#include "AnimationSubsystem.hpp"
#include "AnimGraphFunctionLibrary.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(Animation2DSystem, FlipBook_CreationAndFrameEvaluation)
{
    auto flipBook = AnimGraphFunctionLibrary::CreateFlipBook("HeroRun", 10.0f);
    TE_CHECK(flipBook != nullptr);
    TE_CHECK_EQ(flipBook->GetName(), "HeroRun");

    FlipBookFrame f0;
    f0.TexturePath = "Textures/Hero_0.png";
    f0.Duration = 0.1f;
    f0.UVRect = {0.0f, 0.0f, 0.5f, 0.5f};
    flipBook->AddFrame(f0);

    FlipBookFrame f1;
    f1.TexturePath = "Textures/Hero_1.png";
    f1.Duration = 0.1f;
    f1.UVRect = {0.5f, 0.0f, 1.0f, 0.5f};
    f1.EventTrigger = "Footstep";
    flipBook->AddFrame(f1);

    TE_CHECK_EQ(flipBook->GetFrameCount(), 2u);
    TE_CHECK_EQ(flipBook->GetTotalDuration(), 0.2f);

    // Evaluate single frame via AnimationSubsystem
    AnimEvaluationWorkItem item;
    item.EntityID = 100;
    item.CurrentFlipBook = flipBook;
    item.StateTime = 0.05f;
    item.DeltaTime = 0.08f; // total 0.13s -> frame 1

    auto res = AnimationSubsystem::EvaluateSingle(item);
    TE_CHECK_EQ(res.EntityID, 100u);
    TE_CHECK_EQ(res.CurrentFrameIndex, 1u);
    TE_CHECK_EQ(res.TriggeredEvent, "Footstep");
}

TE_TEST_CASE(Animation2DSystem, StateMachine2D_TransitionSolving)
{
    auto sm = AnimGraphFunctionLibrary::CreateStateMachine2D("PlayerAnimGraph", "Idle");
    TE_CHECK(sm != nullptr);
    TE_CHECK_EQ(sm->GetEntryState(), "Idle");

    auto idleAnim = AnimGraphFunctionLibrary::CreateFlipBook("Idle", 10.0f);
    auto runAnim = AnimGraphFunctionLibrary::CreateFlipBook("Run", 12.0f);

    AnimGraphFunctionLibrary::AddState(sm, "Idle", idleAnim);
    AnimGraphFunctionLibrary::AddState(sm, "Run", runAnim);

    // Add Transition: Idle -> Run when Speed > 0.1
    AnimGraphFunctionLibrary::AddTransition(sm, "Idle", "Run", "Speed", static_cast<int>(AnimTransitionConditionOp::Greater), 0.1f);

    // Add Transition: Run -> Idle when Speed <= 0.1
    AnimGraphFunctionLibrary::AddTransition(sm, "Run", "Idle", "Speed", static_cast<int>(AnimTransitionConditionOp::LessEqual), 0.1f);

    // Initial evaluation with Speed = 0.0 -> Should stay Idle
    sm->SetFloat("Speed", 0.0f);
    TE_CHECK_EQ(sm->EvaluateNextState("Idle", 0.0f), "Idle");

    // Speed up -> Should transition to Run
    sm->SetFloat("Speed", 5.0f);
    TE_CHECK_EQ(sm->EvaluateNextState("Idle", 0.0f), "Run");

    // Slow down -> Should transition back to Idle
    sm->SetFloat("Speed", 0.0f);
    TE_CHECK_EQ(sm->EvaluateNextState("Run", 0.0f), "Idle");
}

TE_TEST_CASE(Animation2DSystem, StateMachine2D_TriggerHandling)
{
    auto sm = AnimGraphFunctionLibrary::CreateStateMachine2D("CombatGraph", "Idle");
    auto idleAnim = AnimGraphFunctionLibrary::CreateFlipBook("Idle", 10.0f);
    auto attackAnim = AnimGraphFunctionLibrary::CreateFlipBook("Attack", 15.0f);

    AnimGraphFunctionLibrary::AddState(sm, "Idle", idleAnim);
    AnimGraphFunctionLibrary::AddState(sm, "Attack", attackAnim);

    AnimStateTransition trans;
    trans.SourceState = "Idle";
    trans.TargetState = "Attack";
    AnimTransitionCondition cond;
    cond.ParameterName = "AttackTrigger";
    cond.Op = AnimTransitionConditionOp::TriggerSet;
    trans.Conditions.Add(cond);
    sm->AddTransition(trans);

    // No trigger set -> stays Idle
    TE_CHECK_EQ(sm->EvaluateNextState("Idle", 0.0f), "Idle");

    // Set Trigger -> transitions to Attack and auto-consumes trigger
    sm->SetTrigger("AttackTrigger");
    TE_CHECK_EQ(sm->EvaluateNextState("Idle", 0.0f), "Attack");
    // Second evaluation without re-triggering stays in current state
    TE_CHECK_EQ(sm->EvaluateNextState("Idle", 0.0f), "Idle");
}

TE_TEST_CASE(Animation2DSystem, AnimationSubsystem_ThreadedBatchEvaluation)
{
    auto &subsystem = AnimationSubsystem::Get();

    auto sm = AnimGraphFunctionLibrary::CreateStateMachine2D("ThreadedGraph", "Idle");
    auto idleAnim = AnimGraphFunctionLibrary::CreateFlipBook("Idle", 10.0f);
    FlipBookFrame f0;
    f0.Duration = 0.1f;
    idleAnim->AddFrame(f0);
    AnimGraphFunctionLibrary::AddState(sm, "Idle", idleAnim);

    TEArray<AnimEvaluationWorkItem> batch;
    for (uint32_t i = 1; i <= 5; ++i)
    {
        AnimEvaluationWorkItem item;
        item.EntityID = i;
        item.StateMachine = sm;
        item.CurrentFlipBook = idleAnim;
        item.CurrentState = "Idle";
        item.StateTime = 0.0f;
        item.DeltaTime = 0.016f;
        batch.Add(item);
    }

    subsystem.SubmitBatch(batch);

    // Give worker thread a moment to process
    TESleepForMilliseconds(50);

    TEArray<AnimEvaluationResult> results;
    bool hasResults = subsystem.FetchResults(results);
    TE_CHECK(hasResults);
    TE_CHECK_EQ(results.Size(), 5u);
    for (size_t i = 0; i < results.Size(); ++i)
    {
        TE_CHECK_EQ(results[i].NextState, "Idle");
    }
}
