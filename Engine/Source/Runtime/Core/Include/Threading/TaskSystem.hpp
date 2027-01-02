#pragma once
#include "PreRequisites.h"
#include "Threading/ThreadPool.hpp"
#include "IWindow.hpp"
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "RenderCommand.hpp"
#include "RendererContext.hpp"

#ifdef TE_EDITOR
#include "TimeGUI.hpp"
#endif

inline size_t GetThreadCountForPercentage(float percentage)
{
    unsigned int total = std::thread::hardware_concurrency();
    if (total == 0)
        total = 4; // fallback
    size_t count = static_cast<size_t>((total * percentage) / 100.0f);
    return count > 0 ? count : 1;
}

class RenderThread
{
public:
    RenderThread(void *nativeWindow) : m_NativeWindow(nativeWindow), m_Running(true)
    {
        m_Thread = std::thread(&RenderThread::ThreadLoop, this);
    }

    ~RenderThread() { Shutdown(); }

    void Shutdown()
    {
        if (m_Running)
        {
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Running = false;
                m_DrawDataConsumed = true;
                m_FrameDone = true;
            }
            m_WorkCV.notify_all();
            m_DrawDataConsumedCV.notify_all();
            m_DoneCV.notify_all();
            if (m_Thread.joinable())
                m_Thread.join();
        }
    }

    bool IsRunning() const { return m_Running; }

    void SubmitFrame(const std::function<void()> &job)
    {
        {
            std::unique_lock<std::mutex> lock(m_Mutex);
            m_DoneCV.wait(lock, [this]() { return m_FrameDone || !m_Running; });
            if (!m_Running)
                return;
            m_Job = job;
            m_HasWork = true;
            m_FrameDone = false;
            m_DrawDataConsumed = false;
        }
        m_WorkCV.notify_one();
    }

    void SignalDrawDataConsumed()
    {
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_DrawDataConsumed = true;
        }
        m_DrawDataConsumedCV.notify_one();
    }

    void WaitDrawDataConsumed()
    {
        std::unique_lock<std::mutex> lock(m_Mutex);
        m_DrawDataConsumedCV.wait(lock, [this]() { return m_DrawDataConsumed || m_FrameDone || !m_Running; });
    }

    void WaitFrame()
    {
        std::unique_lock<std::mutex> lock(m_Mutex);
        m_DoneCV.wait(lock, [this]() { return m_FrameDone || !m_Running; });
    }

    void ExecuteBlocking(const std::function<void()> &task)
    {
        if (!task)
            return;

        if (!m_Running || std::this_thread::get_id() == m_Thread.get_id())
        {
            task();
            return;
        }

        bool completed = false;
        std::mutex taskMutex;
        std::condition_variable taskCV;

        {
            std::unique_lock<std::mutex> lock(m_Mutex);
            m_PendingTasks.Add(
                [&task, &completed, &taskMutex, &taskCV]()
                {
                    task();
                    {
                        std::lock_guard<std::mutex> lk(taskMutex);
                        completed = true;
                    }
                    taskCV.notify_one();
                });
        }
        m_WorkCV.notify_one();

        std::unique_lock<std::mutex> lk(taskMutex);
        taskCV.wait(lk, [&completed]() { return completed; });
    }

private:
    void ThreadLoop()
    {
        GraphicsAPI activeContextAPI = GraphicsAPI::None;

        auto updateContext = [this, &activeContextAPI](GraphicsAPI targetAPI)
        {
            if (activeContextAPI == targetAPI)
                return;

            if (activeContextAPI == GraphicsAPI::OpenGL || activeContextAPI == GraphicsAPI::OpenGLES)
            {
#if defined(TE_SUPPORT_OPENGL) || defined(TE_SUPPORT_OPENGLES)
                IWindow::MakeContextCurrent(nullptr);
#endif
            }

            activeContextAPI = targetAPI;
            if (activeContextAPI == GraphicsAPI::OpenGL || activeContextAPI == GraphicsAPI::OpenGLES)
            {
#if defined(TE_SUPPORT_OPENGL) || defined(TE_SUPPORT_OPENGLES)
                if (m_NativeWindow)
                {
                    IWindow::MakeContextCurrent(m_NativeWindow);
                    void *proc = IWindow::GetProcAddressFunction();
                    if (proc)
                        RenderCommand::LoadLoader((void *(*)(const char *))proc);
                }
#endif
            }
        };

        updateContext(RendererContext::GetAPI());

#if defined(TE_EDITOR)
        TimeGUI::InitRenderBackend(); // routes to active render backend
#endif
        while (true)
        {
            std::function<void()> currentJob = nullptr;
            TEArray<std::function<void()>> tasks;
            {
                std::unique_lock<std::mutex> lock(m_Mutex);
                m_WorkCV.wait(lock, [this]() { return m_HasWork || !m_PendingTasks.IsEmpty() || !m_Running; });

                if (!m_Running)
                    break;

                tasks = std::move(m_PendingTasks);
                m_PendingTasks.Clear();

                if (m_HasWork)
                {
                    currentJob = std::move(m_Job);
                    m_Job = nullptr;
                    m_HasWork = false;
                }
            }

            GraphicsAPI currentAPI = RendererContext::GetAPI();
            if (activeContextAPI != currentAPI)
                updateContext(currentAPI);

            for (size_t i = 0; i < tasks.Num(); ++i)
            {
                if (tasks[i])
                    tasks[i]();
            }

            if (currentJob)
            {
                currentJob();

                {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_DrawDataConsumed = true;
                    m_FrameDone = true;
                }
                m_DrawDataConsumedCV.notify_one();
                m_DoneCV.notify_one();
            }
        }

#if defined(TE_EDITOR)
        TimeGUI::ShutdownRenderBackend();
#endif
        if (activeContextAPI == GraphicsAPI::OpenGL || activeContextAPI == GraphicsAPI::OpenGLES)
        {
#if defined(TE_SUPPORT_OPENGL)
            IWindow::MakeContextCurrent(nullptr);
#endif
        }
    }

    void *m_NativeWindow = nullptr;
    std::thread m_Thread;
    std::function<void()> m_Job = nullptr;
    TEArray<std::function<void()>> m_PendingTasks;
    std::mutex m_Mutex;
    std::condition_variable m_WorkCV;
    std::condition_variable m_DrawDataConsumedCV;
    std::condition_variable m_DoneCV;
    bool m_Running = false;
    bool m_HasWork = false;
    bool m_DrawDataConsumed = true;
    bool m_FrameDone = true;
};

class WidgetThread
{
public:
    WidgetThread() : m_Running(true) { m_Thread = std::thread(&WidgetThread::ThreadLoop, this); }

    ~WidgetThread() { Shutdown(); }

    void Shutdown()
    {
        if (m_Running)
        {
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Running = false;
                m_FrameDone = true;
            }
            m_WorkCV.notify_all();
            m_DoneCV.notify_all();
            if (m_Thread.joinable())
                m_Thread.join();
        }
    }

    void SubmitFrame(const std::function<void()> &job)
    {
        {
            std::unique_lock<std::mutex> lock(m_Mutex);
            m_DoneCV.wait(lock, [this]() { return m_FrameDone || !m_Running; });
            if (!m_Running)
                return;
            m_Job = job;
            m_HasWork = true;
            m_FrameDone = false;
        }
        m_WorkCV.notify_one();
    }

    void WaitFrame()
    {
        std::unique_lock<std::mutex> lock(m_Mutex);
        m_DoneCV.wait(lock, [this]() { return m_FrameDone || !m_Running; });
    }

private:
    void ThreadLoop()
    {
        while (true)
        {
            std::function<void()> currentJob = nullptr;
            {
                std::unique_lock<std::mutex> lock(m_Mutex);
                m_WorkCV.wait(lock, [this]() { return m_HasWork || !m_Running; });

                if (!m_Running)
                    break;

                currentJob = std::move(m_Job);
                m_Job = nullptr;
                m_HasWork = false;
            }

            if (currentJob)
            {
                currentJob();
            }

            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_FrameDone = true;
            }
            m_DoneCV.notify_one();
        }
    }

    std::thread m_Thread;
    std::function<void()> m_Job = nullptr;
    std::mutex m_Mutex;
    std::condition_variable m_WorkCV;
    std::condition_variable m_DoneCV;
    bool m_Running = false;
    bool m_HasWork = false;
    bool m_FrameDone = true;
};

class AudioThread
{
public:
    AudioThread() : m_Running(true) { m_Thread = TEThread(&AudioThread::ThreadLoop, this); }

    ~AudioThread() { Shutdown(); }

    void Shutdown()
    {
        if (m_Running)
        {
            {
                TELockGuard<TEMutex> lock(m_Mutex);
                m_Running = false;
            }
            m_WorkCV.notify_all();
            if (m_Thread.joinable())
                m_Thread.join();
        }
    }

    void SubmitTask(const TEAction &task)
    {
        if (!task)
            return;
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            m_PendingTasks.Add(task);
        }
        m_WorkCV.notify_one();
    }

private:
    void ThreadLoop()
    {
        while (true)
        {
            TEArray<TEAction> tasks;
            {
                TEUniqueLock<TEMutex> lock(m_Mutex);
                m_WorkCV.wait(lock, [this]() { return !m_PendingTasks.IsEmpty() || !m_Running; });

                if (!m_Running && m_PendingTasks.IsEmpty())
                    break;

                tasks = TEMove(m_PendingTasks);
                m_PendingTasks.Clear();
            }

            for (size_t i = 0; i < tasks.Num(); ++i)
            {
                if (tasks[i])
                    tasks[i]();
            }
        }
    }

    TEThread m_Thread;
    TEArray<TEAction> m_PendingTasks;
    TEMutex m_Mutex;
    TEConditionVariable m_WorkCV;
    bool m_Running = false;
};

class PhysicsThread
{
public:
    PhysicsThread() : m_Running(true) { m_Thread = TEThread(&PhysicsThread::ThreadLoop, this); }

    ~PhysicsThread() { Shutdown(); }

    void Shutdown()
    {
        if (m_Running)
        {
            {
                TELockGuard<TEMutex> lock(m_Mutex);
                m_Running = false;
            }
            m_WorkCV.notify_all();
            m_DoneCV.notify_all();
            if (m_Thread.joinable())
                m_Thread.join();
        }
    }

    bool IsRunning() const { return m_Running; }

    void SubmitTask(const TEAction &task)
    {
        if (!task)
            return;
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            if (!m_Running)
                return;
            m_PendingTasks.Add(task);
        }
        m_WorkCV.notify_one();
    }

    void ExecuteBlocking(const TEAction &task)
    {
        if (!task)
            return;

        if (!m_Running || std::this_thread::get_id() == m_Thread.get_id())
        {
            task();
            return;
        }

        bool done = false;
        TEMutex doneMutex;
        TEConditionVariable doneCV;

        SubmitTask(
            [&task, &done, &doneMutex, &doneCV]()
            {
                task();
                {
                    TELockGuard<TEMutex> lock(doneMutex);
                    done = true;
                }
                doneCV.notify_one();
            });

        TEUniqueLock<TEMutex> lock(doneMutex);
        doneCV.wait(lock, [&done, this]() { return done || !m_Running; });
    }

    void WaitIdle()
    {
        TEUniqueLock<TEMutex> lock(m_Mutex);
        m_DoneCV.wait(lock, [this]() { return (m_PendingTasks.IsEmpty() && !m_Busy) || !m_Running; });
    }

private:
    void ThreadLoop()
    {
        while (true)
        {
            TEArray<TEAction> tasks;
            {
                TEUniqueLock<TEMutex> lock(m_Mutex);
                m_WorkCV.wait(lock, [this]() { return !m_PendingTasks.IsEmpty() || !m_Running; });

                if (!m_Running && m_PendingTasks.IsEmpty())
                    break;

                tasks = TEMove(m_PendingTasks);
                m_PendingTasks.Clear();
                m_Busy = true;
            }

            for (size_t i = 0; i < tasks.Num(); ++i)
            {
                if (tasks[i])
                    tasks[i]();
            }

            {
                TELockGuard<TEMutex> lock(m_Mutex);
                m_Busy = false;
            }
            m_DoneCV.notify_all();
        }
    }

    TEThread m_Thread;
    TEArray<TEAction> m_PendingTasks;
    TEMutex m_Mutex;
    TEConditionVariable m_WorkCV;
    TEConditionVariable m_DoneCV;
    bool m_Running = false;
    bool m_Busy = false;
};

enum class TaskType
{
    MAIN,
    RENDER,
    GAMEPLAY,
    AI,
    CALC,
    WIDGET,
    AUDIO,
    PHYSICS
};

class TaskSystem
{
public:
    static void Submit(TaskType type, const std::function<void()> &job);
    static void SetThreadEnabled(TaskType type, bool enabled);
    static void RestartThread(TaskType type);

    // Initialization
    static void InitMainThread();
    static void InitRenderThread(void *nativeWindow = nullptr);
    static void ShutdownRenderThread();
    static void SubmitRenderFrame(const std::function<void()> &renderJob);
    static void SignalRenderDrawDataConsumed();
    static void WaitRenderDrawDataConsumed();
    static void WaitRenderFrame();
    static bool IsRenderThreadRunning();
    static void ExecuteOnRenderThreadBlocking(const std::function<void()> &task);
    static void InitGameplayThread();
    static void InitAIThread();
    static void InitCalcThread();
    static void InitWidgetThread();
    static void ShutdownWidgetThread();
    static void SubmitWidgetFrame(const std::function<void()> &widgetJob);
    static void WaitWidgetFrame();

    // Audio Thread
    static void InitAudioThread();
    static void ShutdownAudioThread();
    static void SubmitAudioTask(const TEAction &audioJob);

    // Physics Thread
    static void InitPhysicsThread();
    static void ShutdownPhysicsThread();
    static bool IsPhysicsThreadRunning();
    static void SubmitPhysicsTask(const TEAction &physicsJob);
    static void ExecuteOnPhysicsThreadBlocking(const TEAction &physicsJob);
    static void WaitPhysicsIdle();

    // Worker Pool Teardown
    static void ShutdownAllPools();

private:
    inline static TEMap<TaskType, TEScope<ThreadPool>> threadPools;
    inline static TEMap<TaskType, bool> threadEnabled;
    inline static TEScope<RenderThread> s_RenderThread;
    inline static TEScope<WidgetThread> s_WidgetThread;
    inline static TEScope<AudioThread> s_AudioThread;
    inline static TEScope<PhysicsThread> s_PhysicsThread;
};

#include "TaskSystem.inl"