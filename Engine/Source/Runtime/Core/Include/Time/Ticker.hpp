#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

enum class ETickMode : uint8_t
{
    PerFrame = 0,
    RateLimited = 1,
    FixedStep = 2
};

enum class ETickPhase : uint8_t
{
    Input = 0,
    PrePhysics = 1,
    FixedPhysics = 2,
    PostPhysics = 3,
    Logic = 4,
    PostLogic = 5,
    Render = 6,
    Count = 7
};

struct TickerHandle
{
    uint64_t Id = 0;
    bool IsValid() const { return Id != 0; }
};

class TE_API Ticker
{
public:
    using Callback = TEFunction<void(float &deltaTime, float totalTime)>;

    Ticker() = default;
    Ticker(Callback callback, float rate = 0.0f, ETickMode mode = ETickMode::PerFrame);
    ~Ticker();

    void Update(float deltaTime, int maxSubsteps = 8);
    int UpdateFixed(float deltaTime, int maxSubsteps = 8);
    void Reset();

    void SetRate(float rate);
    void SetMode(ETickMode mode);
    void SetCallback(Callback callback);
    void SetEnabled(bool enabled);

    float GetRate() const;
    ETickMode GetMode() const;
    float GetElapsed() const;
    float GetTotal() const;
    bool IsEnabled() const;

private:
    Callback m_Callback;
    ETickMode m_Mode = ETickMode::PerFrame;
    float m_Rate = 0.0f;
    float m_Elapsed = 0.0f;
    float m_Total = 0.0f;
    bool m_Enabled = true;
};

struct TickerEntry
{
    TickerHandle Handle;
    TEString Name;
    ETickPhase Phase = ETickPhase::Logic;
    Ticker Instance;
};

class TE_API TickerManager
{
public:
    static TickerManager &Get();

    TickerHandle Register(const TEString &name, ETickPhase phase, ETickMode mode, float rate,
                          Ticker::Callback callback);
    void Unregister(TickerHandle handle);
    void SetEnabled(TickerHandle handle, bool enabled);
    void TickPhase(ETickPhase phase, float deltaTime, int maxSubsteps = 8);
    void Clear();

    const TEArray<TickerEntry> &GetEntries(ETickPhase phase) const;

private:
    TickerManager() = default;

    TEArray<TickerEntry> m_Entries[static_cast<size_t>(ETickPhase::Count)];
    uint64_t m_NextId = 1;
};

#define TE_TICKER_CONCAT_IMPL(a, b) a##b
#define TE_TICKER_CONCAT(a, b) TE_TICKER_CONCAT_IMPL(a, b)

#define TE_REGISTER_TICKER(Name, Phase, Mode, Rate, Func)                                                             \
    namespace                                                                                                          \
    {                                                                                                                  \
    struct TE_TICKER_CONCAT(TickerAutoReg_, __LINE__)                                                                  \
    {                                                                                                                  \
        TE_TICKER_CONCAT(TickerAutoReg_, __LINE__)()                                                                   \
        {                                                                                                              \
            TickerManager::Get().Register(Name, Phase, Mode, Rate, Func);                                              \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_TICKER_CONCAT(TickerAutoReg_, __LINE__) TE_TICKER_CONCAT(s_TickerAutoReg_, __LINE__);                    \
    }
