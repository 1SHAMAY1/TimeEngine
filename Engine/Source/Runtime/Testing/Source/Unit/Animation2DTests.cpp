#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"
#include "AnimationSubsystem.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

TE_TEST_CASE(Animation2DSystem, FlipBook_CreationAndFrameEvaluation)
{
    auto flipBook = CreateRef<FlipBookAnimation>("HeroRun");
    flipBook->SetFramesPerSecond(10.0f);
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
    auto sm = CreateRef<AnimationStateMachine2D>("PlayerAnimGraph");
    sm->SetEntryState("Idle");
    TE_CHECK(sm != nullptr);
    TE_CHECK_EQ(sm->GetEntryState(), "Idle");

    auto idleAnim = CreateRef<FlipBookAnimation>("Idle");
    idleAnim->SetFramesPerSecond(10.0f);
    auto runAnim = CreateRef<FlipBookAnimation>("Run");
    runAnim->SetFramesPerSecond(12.0f);

    AnimStateNode idleState;
    idleState.Name = "Idle";
    sm->AddState(idleState);
    sm->SetStateFlipBook("Idle", idleAnim);

    AnimStateNode runState;
    runState.Name = "Run";
    sm->AddState(runState);
    sm->SetStateFlipBook("Run", runAnim);

    // Add Transition: Idle -> Run when Speed > 0.1
    {
        AnimStateTransition t;
        t.SourceState = "Idle";
        t.TargetState = "Run";
        AnimTransitionCondition c;
        c.ParameterName = "Speed";
        c.Op = AnimTransitionConditionOp::Greater;
        c.ThresholdFloat = 0.1f;
        t.Conditions.Add(c);
        sm->AddTransition(t);
    }

    // Add Transition: Run -> Idle when Speed <= 0.1
    {
        AnimStateTransition t;
        t.SourceState = "Run";
        t.TargetState = "Idle";
        AnimTransitionCondition c;
        c.ParameterName = "Speed";
        c.Op = AnimTransitionConditionOp::LessEqual;
        c.ThresholdFloat = 0.1f;
        t.Conditions.Add(c);
        sm->AddTransition(t);
    }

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
    auto sm = CreateRef<AnimationStateMachine2D>("CombatGraph");
    sm->SetEntryState("Idle");
    auto idleAnim = CreateRef<FlipBookAnimation>("Idle");
    idleAnim->SetFramesPerSecond(10.0f);
    auto attackAnim = CreateRef<FlipBookAnimation>("Attack");
    attackAnim->SetFramesPerSecond(15.0f);

    AnimStateNode idleState;
    idleState.Name = "Idle";
    sm->AddState(idleState);
    sm->SetStateFlipBook("Idle", idleAnim);

    AnimStateNode attackState;
    attackState.Name = "Attack";
    sm->AddState(attackState);
    sm->SetStateFlipBook("Attack", attackAnim);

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

    auto sm = CreateRef<AnimationStateMachine2D>("ThreadedGraph");
    sm->SetEntryState("Idle");
    auto idleAnim = CreateRef<FlipBookAnimation>("Idle");
    idleAnim->SetFramesPerSecond(10.0f);
    FlipBookFrame f0;
    f0.Duration = 0.1f;
    idleAnim->AddFrame(f0);
    AnimStateNode idleState;
    idleState.Name = "Idle";
    sm->AddState(idleState);
    sm->SetStateFlipBook("Idle", idleAnim);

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

TE_TEST_CASE(Animation2DSystem, FlipBook_PingPongPlaybackAndOnceClamp)
{
    auto fb = CreateRef<FlipBookAnimation>("PingPongTest");
    for (int i = 0; i < 3; ++i)
    {
        FlipBookFrame f;
        f.Duration = 0.1f;
        fb->AddFrame(f);
    }

    // Looping wraps back to frame 0 after totalDur (0.3s)
    fb->SetLoopMode(FlipBookLoopMode::Looping);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.05f), 0);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.15f), 1);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.25f), 2);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.35f), 0);

    // Once clamps to final frame
    fb->SetLoopMode(FlipBookLoopMode::Once);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.05f), 0);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.25f), 2);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(1.50f), 2);

    // PingPong plays forward (0->1->2) then reverse (2->1->0)
    fb->SetLoopMode(FlipBookLoopMode::PingPong);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.05f), 0);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.15f), 1);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.25f), 2);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.35f), 2);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.45f), 1);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.55f), 0);
    TE_CHECK_EQ(fb->GetFrameIndexAtTime(0.65f), 0);
}

TE_TEST_CASE(Animation2DSystem, FlipBook_SaveLoadRoundTrip)
{
    TEString tempDir = "Artifacts/Intermediate/TempTest_FlipBookRoundTrip";
    if (TEFileSystem::Exists(tempDir))
        TEFileSystem::RemoveAll(tempDir);
    TEFileSystem::CreateDirectories(tempDir);

    TEString path = tempDir / "hero_attack.teflipbook";
    auto src = CreateRef<FlipBookAnimation>("HeroAttack");
    src->SetLoopMode(FlipBookLoopMode::PingPong);
    src->SetFramesPerSecond(18.0f);

    FlipBookFrame f0;
    f0.TexturePath = "Assets/Hero.tetexture";
    f0.Duration = 0.08f;
    f0.UVRect = TEVector4(0.0f, 0.0f, 0.5f, 1.0f);
    f0.EventTrigger = "Windup";
    src->AddFrame(f0);

    FlipBookFrame f1;
    f1.TexturePath = "Assets/Hero.tetexture";
    f1.Duration = 0.12f;
    f1.UVRect = TEVector4(0.5f, 0.0f, 1.0f, 1.0f);
    f1.EventTrigger = "HitboxOn";
    src->AddFrame(f1);

    TE_CHECK(src->SaveToFile(path));

    auto dst = CreateRef<FlipBookAnimation>();
    TE_CHECK(dst->LoadFromFile(path));
    TE_CHECK_EQ(dst->GetName(), "HeroAttack");
    TE_CHECK_EQ(static_cast<int>(dst->GetLoopMode()), static_cast<int>(FlipBookLoopMode::PingPong));
    TE_CHECK_EQ(dst->GetFramesPerSecond(), 18.0f);
    TE_CHECK_EQ(dst->GetFrameCount(), 2u);
    TE_CHECK_EQ(dst->GetFrame(0)->TexturePath, "Assets/Hero.tetexture");
    TE_CHECK_EQ(dst->GetFrame(0)->EventTrigger, "Windup");
    TE_CHECK_EQ(dst->GetFrame(1)->EventTrigger, "HitboxOn");
    TE_CHECK_EQ(dst->GetFrame(1)->UVRect.x, 0.5f);

    TEFileSystem::RemoveAll(tempDir);
}
