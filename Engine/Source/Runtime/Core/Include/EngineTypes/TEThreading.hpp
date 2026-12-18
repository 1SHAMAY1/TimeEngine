#pragma once

#include "EngineTypes/TEPlumbing.hpp"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

// ============================================================================
// TimeEngine Native Threading & Synchronization Primitives (Global Namespace)
// ============================================================================

// Atomic wrapper
template <typename T>
using TEAtomic = std::atomic<T>;

// Thread
using TEThread = std::thread;

// Mutex & Locks
using TEMutex = std::mutex;
using TERecursiveMutex = std::recursive_mutex;

template <typename MutexType = TEMutex>
using TELockGuard = std::lock_guard<MutexType>;

template <typename MutexType = TEMutex>
using TEUniqueLock = std::unique_lock<MutexType>;

// Condition Variable
using TEConditionVariable = std::condition_variable;

inline void TESleepForMilliseconds(uint32_t ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

inline void TEYieldThread()
{
    std::this_thread::yield();
}

inline uint32_t TEGetHardwareConcurrency()
{
    uint32_t c = std::thread::hardware_concurrency();
    return c > 0 ? c : 4;
}

struct TEThreadUtils
{
    static void SleepForMilliseconds(uint32_t ms) { TESleepForMilliseconds(ms); }
    static void Yield() { TEYieldThread(); }
    static uint32_t GetHardwareConcurrency() { return TEGetHardwareConcurrency(); }
};
