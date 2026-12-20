#pragma once

#include "PreRequisites.h"
#include "Threading/TaskSystem.hpp"
#include "Threading/ThreadPool.hpp"
#include "Log.h"

// ====================================================================================
// TEMutexValue<T> - Safe Mutex Guard wrapping inner value
// Data is inaccessible without acquiring the RAII guard.
// ====================================================================================
template <typename T> class TEMutexValue
{
public:
    class Guard
    {
    public:
        Guard(TEMutex &mtx, T &val) : m_Lock(mtx), m_Value(val) {}
        ~Guard() = default;

        Guard(const Guard &) = delete;
        Guard &operator=(const Guard &) = delete;
        Guard(Guard &&) noexcept = default;
        Guard &operator=(Guard &&) noexcept = default;

        T *operator->() { return &m_Value; }
        const T *operator->() const { return &m_Value; }

        T &operator*() { return m_Value; }
        const T &operator*() const { return m_Value; }

        T &Get() { return m_Value; }
        const T &Get() const { return m_Value; }

    private:
        TEUniqueLock<TEMutex> m_Lock;
        T &m_Value;
    };

    template <typename... Args> explicit TEMutexValue(Args &&...args) : m_Value(TEForward<Args>(args)...) {}

    ~TEMutexValue() = default;

    TEMutexValue(const TEMutexValue &) = delete;
    TEMutexValue &operator=(const TEMutexValue &) = delete;

    Guard Lock() { return Guard(m_Mutex, m_Value); }

private:
    TEMutex m_Mutex;
    T m_Value;
};

// ====================================================================================
// TERwLock<T> - Read/Write Lock
// Allows multiple concurrent readers (ReadGuard) or single exclusive writer (WriteGuard).
// ====================================================================================
template <typename T> class TERwLock
{
public:
    class ReadGuard
    {
    public:
        ReadGuard(TEMutex &mtx, const T &val) : m_Lock(mtx), m_Value(val) {}
        ~ReadGuard() = default;

        ReadGuard(const ReadGuard &) = delete;
        ReadGuard &operator=(const ReadGuard &) = delete;
        ReadGuard(ReadGuard &&) noexcept = default;

        const T *operator->() const { return &m_Value; }
        const T &operator*() const { return m_Value; }
        const T &Get() const { return m_Value; }

    private:
        TELockGuard<TEMutex> m_Lock;
        const T &m_Value;
    };

    class WriteGuard
    {
    public:
        WriteGuard(TEMutex &mtx, T &val) : m_Lock(mtx), m_Value(val) {}
        ~WriteGuard() = default;

        WriteGuard(const WriteGuard &) = delete;
        WriteGuard &operator=(const WriteGuard &) = delete;
        WriteGuard(WriteGuard &&) noexcept = default;

        T *operator->() { return &m_Value; }
        const T *operator->() const { return &m_Value; }

        T &operator*() { return m_Value; }
        const T &operator*() const { return m_Value; }

        T &Get() { return m_Value; }
        const T &Get() const { return m_Value; }

    private:
        TELockGuard<TEMutex> m_Lock;
        T &m_Value;
    };

    template <typename... Args> explicit TERwLock(Args &&...args) : m_Value(TEForward<Args>(args)...) {}

    ~TERwLock() = default;

    TERwLock(const TERwLock &) = delete;
    TERwLock &operator=(const TERwLock &) = delete;

    ReadGuard Read() const { return ReadGuard(const_cast<TEMutex &>(m_Mutex), m_Value); }

    WriteGuard Write() { return WriteGuard(m_Mutex, m_Value); }

private:
    mutable TEMutex m_Mutex;
    T m_Value;
};

// ====================================================================================
// TEChannel<T> - Multi-Producer Single-Consumer (MPSC) Message Channel
// Thread-safe FIFO message passing.
// ====================================================================================
template <typename T> class TEChannel
{
public:
    TEChannel() : m_Closed(false) {}
    ~TEChannel() { Close(); }

    TEChannel(const TEChannel &) = delete;
    TEChannel &operator=(const TEChannel &) = delete;

    // Send item to channel (Producer)
    void Send(const T &item)
    {
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            if (m_Closed)
                return;
            m_Queue.Add(item);
        }
        m_Condition.notify_one();
    }

    void Send(T &&item)
    {
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            if (m_Closed)
                return;
            m_Queue.Add(TEMove(item));
        }
        m_Condition.notify_one();
    }

    // Blocking receive (Consumer) - Returns TENone if channel is closed and empty
    TEOption<T> Receive()
    {
        TEUniqueLock<TEMutex> lock(m_Mutex);
        m_Condition.wait(lock, [this]() { return m_Closed || !m_Queue.empty(); });

        if (m_Queue.empty())
            return TENone;

        T item = TEMove(m_Queue.Front());
        m_Queue.RemoveAt(0);
        return item;
    }

    // Non-blocking try-receive
    TEOption<T> TryReceive()
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        if (m_Queue.empty())
            return TENone;

        T item = TEMove(m_Queue.Front());
        m_Queue.RemoveAt(0);
        return item;
    }

    // Close the channel and wake all waiters
    void Close()
    {
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            m_Closed = true;
        }
        m_Condition.notify_all();
    }

    bool IsClosed() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Closed;
    }

    size_t Size() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Queue.size();
    }

    bool IsEmpty() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Queue.empty();
    }

private:
    TEArray<T> m_Queue;
    mutable TEMutex m_Mutex;
    TEConditionVariable m_Condition;
    bool m_Closed;
};

// ====================================================================================
// Threading & Task Submission Macros (All 7 dedicated reserved threads preserved)
// Types: MAIN, RENDER, GAMEPLAY, AI, CALC, WIDGET, AUDIO
// ====================================================================================
#define TE_INIT_THREAD(Type)                 TaskSystem::Init##Type##Thread()
#define TE_SUBMIT_TASK(Type, Job)            TaskSystem::Submit(TaskType::Type, Job)
#define TE_SUBMIT_AUDIO_TASK(Job)            TaskSystem::SubmitAudioTask(Job)
#define TE_SET_THREAD_ENABLED(Type, Enabled) TaskSystem::SetThreadEnabled(TaskType::Type, Enabled)
#define TE_RESTART_THREAD(Type)              TaskSystem::RestartThread(TaskType::Type)
