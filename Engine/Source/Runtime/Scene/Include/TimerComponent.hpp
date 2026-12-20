#pragma once

#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"
#include "TComponent.hpp"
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

TE_CLASS()
class TE_API TimerComponent : public TComponent
{
public:
    TimerComponent() = default;
    virtual ~TimerComponent() override;

    virtual void OnDetach() override;

    void AddTimer(const TEString &name, float interval, bool repeat = true);
    void RemoveTimer(const TEString &name);
    void ResetTimer(const TEString &name);
    void PauseTimer(const TEString &name);
    void ResumeTimer(const TEString &name);
    bool HasTimer(const TEString &name) const;
    void ClearAllTimers();

    const TEArray<TimerEntry> &GetTimers() const { return m_Timers; }

    inline static const TEString StaticClassName = "TimerComponent";
    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    Timer::TimerRef ScheduleInternal(const TEString &name, float interval, bool repeat);

    TEArray<TimerEntry> m_Timers;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(TimerComponent, "Timer Component")
TE_REGISTER_PRESET(TimerPreset, "Timer Component", "Utility",
                  [](EntityID id, EntityManager *em) { em->AddComponent<TimerComponent>(id); })
#endif
