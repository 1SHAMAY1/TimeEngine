#include "PreRequisites.h"
#include "Time/Ticker.hpp"

Ticker::Ticker(Callback callback, float rate, ETickMode mode) : m_Callback(callback), m_Mode(mode), m_Rate(rate)
{
    if (m_Mode == ETickMode::PerFrame && m_Rate > 0.0f)
    {
        m_Mode = ETickMode::RateLimited;
    }
}

Ticker::~Ticker() {}

void Ticker::Update(float deltaTime, int maxSubsteps)
{
    if (!m_Enabled || !m_Callback)
        return;

    if (m_Mode == ETickMode::FixedStep && m_Rate > 0.0f)
    {
        UpdateFixed(deltaTime, maxSubsteps);
        return;
    }

    m_Elapsed += deltaTime;
    m_Total += deltaTime;

    if (m_Mode == ETickMode::PerFrame || m_Rate <= 0.0f)
    {
        float dt = deltaTime;
        m_Callback(dt, m_Total);
        m_Elapsed = 0.0f;
        return;
    }

    if (m_Elapsed >= m_Rate)
    {
        float dt = m_Elapsed;
        m_Elapsed = 0.0f;
        m_Callback(dt, m_Total);
    }
}

int Ticker::UpdateFixed(float deltaTime, int maxSubsteps)
{
    if (!m_Enabled || !m_Callback || m_Rate <= 0.0f)
        return 0;

    m_Elapsed += deltaTime;
    int steps = 0;

    while (m_Elapsed >= m_Rate && steps < maxSubsteps)
    {
        m_Elapsed -= m_Rate;
        m_Total += m_Rate;
        float fixedDt = m_Rate;
        m_Callback(fixedDt, m_Total);
        ++steps;
    }

    // Clamp excess backlog to prevent spiral of death after hitches
    if (steps == maxSubsteps && m_Elapsed > m_Rate)
    {
        m_Elapsed = m_Rate;
    }

    return steps;
}

void Ticker::Reset()
{
    m_Elapsed = 0.0f;
    m_Total = 0.0f;
}

void Ticker::SetRate(float rate) { m_Rate = rate; }
void Ticker::SetMode(ETickMode mode) { m_Mode = mode; }
void Ticker::SetCallback(Callback callback) { m_Callback = callback; }
void Ticker::SetEnabled(bool enabled) { m_Enabled = enabled; }

float Ticker::GetRate() const { return m_Rate; }
ETickMode Ticker::GetMode() const { return m_Mode; }
float Ticker::GetElapsed() const { return m_Elapsed; }
float Ticker::GetTotal() const { return m_Total; }
bool Ticker::IsEnabled() const { return m_Enabled; }

static TickerManager *s_ActiveTickerManager = nullptr;

TickerManager &TickerManager::Get()
{
    if (s_ActiveTickerManager)
        return *s_ActiveTickerManager;
    static TickerManager instance;
    return instance;
}

void TickerManager::SetActiveInstance(TickerManager *instance) { s_ActiveTickerManager = instance; }

TickerHandle TickerManager::Register(const TEString &name, ETickPhase phase, ETickMode mode, float rate,
                                     Ticker::Callback callback)
{
    const size_t idx = static_cast<size_t>(phase);
    if (idx >= static_cast<size_t>(ETickPhase::Count))
        return {};

    TickerHandle handle{m_NextId++};
    TickerEntry entry;
    entry.Handle = handle;
    entry.Name = name;
    entry.Phase = phase;
    entry.Instance = Ticker(callback, rate, mode);
    m_Entries[idx].Add(entry);
    return handle;
}

void TickerManager::Unregister(TickerHandle handle)
{
    if (!handle.IsValid())
        return;

    for (size_t p = 0; p < static_cast<size_t>(ETickPhase::Count); ++p)
    {
        auto &list = m_Entries[p];
        for (size_t i = 0; i < list.Num(); ++i)
        {
            if (list[i].Handle.Id == handle.Id)
            {
                list.RemoveAt(i);
                return;
            }
        }
    }
}

void TickerManager::SetEnabled(TickerHandle handle, bool enabled)
{
    if (!handle.IsValid())
        return;

    for (size_t p = 0; p < static_cast<size_t>(ETickPhase::Count); ++p)
    {
        auto &list = m_Entries[p];
        for (size_t i = 0; i < list.Num(); ++i)
        {
            if (list[i].Handle.Id == handle.Id)
            {
                list[i].Instance.SetEnabled(enabled);
                return;
            }
        }
    }
}

void TickerManager::TickPhase(ETickPhase phase, float deltaTime, int maxSubsteps)
{
    const size_t idx = static_cast<size_t>(phase);
    if (idx >= static_cast<size_t>(ETickPhase::Count))
        return;

    auto &list = m_Entries[idx];
    for (size_t i = 0; i < list.Num(); ++i)
    {
        list[i].Instance.Update(deltaTime, maxSubsteps);
    }
}

void TickerManager::Clear()
{
    for (size_t p = 0; p < static_cast<size_t>(ETickPhase::Count); ++p)
    {
        m_Entries[p].Clear();
    }
}

const TEArray<TickerEntry> &TickerManager::GetEntries(ETickPhase phase) const
{
    return m_Entries[static_cast<size_t>(phase)];
}
