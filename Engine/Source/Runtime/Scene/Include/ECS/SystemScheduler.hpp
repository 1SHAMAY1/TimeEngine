#pragma once

#include "PreRequisites.h"
#include "Time/Ticker.hpp"
#include "ECS/ComponentMask.hpp"

class EntityManager;

enum class ESystemPhase : uint8
{
    Input = 0,
    PrePhysics = 1,
    Physics = 2,
    PostPhysics = 3,
    Logic = 4,
    ExtractRender = 5,
    Render = 6,
    Count = 7
};

using SystemFunction = TEFunction<void(EntityManager &, float)>;

struct SystemDescriptor
{
    TEString Name;
    ESystemPhase Phase = ESystemPhase::Logic;
    SystemFunction Func;
    ETickMode Mode = ETickMode::PerFrame;
    float Rate = 0.0f;
    ComponentMask ReadMask;
    ComponentMask WriteMask;
    TEArray<TEString> RunAfter;
    TEArray<TEString> RunBefore;
    bool bRunOnMainThread = true;
};

struct RegisteredSystem
{
    SystemDescriptor Desc;
    Ticker SystemTicker;
    EntityManager *ActiveManager = nullptr;
};

class TE_API SystemScheduler
{
public:
    SystemScheduler() = default;

    // Global static registry (used by TE_REGISTER_SYSTEM and plugins)
    static void Register(const TEString &name, ESystemPhase phase, SystemFunction func,
                         ETickMode mode = ETickMode::PerFrame, float rate = 0.0f);
    static void RegisterDescriptor(const SystemDescriptor &desc);
    static void Unregister(const TEString &name);
    static void Execute(ESystemPhase phase, EntityManager &manager, float dt);
    static void Clear();
    static const TEArray<RegisteredSystem> &GetSystems(ESystemPhase phase);

    // Per-Scene instance API
    void CopyFromGlobalRegistry();
    void RegisterLocal(const SystemDescriptor &desc);
    void UnregisterLocal(const TEString &name);
    void ExecutePhase(ESystemPhase phase, EntityManager &manager, float dt);
    void ClearLocal();
    [[nodiscard]] const TEArray<RegisteredSystem> &GetLocalSystems(ESystemPhase phase) const;
    [[nodiscard]] const TEArray<TEArray<size_t>> &GetCompiledBatches(ESystemPhase phase);

    // Parallel chunk dispatch helper
    static void ParallelForChunks(size_t chunkCount, const TEFunction<void(size_t)> &fn);
    static void ShutdownPools();

private:
    static void RebuildBatches(TEArray<RegisteredSystem> &systems, TEArray<TEArray<size_t>> &outBatches);
    static void ExecuteSystemsInBatches(TEArray<RegisteredSystem> &systems, const TEArray<TEArray<size_t>> &batches,
                                        EntityManager &manager, float dt);

    TEArray<RegisteredSystem> m_LocalSystems[static_cast<size_t>(ESystemPhase::Count)];
    TEArray<TEArray<size_t>> m_LocalBatches[static_cast<size_t>(ESystemPhase::Count)];
    bool m_LocalDirty[static_cast<size_t>(ESystemPhase::Count)] = {true, true, true, true, true, true, true};

    static TEArray<RegisteredSystem> s_Systems[static_cast<size_t>(ESystemPhase::Count)];
    static TEArray<TEArray<size_t>> s_Batches[static_cast<size_t>(ESystemPhase::Count)];
    static bool s_Dirty[static_cast<size_t>(ESystemPhase::Count)];
};

#define TE_REGISTER_SYSTEM(Name, Phase, Mode, Rate, Func)                                                              \
    namespace                                                                                                          \
    {                                                                                                                  \
    struct TE_CONCAT(SystemAutoReg_, __LINE__)                                                                         \
    {                                                                                                                  \
        TE_CONCAT(SystemAutoReg_, __LINE__)() { SystemScheduler::Register(Name, Phase, Func, Mode, Rate); }            \
    };                                                                                                                 \
    static TE_CONCAT(SystemAutoReg_, __LINE__) TE_CONCAT(s_SystemAutoReg_, __LINE__);                                  \
    }
