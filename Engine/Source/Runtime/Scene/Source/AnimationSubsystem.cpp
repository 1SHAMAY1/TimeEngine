#include "PreRequisites.h"
#include "AnimationSubsystem.hpp"
#include "Log.h"

static AnimationSubsystem *s_ActiveAnimationSubsystem = nullptr;

AnimationSubsystem &AnimationSubsystem::Get()
{
    if (s_ActiveAnimationSubsystem)
        return *s_ActiveAnimationSubsystem;
    static AnimationSubsystem s_Instance;
    return s_Instance;
}

void AnimationSubsystem::SetActiveInstance(AnimationSubsystem *instance) { s_ActiveAnimationSubsystem = instance; }

AnimationSubsystem::AnimationSubsystem() = default;

AnimationSubsystem::~AnimationSubsystem() { Shutdown(); }

void AnimationSubsystem::Initialize()
{
    if (m_Running)
        return;

    m_Running = true;
    m_WorkerThread = TEThread(&AnimationSubsystem::WorkerLoop, this);
    TE_CORE_INFO("AnimationSubsystem: Dedicated Animation Evaluation Thread started.");
}

void AnimationSubsystem::Shutdown()
{
    if (!m_Running)
        return;

    m_Running = false;
    m_WorkCV.notify_all();
    if (m_WorkerThread.joinable())
    {
        m_WorkerThread.join();
    }
    TE_CORE_INFO("AnimationSubsystem: Dedicated Animation Evaluation Thread shut down.");
}

void AnimationSubsystem::SubmitBatch(const TEArray<AnimEvaluationWorkItem> &workItems)
{
    if (!m_Running)
        Initialize();
    TELockGuard<TEMutex> lock(m_WorkMutex);
    m_PendingWork = workItems;
    m_WorkCV.notify_one();
}

bool AnimationSubsystem::FetchResults(TEArray<AnimEvaluationResult> &outResults)
{
    TELockGuard<TEMutex> lock(m_ResultMutex);
    if (m_CompletedResults.IsEmpty())
        return false;

    outResults = TEMove(m_CompletedResults);
    m_CompletedResults.Clear();
    return true;
}

AnimEvaluationResult AnimationSubsystem::EvaluateSingle(const AnimEvaluationWorkItem &item)
{
    AnimEvaluationResult res;
    res.EntityID = item.EntityID;
    res.NextState = item.CurrentState;
    res.NewStateTime = item.StateTime + item.DeltaTime;
    res.StateChanged = false;

    // 1. Solve State Machine Transition if attached
    if (item.StateMachine)
    {
        float normTime = 0.0f;
        if (item.CurrentFlipBook && item.CurrentFlipBook->GetTotalDuration() > 0.0f)
        {
            normTime = item.StateTime / item.CurrentFlipBook->GetTotalDuration();
        }

        TEString nextState = item.StateMachine->EvaluateNextState(item.CurrentState, normTime);
        if (nextState != item.CurrentState)
        {
            res.NextState = nextState;
            res.NewStateTime = 0.0f;
            res.StateChanged = true;
        }
    }

    // 2. Solve FlipBook UV and Frame Timing
    TERef<FlipBookAnimation> activeFlipBook = item.CurrentFlipBook;
    if (res.StateChanged && item.StateMachine)
    {
        activeFlipBook = item.StateMachine->GetStateFlipBook(res.NextState);
    }

    if (activeFlipBook && activeFlipBook->GetFrameCount() > 0)
    {
        float totalDur = activeFlipBook->GetTotalDuration();
        float time = res.NewStateTime;

        if (activeFlipBook->GetLoopMode() == FlipBookLoopMode::Looping && totalDur > 0.0f)
        {
            time = Mod(time, totalDur);
        }

        float accum = 0.0f;
        for (size_t f = 0; f < activeFlipBook->GetFrameCount(); ++f)
        {
            const auto *frame = activeFlipBook->GetFrame(f);
            if (!frame)
                continue;

            accum += frame->Duration;
            if (time <= accum || f == activeFlipBook->GetFrameCount() - 1)
            {
                res.CurrentFrameIndex = f;
                res.CurrentUVRect = frame->UVRect;
                res.TriggeredEvent = frame->EventTrigger;
                break;
            }
        }
    }

    return res;
}

void AnimationSubsystem::WorkerLoop()
{
    while (m_Running)
    {
        TEArray<AnimEvaluationWorkItem> work;
        {
            TEUniqueLock<TEMutex> lock(m_WorkMutex);
            m_WorkCV.wait(lock, [this] { return !m_Running || !m_PendingWork.IsEmpty(); });
            if (!m_Running && m_PendingWork.IsEmpty())
                return;

            work = TEMove(m_PendingWork);
            m_PendingWork.Clear();
        }

        TEArray<AnimEvaluationResult> results;
        results.Reserve(work.Size());

        for (size_t i = 0; i < work.Size(); ++i)
        {
            results.Add(EvaluateSingle(work[i]));
        }

        {
            TELockGuard<TEMutex> lock(m_ResultMutex);
            m_CompletedResults = TEMove(results);
        }
    }
}
