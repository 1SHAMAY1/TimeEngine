#pragma once

#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"
#include "Time/Timer.hpp"
#include "EngineTypes/TEString.hpp"

struct TimerEntry
{
    TEString Name;
    float Interval = 1.0f;
    float Remaining = 1.0f;
    bool bRepeat = true;
    bool bActive = true;
    Timer::TimerRef Handle;
};

TE_CLASS(Component, DisplayName = "Timer Component", Category = "Utility", IconKey = "Graph/LatentClockIcon")
class TE_API TimerComponent
{
public:
    GENERATED_BODY(TimerComponent)

    TimerComponent() = default;
    ~TimerComponent();

    void OnDetach();

    void AddTimer(const TEString &name, float interval, bool repeat = true);
    void RemoveTimer(const TEString &name);
    void ResetTimer(const TEString &name);
    void PauseTimer(const TEString &name);
    void ResumeTimer(const TEString &name);
    bool HasTimer(const TEString &name) const;
    void ClearAllTimers();

    const TEArray<TimerEntry> &GetTimers() const { return m_Timers; }

private:
    Timer::TimerRef ScheduleInternal(const TEString &name, float interval, bool repeat);

    TEArray<TimerEntry> m_Timers;
};

