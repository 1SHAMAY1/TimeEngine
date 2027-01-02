#pragma once
#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"
#include "EngineTypes/TEArray.hpp"

struct AnimEvaluationWorkItem
{
    uint32_t EntityID = 0;
    TERef<AnimationStateMachine2D> StateMachine;
    TERef<FlipBookAnimation> CurrentFlipBook;
    TEString CurrentState;
    float StateTime = 0.0f;
    float DeltaTime = 0.016f;
    bool FlipX = false;
    bool FlipY = false;
};

struct AnimEvaluationResult
{
    uint32_t EntityID = 0;
    TEString NextState;
    float NewStateTime = 0.0f;
    size_t CurrentFrameIndex = 0;
    TEVector4 CurrentUVRect = {0.0f, 0.0f, 1.0f, 1.0f};
    TEString TriggeredEvent;
    bool StateChanged = false;
};

class TE_API AnimationSubsystem
{
public:
    AnimationSubsystem();
    ~AnimationSubsystem();
    AnimationSubsystem(const AnimationSubsystem &) = delete;
    AnimationSubsystem &operator=(const AnimationSubsystem &) = delete;

    static AnimationSubsystem &Get();
    static void SetActiveInstance(AnimationSubsystem *instance);

    void Initialize();
    void Shutdown();

    // Main thread schedules evaluation snapshot
    void SubmitBatch(const TEArray<AnimEvaluationWorkItem> &workItems);

    // Main thread queries finished results
    bool FetchResults(TEArray<AnimEvaluationResult> &outResults);

    // Synchronous direct step fallback
    static AnimEvaluationResult EvaluateSingle(const AnimEvaluationWorkItem &item);

private:
    void WorkerLoop();

    TEThread m_WorkerThread;
    TEMutex m_WorkMutex;
    TEMutex m_ResultMutex;
    TEConditionVariable m_WorkCV;
    TEAtomic<bool> m_Running{false};

    TEArray<AnimEvaluationWorkItem> m_PendingWork;
    TEArray<AnimEvaluationResult> m_CompletedResults;
};
