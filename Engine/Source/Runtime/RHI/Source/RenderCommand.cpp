#include "PreRequisites.h"
#include "RenderCommand.hpp"
#include "EngineTypes/TEThreading.hpp"

static void *(*s_ActiveGLLoaderProc)(const char *) = nullptr;
static TEAtomic<bool> s_DeferredDestroyDestroyed{false};

struct RHIDeferredDestroyState
{
    TEMutex Mutex;
    TEFixedArray<TEArray<RHIDeferredDestroyQueue::Entry>, RHIDeferredDestroyQueue::kBucketCount> Buckets;
    uint32_t CurrentBucket = 0u;
    bool Reserved = false;

    RHIDeferredDestroyState() { s_DeferredDestroyDestroyed.store(false); }
    ~RHIDeferredDestroyState() { s_DeferredDestroyDestroyed.store(true); }
};

static RHIDeferredDestroyState &GetDeferredDestroyState()
{
    static RHIDeferredDestroyState s_State;
    return s_State;
}

void RHIDeferredDestroyQueue::Enqueue(DestroyFn fn, uint64_t handle, uint64_t aux)
{
    if (!fn || s_DeferredDestroyDestroyed.load())
        return;

    RHIDeferredDestroyState &state = GetDeferredDestroyState();
    TELockGuard<TEMutex> lock(state.Mutex);
    if (!state.Reserved)
    {
        for (uint32_t b = 0; b < kBucketCount; ++b)
            state.Buckets[b].Reserve(64u);
        state.Reserved = true;
    }

    Entry entry;
    entry.Fn = fn;
    entry.Handle = handle;
    entry.Aux = aux;
    state.Buckets[state.CurrentBucket].Add(entry);
}

void RHIDeferredDestroyQueue::Drain()
{
    if (s_DeferredDestroyDestroyed.load())
        return;

    TEArray<Entry> toRetire;
    {
        RHIDeferredDestroyState &state = GetDeferredDestroyState();
        TELockGuard<TEMutex> lock(state.Mutex);
        state.CurrentBucket = (state.CurrentBucket + 1u) % kBucketCount;
        toRetire = TEMove(state.Buckets[state.CurrentBucket]);
        state.Buckets[state.CurrentBucket].Clear();
    }

    for (size_t i = 0; i < toRetire.Num(); ++i)
    {
        if (toRetire[i].Fn)
            toRetire[i].Fn(toRetire[i].Handle, toRetire[i].Aux);
    }
}

void RHIDeferredDestroyQueue::FlushAll()
{
    if (s_DeferredDestroyDestroyed.load())
        return;

    TEFixedArray<TEArray<Entry>, kBucketCount> allBuckets;
    {
        RHIDeferredDestroyState &state = GetDeferredDestroyState();
        TELockGuard<TEMutex> lock(state.Mutex);
        for (uint32_t offset = 0; offset < kBucketCount; ++offset)
        {
            const uint32_t idx = (state.CurrentBucket + 1u + offset) % kBucketCount;
            allBuckets[offset] = TEMove(state.Buckets[idx]);
            state.Buckets[idx].Clear();
        }
        state.CurrentBucket = 0u;
    }

    for (uint32_t offset = 0; offset < kBucketCount; ++offset)
    {
        for (size_t i = 0; i < allBuckets[offset].Num(); ++i)
        {
            if (allBuckets[offset][i].Fn)
                allBuckets[offset][i].Fn(allBuckets[offset][i].Handle, allBuckets[offset][i].Aux);
        }
    }
}

size_t RHIDeferredDestroyQueue::GetPendingCount()
{
    if (s_DeferredDestroyDestroyed.load())
        return 0u;

    RHIDeferredDestroyState &state = GetDeferredDestroyState();
    TELockGuard<TEMutex> lock(state.Mutex);
    size_t total = 0u;
    for (uint32_t b = 0; b < kBucketCount; ++b)
        total += state.Buckets[b].Num();
    return total;
}

bool RenderCommand::LoadLoader(void *(*loadProc)(const char *))
{
    s_ActiveGLLoaderProc = loadProc;
    EnsureAPI();
    return s_RendererAPI ? s_RendererAPI->LoadLoader(loadProc) : false;
}

void RenderCommand::RecreateAPI()
{
    s_RendererAPI = RendererAPI::Create();
    if (s_RendererAPI && s_ActiveGLLoaderProc)
    {
        s_RendererAPI->LoadLoader(s_ActiveGLLoaderProc);
    }
}

void RenderCommand::Shutdown()
{
    s_RendererAPI.Reset();
    RHIDeferredDestroyQueue::FlushAll();
    s_ActiveGLLoaderProc = nullptr;
}