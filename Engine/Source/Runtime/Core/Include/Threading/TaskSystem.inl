#pragma once


inline void TaskSystem::InitMainThread() {
    threadEnabled[TaskType::MAIN] = true;
}

inline void TaskSystem::InitRenderThread(void *nativeWindow) {
    threadEnabled[TaskType::RENDER] = true;
    if (nativeWindow)
    {
        RendererContext::SetNativeWindow(nativeWindow);
        s_RenderThread = CreateScope<RenderThread>(nativeWindow);
    }
}

inline void TaskSystem::ShutdownRenderThread() {
    if (s_RenderThread)
    {
        s_RenderThread->Shutdown();
        s_RenderThread.reset();
    }
}

inline void TaskSystem::SubmitRenderFrame(const std::function<void()>& renderJob) {
    if (s_RenderThread)
        s_RenderThread->SubmitFrame(renderJob);
    else
        renderJob();
}

inline void TaskSystem::SignalRenderDrawDataConsumed() {
    if (s_RenderThread)
        s_RenderThread->SignalDrawDataConsumed();
}

inline void TaskSystem::WaitRenderDrawDataConsumed() {
    if (s_RenderThread)
        s_RenderThread->WaitDrawDataConsumed();
}

inline void TaskSystem::WaitRenderFrame() {
    if (s_RenderThread)
        s_RenderThread->WaitFrame();
}

inline bool TaskSystem::IsRenderThreadRunning() {
    return s_RenderThread && s_RenderThread->IsRunning();
}

inline void TaskSystem::ExecuteOnRenderThreadBlocking(const std::function<void()> &task) {
    if (s_RenderThread)
        s_RenderThread->ExecuteBlocking(task);
    else if (task)
        task();
}

inline void TaskSystem::InitGameplayThread() {
    threadEnabled[TaskType::GAMEPLAY] = true;
    threadPools[TaskType::GAMEPLAY] = CreateScope<ThreadPool>(GetThreadCountForPercentage(3.0f));
}

inline void TaskSystem::InitAIThread() {
    threadEnabled[TaskType::AI] = true;
    threadPools[TaskType::AI] = CreateScope<ThreadPool>(GetThreadCountForPercentage(10.0f));
}

inline void TaskSystem::InitCalcThread() {
    threadEnabled[TaskType::CALC] = true;
    threadPools[TaskType::CALC] = CreateScope<ThreadPool>(GetThreadCountForPercentage(2.0f));
}

inline void TaskSystem::InitWidgetThread() {
    threadEnabled[TaskType::WIDGET] = true;
    s_WidgetThread = CreateScope<WidgetThread>();
}

inline void TaskSystem::ShutdownWidgetThread() {
    if (s_WidgetThread)
    {
        s_WidgetThread->Shutdown();
        s_WidgetThread.reset();
    }
}

inline void TaskSystem::SubmitWidgetFrame(const std::function<void()>& widgetJob) {
    if (s_WidgetThread)
        s_WidgetThread->SubmitFrame(widgetJob);
    else
        widgetJob();
}

inline void TaskSystem::WaitWidgetFrame() {
    if (s_WidgetThread)
        s_WidgetThread->WaitFrame();
}

inline void TaskSystem::SetThreadEnabled(TaskType type, bool enabled) {
    threadEnabled[type] = enabled;
}

inline void TaskSystem::RestartThread(TaskType type) {
    if (type == TaskType::MAIN) return;

    if (threadPools.Find(type) != nullptr)
        threadPools[type].reset();

    switch (type) {
        case TaskType::RENDER:
            break;
        case TaskType::GAMEPLAY:
            threadPools[type] = CreateScope<ThreadPool>(GetThreadCountForPercentage(3.0f));
            break;
        case TaskType::AI:
            threadPools[type] = CreateScope<ThreadPool>(GetThreadCountForPercentage(10.0f));
            break;
        case TaskType::CALC:
            threadPools[type] = CreateScope<ThreadPool>(GetThreadCountForPercentage(2.0f));
            break;
        case TaskType::WIDGET:
            threadPools[type] = CreateScope<ThreadPool>(GetThreadCountForPercentage(5.0f));
            break;
        case TaskType::AUDIO:
            InitAudioThread();
            break;
        case TaskType::PHYSICS:
            InitPhysicsThread();
            break;
        default:
            break;
    }

    threadEnabled[type] = true;
}

inline void TaskSystem::InitAudioThread() {
    threadEnabled[TaskType::AUDIO] = true;
    if (!s_AudioThread)
    {
        s_AudioThread = CreateScope<AudioThread>();
    }
}

inline void TaskSystem::ShutdownAudioThread() {
    if (s_AudioThread)
    {
        s_AudioThread->Shutdown();
        s_AudioThread.reset();
    }
}

inline void TaskSystem::ShutdownAllPools() {
    threadPools.Clear();
    threadEnabled.Clear();
}

inline void TaskSystem::SubmitAudioTask(const TEAction &audioJob) {
    if (s_AudioThread)
    {
        s_AudioThread->SubmitTask(audioJob);
    }
    else if (audioJob)
    {
        audioJob();
    }
}

inline void TaskSystem::InitPhysicsThread() {
    threadEnabled[TaskType::PHYSICS] = true;
    if (!s_PhysicsThread)
    {
        s_PhysicsThread = CreateScope<PhysicsThread>();
    }
}

inline void TaskSystem::ShutdownPhysicsThread() {
    if (s_PhysicsThread)
    {
        s_PhysicsThread->Shutdown();
        s_PhysicsThread.reset();
    }
}

inline bool TaskSystem::IsPhysicsThreadRunning() {
    return s_PhysicsThread && s_PhysicsThread->IsRunning();
}

inline void TaskSystem::SubmitPhysicsTask(const TEAction &physicsJob) {
    if (s_PhysicsThread)
    {
        s_PhysicsThread->SubmitTask(physicsJob);
    }
    else if (physicsJob)
    {
        physicsJob();
    }
}

inline void TaskSystem::ExecuteOnPhysicsThreadBlocking(const TEAction &physicsJob) {
    if (s_PhysicsThread)
    {
        s_PhysicsThread->ExecuteBlocking(physicsJob);
    }
    else if (physicsJob)
    {
        physicsJob();
    }
}

inline void TaskSystem::WaitPhysicsIdle() {
    if (s_PhysicsThread)
    {
        s_PhysicsThread->WaitIdle();
    }
}

inline void TaskSystem::Submit(TaskType type, const std::function<void()>& job) {
    auto *enabled = threadEnabled.Find(type);
    if (!enabled || !*enabled) return;

    if (type == TaskType::MAIN) {
        job();
        return;
    }

    if (type == TaskType::RENDER) {
        SubmitRenderFrame(job);
        return;
    }

    if (type == TaskType::AUDIO) {
        SubmitAudioTask(job);
        return;
    }

    if (type == TaskType::PHYSICS) {
        SubmitPhysicsTask(job);
        return;
    }

    auto *pool = threadPools.Find(type);
    if (pool && *pool)
        (*pool)->Enqueue(job);
}

