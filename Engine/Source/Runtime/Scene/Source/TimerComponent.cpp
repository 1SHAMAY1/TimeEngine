#include "PreRequisites.h"
#include "TimerComponent.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "ECS/ScriptComponent.hpp"

TimerComponent::~TimerComponent() { ClearAllTimers(); }

void TimerComponent::OnDetach() { ClearAllTimers(); }

Timer::TimerRef TimerComponent::ScheduleInternal(const TEString &name, float interval, bool repeat)
{
    return Timer::Set(
        interval,
        [this, name, repeat]()
        {
            if (auto activeScene = SceneManager::Get().GetActiveScene())
            {
                ComponentQuery<ScriptComponent> scQuery(activeScene->GetEntityManager());
                scQuery.ForEach(
                    [&name](EntityID, ScriptComponent &sc)
                    {
                        for (auto &script : sc.Scripts)
                            script.DispatchTimer(name);
                    });
            }
            if (!repeat)
            {
                for (int i = 0; i < (int)m_Timers.size(); ++i)
                {
                    if (m_Timers[i].Name == name)
                    {
                        m_Timers.RemoveAt(i);
                        break;
                    }
                }
            }
        },
        repeat);
}

void TimerComponent::AddTimer(const TEString &name, float interval, bool repeat)
{
    for (auto &timer : m_Timers)
    {
        if (timer.Name == name)
        {
            Timer::Clear(timer.Handle);
            timer.Interval = interval;
            timer.Remaining = interval;
            timer.bRepeat = repeat;
            timer.bActive = true;
            timer.Handle = ScheduleInternal(name, interval, repeat);
            return;
        }
    }

    TimerEntry entry;
    entry.Name = name;
    entry.Interval = interval;
    entry.Remaining = interval;
    entry.bRepeat = repeat;
    entry.bActive = true;
    entry.Handle = ScheduleInternal(name, interval, repeat);
    m_Timers.Add(entry);
}

void TimerComponent::RemoveTimer(const TEString &name)
{
    for (int i = 0; i < (int)m_Timers.size(); ++i)
    {
        if (m_Timers[i].Name == name)
        {
            Timer::Clear(m_Timers[i].Handle);
            m_Timers.RemoveAt(i);
            break;
        }
    }
}

void TimerComponent::ResetTimer(const TEString &name)
{
    for (auto &timer : m_Timers)
    {
        if (timer.Name == name)
        {
            Timer::Clear(timer.Handle);
            timer.Remaining = timer.Interval;
            timer.bActive = true;
            timer.Handle = ScheduleInternal(timer.Name, timer.Interval, timer.bRepeat);
            break;
        }
    }
}

void TimerComponent::PauseTimer(const TEString &name)
{
    for (auto &timer : m_Timers)
    {
        if (timer.Name == name)
        {
            timer.bActive = false;
            Timer::Pause(timer.Handle);
            break;
        }
    }
}

void TimerComponent::ResumeTimer(const TEString &name)
{
    for (auto &timer : m_Timers)
    {
        if (timer.Name == name)
        {
            timer.bActive = true;
            Timer::Resume(timer.Handle);
            break;
        }
    }
}

bool TimerComponent::HasTimer(const TEString &name) const
{
    for (const auto &timer : m_Timers)
    {
        if (timer.Name == name)
            return true;
    }
    return false;
}

void TimerComponent::ClearAllTimers()
{
    for (auto &timer : m_Timers)
    {
        Timer::Clear(timer.Handle);
    }
    m_Timers.Clear();
}
