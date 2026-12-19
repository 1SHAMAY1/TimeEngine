#pragma once
#include "PreRequisites.h"
#include "Time/Ticker.hpp"

class EntityManager;

enum class ESystemPhase : uint8_t
{
    PrePhysics = 0,
    Physics = 1,
    PostPhysics = 2,
    Logic = 3,
    Render = 4,
    Count = 5
};

using SystemFunction = TEFunction<void(EntityManager &, float)>;

struct RegisteredSystem
{
    TEString Name;
    ESystemPhase Phase = ESystemPhase::Logic;
    SystemFunction Func;
    Ticker SystemTicker;
};

class TE_API SystemScheduler
{
public:
    static void Register(const TEString &name, ESystemPhase phase, SystemFunction func,
                         ETickMode mode = ETickMode::PerFrame, float rate = 0.0f);
    static void Execute(ESystemPhase phase, EntityManager &manager, float dt);
    static void Clear();
    static const TEArray<RegisteredSystem> &GetSystems(ESystemPhase phase);

private:
    static TEArray<RegisteredSystem> s_Systems[static_cast<size_t>(ESystemPhase::Count)];
};

#define TE_SYS_CONCAT_IMPL(a, b) a##b
#define TE_SYS_CONCAT(a, b) TE_SYS_CONCAT_IMPL(a, b)

#define TE_REGISTER_SYSTEM(Name, Phase, Mode, Rate, Func)                                                              \
    namespace                                                                                                          \
    {                                                                                                                  \
    struct TE_SYS_CONCAT(SystemAutoReg_, __LINE__)                                                                     \
    {                                                                                                                  \
        TE_SYS_CONCAT(SystemAutoReg_, __LINE__)()                                                                      \
        {                                                                                                              \
            SystemScheduler::Register(Name, Phase, Func, Mode, Rate);                                                  \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_SYS_CONCAT(SystemAutoReg_, __LINE__) TE_SYS_CONCAT(s_SystemAutoReg_, __LINE__);                          \
    }
