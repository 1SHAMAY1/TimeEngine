#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "Threading/ThreadPool.hpp"

TEArray<RegisteredSystem> SystemScheduler::s_Systems[static_cast<size_t>(ESystemPhase::Count)];
TEArray<TEArray<size_t>> SystemScheduler::s_Batches[static_cast<size_t>(ESystemPhase::Count)];
bool SystemScheduler::s_Dirty[static_cast<size_t>(ESystemPhase::Count)] = {true, true, true, true, true, true, true};

static TEMutex s_SchedulerPoolMutex;
static TEScope<ThreadPool> s_SchedulerBatchPool;
static TEScope<ThreadPool> s_SchedulerChunkPool;

static ThreadPool &GetSchedulerBatchPool()
{
    TELockGuard<TEMutex> lock(s_SchedulerPoolMutex);
    if (!s_SchedulerBatchPool)
        s_SchedulerBatchPool = CreateScope<ThreadPool>(TEGetHardwareConcurrency());
    return *s_SchedulerBatchPool;
}

static ThreadPool &GetSchedulerChunkPool()
{
    TELockGuard<TEMutex> lock(s_SchedulerPoolMutex);
    if (!s_SchedulerChunkPool)
        s_SchedulerChunkPool = CreateScope<ThreadPool>(TEGetHardwareConcurrency());
    return *s_SchedulerChunkPool;
}

void SystemScheduler::ShutdownPools()
{
    TELockGuard<TEMutex> lock(s_SchedulerPoolMutex);
    s_SchedulerBatchPool.reset();
    s_SchedulerChunkPool.reset();
}

static bool HasAccessConflict(const SystemDescriptor &a, const SystemDescriptor &b)
{
    if (a.bRunOnMainThread || b.bRunOnMainThread)
        return true;
    if (a.WriteMask.Intersects(b.WriteMask))
        return true;
    if (a.WriteMask.Intersects(b.ReadMask))
        return true;
    if (b.WriteMask.Intersects(a.ReadMask))
        return true;
    return false;
}

static RegisteredSystem MakeRegisteredSystem(const SystemDescriptor &desc)
{
    RegisteredSystem entry;
    entry.Desc = desc;
    entry.SystemTicker = Ticker(nullptr, desc.Rate, desc.Mode);
    entry.ActiveManager = nullptr;
    return entry;
}

static void BindTickerOnce(RegisteredSystem &sys)
{
    if (!sys.Desc.Func)
        return;
    sys.SystemTicker.SetCallback(
        [&sys](float &tickDt, float)
        {
            if (sys.ActiveManager && sys.Desc.Func)
                sys.Desc.Func(*sys.ActiveManager, tickDt);
        });
}

void SystemScheduler::RebuildBatches(TEArray<RegisteredSystem> &systems, TEArray<TEArray<size_t>> &outBatches)
{
    outBatches.Clear();
    const size_t n = systems.Num();
    if (n == 0)
        return;

    // Bind ticker callbacks once after array stabilization
    for (size_t i = 0; i < n; ++i)
        BindTickerOnce(systems[i]);

    // Build adjacency list and in-degree counts from explicit RunAfter/RunBefore edges
    TEArray<TEArray<size_t>> adj;
    adj.Resize(n);
    TEArray<size_t> inDegree;
    inDegree.Resize(n);
    for (size_t i = 0; i < n; ++i)
        inDegree[i] = 0;

    auto findByName = [&](const TEString &name) -> size_t
    {
        for (size_t i = 0; i < n; ++i)
        {
            if (systems[i].Desc.Name == name)
                return i;
        }
        return static_cast<size_t>(-1);
    };

    auto addEdge = [&](size_t from, size_t to)
    {
        if (from == to || from >= n || to >= n)
            return;
        for (size_t existing : adj[from])
        {
            if (existing == to)
                return;
        }
        adj[from].Add(to);
        inDegree[to] += 1;
    };

    for (size_t i = 0; i < n; ++i)
    {
        for (const TEString &dep : systems[i].Desc.RunAfter)
        {
            size_t depIdx = findByName(dep);
            if (depIdx != static_cast<size_t>(-1))
                addEdge(depIdx, i);
        }
        for (const TEString &next : systems[i].Desc.RunBefore)
        {
            size_t nextIdx = findByName(next);
            if (nextIdx != static_cast<size_t>(-1))
                addEdge(i, nextIdx);
        }
    }

    TEArray<uint8> scheduled;
    scheduled.Resize(n);
    for (size_t i = 0; i < n; ++i)
        scheduled[i] = 0;

    size_t remaining = n;
    while (remaining > 0)
    {
        TEArray<size_t> ready;
        for (size_t i = 0; i < n; ++i)
        {
            if (!scheduled[i] && inDegree[i] == 0)
                ready.Add(i);
        }

        // Cycle fallback: deterministically break cycle by picking lowest-name unscheduled node
        if (ready.IsEmpty())
        {
            size_t best = static_cast<size_t>(-1);
            for (size_t i = 0; i < n; ++i)
            {
                if (!scheduled[i])
                {
                    if (best == static_cast<size_t>(-1) || systems[i].Desc.Name < systems[best].Desc.Name)
                        best = i;
                }
            }
            if (best != static_cast<size_t>(-1))
                ready.Add(best);
            else
                break;
        }

        // Deterministic tie-breaking by system Name
        for (size_t i = 1; i < ready.Num(); ++i)
        {
            size_t key = ready[i];
            size_t j = i;
            while (j > 0 && systems[key].Desc.Name < systems[ready[j - 1]].Desc.Name)
            {
                ready[j] = ready[j - 1];
                --j;
            }
            ready[j] = key;
        }

        // Partition ready set into conflict-free parallel batches
        TEArray<size_t> batch;
        for (size_t idx : ready)
        {
            bool conflicts = false;
            for (size_t bIdx : batch)
            {
                if (HasAccessConflict(systems[idx].Desc, systems[bIdx].Desc))
                {
                    conflicts = true;
                    break;
                }
            }
            if (!conflicts)
            {
                batch.Add(idx);
            }
        }

        if (batch.IsEmpty() && !ready.IsEmpty())
            batch.Add(ready[0]);

        for (size_t idx : batch)
        {
            scheduled[idx] = 1;
            --remaining;
            for (size_t next : adj[idx])
            {
                if (inDegree[next] > 0)
                    inDegree[next] -= 1;
            }
        }

        outBatches.Add(TEMove(batch));
    }
}

void SystemScheduler::ExecuteSystemsInBatches(TEArray<RegisteredSystem> &systems,
                                              const TEArray<TEArray<size_t>> &batches, EntityManager &manager, float dt)
{
    for (size_t b = 0; b < batches.Num(); ++b)
    {
        const TEArray<size_t> &batch = batches[b];
        if (batch.Num() == 1)
        {
            RegisteredSystem &sys = systems[batch[0]];
            if (sys.Desc.Func)
            {
                sys.ActiveManager = &manager;
                sys.SystemTicker.Update(dt);
                sys.ActiveManager = nullptr;
            }
        }
        else if (batch.Num() > 1)
        {
            // Conflict-free parallel batch (all systems in batch have bRunOnMainThread == false)
            ThreadPool &batchPool = GetSchedulerBatchPool();
            TEAtomic<size_t> completed{0};
            const size_t total = batch.Num();
            for (size_t i = 0; i < total; ++i)
            {
                size_t sysIdx = batch[i];
                batchPool.Enqueue(
                    [&systems, sysIdx, &manager, dt, &completed]()
                    {
                        RegisteredSystem &sys = systems[sysIdx];
                        if (sys.Desc.Func)
                        {
                            sys.ActiveManager = &manager;
                            sys.SystemTicker.Update(dt);
                            sys.ActiveManager = nullptr;
                        }
                        completed.fetch_add(1);
                    });
            }
            while (completed.load() < total)
            {
                TEYieldThread();
            }
        }
    }
}

void SystemScheduler::Register(const TEString &name, ESystemPhase phase, SystemFunction func, ETickMode mode,
                               float rate)
{
    SystemDescriptor desc;
    desc.Name = name;
    desc.Phase = phase;
    desc.Func = TEMove(func);
    desc.Mode = mode;
    desc.Rate = rate;
    desc.bRunOnMainThread = true;
    RegisterDescriptor(desc);
}

void SystemScheduler::RegisterDescriptor(const SystemDescriptor &desc)
{
    size_t idx = static_cast<size_t>(desc.Phase);
    if (idx >= static_cast<size_t>(ESystemPhase::Count))
        return;

    for (const auto &sys : s_Systems[idx])
    {
        if (sys.Desc.Name == desc.Name)
            return;
    }

    s_Systems[idx].Add(MakeRegisteredSystem(desc));
    s_Dirty[idx] = true;
}

void SystemScheduler::Unregister(const TEString &name)
{
    for (size_t p = 0; p < static_cast<size_t>(ESystemPhase::Count); ++p)
    {
        for (size_t i = 0; i < s_Systems[p].Num(); ++i)
        {
            if (s_Systems[p][i].Desc.Name == name)
            {
                s_Systems[p].RemoveAt(i);
                s_Dirty[p] = true;
                break;
            }
        }
    }
}

void SystemScheduler::Execute(ESystemPhase phase, EntityManager &manager, float dt)
{
    size_t idx = static_cast<size_t>(phase);
    if (idx >= static_cast<size_t>(ESystemPhase::Count))
        return;

    if (s_Dirty[idx])
    {
        RebuildBatches(s_Systems[idx], s_Batches[idx]);
        s_Dirty[idx] = false;
    }

    ExecuteSystemsInBatches(s_Systems[idx], s_Batches[idx], manager, dt);
}

void SystemScheduler::Clear()
{
    for (size_t i = 0; i < static_cast<size_t>(ESystemPhase::Count); ++i)
    {
        s_Systems[i].Clear();
        s_Batches[i].Clear();
        s_Dirty[i] = true;
    }
}

const TEArray<RegisteredSystem> &SystemScheduler::GetSystems(ESystemPhase phase)
{
    size_t idx = static_cast<size_t>(phase);
    return s_Systems[idx];
}

void SystemScheduler::CopyFromGlobalRegistry()
{
    ClearLocal();
    for (size_t p = 0; p < static_cast<size_t>(ESystemPhase::Count); ++p)
    {
        for (size_t i = 0; i < s_Systems[p].Num(); ++i)
        {
            m_LocalSystems[p].Add(MakeRegisteredSystem(s_Systems[p][i].Desc));
        }
        m_LocalDirty[p] = true;
    }
}

void SystemScheduler::RegisterLocal(const SystemDescriptor &desc)
{
    size_t idx = static_cast<size_t>(desc.Phase);
    if (idx >= static_cast<size_t>(ESystemPhase::Count))
        return;

    for (const auto &sys : m_LocalSystems[idx])
    {
        if (sys.Desc.Name == desc.Name)
            return;
    }

    m_LocalSystems[idx].Add(MakeRegisteredSystem(desc));
    m_LocalDirty[idx] = true;
}

void SystemScheduler::UnregisterLocal(const TEString &name)
{
    for (size_t p = 0; p < static_cast<size_t>(ESystemPhase::Count); ++p)
    {
        for (size_t i = 0; i < m_LocalSystems[p].Num(); ++i)
        {
            if (m_LocalSystems[p][i].Desc.Name == name)
            {
                m_LocalSystems[p].RemoveAt(i);
                m_LocalDirty[p] = true;
                break;
            }
        }
    }
}

void SystemScheduler::ExecutePhase(ESystemPhase phase, EntityManager &manager, float dt)
{
    size_t idx = static_cast<size_t>(phase);
    if (idx >= static_cast<size_t>(ESystemPhase::Count))
        return;

    if (m_LocalDirty[idx])
    {
        RebuildBatches(m_LocalSystems[idx], m_LocalBatches[idx]);
        m_LocalDirty[idx] = false;
    }

    ExecuteSystemsInBatches(m_LocalSystems[idx], m_LocalBatches[idx], manager, dt);
}

void SystemScheduler::ClearLocal()
{
    for (size_t i = 0; i < static_cast<size_t>(ESystemPhase::Count); ++i)
    {
        m_LocalSystems[i].Clear();
        m_LocalBatches[i].Clear();
        m_LocalDirty[i] = true;
    }
}

const TEArray<RegisteredSystem> &SystemScheduler::GetLocalSystems(ESystemPhase phase) const
{
    return m_LocalSystems[static_cast<size_t>(phase)];
}

const TEArray<TEArray<size_t>> &SystemScheduler::GetCompiledBatches(ESystemPhase phase)
{
    size_t idx = static_cast<size_t>(phase);
    if (m_LocalDirty[idx])
    {
        RebuildBatches(m_LocalSystems[idx], m_LocalBatches[idx]);
        m_LocalDirty[idx] = false;
    }
    return m_LocalBatches[idx];
}

void SystemScheduler::ParallelForChunks(size_t chunkCount, const TEFunction<void(size_t)> &fn)
{
    if (!fn || chunkCount == 0)
        return;
    if (chunkCount == 1)
    {
        fn(0);
        return;
    }

    ThreadPool &chunkPool = GetSchedulerChunkPool();
    TEAtomic<size_t> completed{0};
    for (size_t c = 0; c < chunkCount; ++c)
    {
        chunkPool.Enqueue(
            [c, &fn, &completed]()
            {
                fn(c);
                completed.fetch_add(1);
            });
    }
    while (completed.load() < chunkCount)
    {
        TEYieldThread();
    }
}
