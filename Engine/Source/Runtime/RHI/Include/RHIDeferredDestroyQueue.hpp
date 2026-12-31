#pragma once
#include "PreRequisites.h"

// Native-speed, vendor-free deferred GPU resource retirement ring shared across all RHI backends.
// Fixed-size ring of (kFramesInFlight + 1) buckets drained once per RenderCommand::Present() on
// RenderThread and flushed on backend shutdown before destroying the GPU device/context.
class TE_API RHIDeferredDestroyQueue
{
public:
    using DestroyFn = void (*)(uint64_t handle, uint64_t aux);

    static constexpr uint32_t kBucketCount = 4u;

    struct Entry
    {
        DestroyFn Fn = nullptr;
        uint64_t Handle = 0u;
        uint64_t Aux = 0u;
    };

    // Enqueues a POD destruction callback to run after (kBucketCount - 1) subsequent Drain() cycles.
    // Zero heap allocations once buckets are warmed; thread-safe from any thread.
    static void Enqueue(DestroyFn fn, uint64_t handle, uint64_t aux = 0u);

    // Advances the ring by one frame and retires the oldest bucket. Call once per Present() on RenderThread.
    static void Drain();

    // Immediately retires every pending entry in FIFO order. Call during RHI shutdown before releasing the device.
    static void FlushAll();

    // Returns the total number of entries currently waiting for retirement across all buckets.
    static size_t GetPendingCount();
};
