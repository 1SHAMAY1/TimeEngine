#include "PreRequisites.h"
#include "Time/Timer.hpp"

Timer::TimerRef Timer::Set(float duration, Callback callback, bool loop)
{
    TEString id = "timer_" + TEString::FromInt(++s_Counter);
    s_Timers[id] = {callback, duration, duration, loop, false, 0, false};
    return {id};
}

Timer::TimerRef Timer::SetFrames(int frameCount, Callback callback, bool loop)
{
    TEString id = "timer_" + TEString::FromInt(++s_Counter);
    s_Timers[id] = {callback, 0.0f, static_cast<float>(frameCount), loop, true, frameCount, false};
    return {id};
}

Timer::TimerRef Timer::NextFrame(Callback callback) { return SetFrames(1, callback, false); }

void Timer::Clear(const TimerRef &ref) { s_Timers.erase(ref.id); }

void Timer::Pause(const TimerRef &ref)
{
    if (s_Timers.Contains(ref.id))
        s_Timers[ref.id].paused = true;
}

void Timer::Resume(const TimerRef &ref)
{
    if (s_Timers.Contains(ref.id))
        s_Timers[ref.id].paused = false;
}

bool Timer::IsActive(const TimerRef &ref)
{
    return s_Timers.Contains(ref.id) && !s_Timers[ref.id].paused;
}

void Timer::Update(float deltaTime)
{
    // Snapshot keys so callbacks can safely call Timer::Set / Timer::Clear
    TEArray<TEString> keys;
    keys.Reserve(s_Timers.size());
    for (auto &pair : s_Timers)
    {
        keys.Add(pair.first);
    }

    TEArray<TEString> toRemove;

    for (size_t i = 0; i < keys.Num(); ++i)
    {
        const TEString &id = keys[i];
        if (!s_Timers.Contains(id))
            continue;

        auto &data = s_Timers[id];
        if (data.paused)
            continue;

        if (data.frameMode)
        {
            data.framesRemaining--;
            if (data.framesRemaining <= 0)
            {
                Callback cb = data.callback;
                if (data.loop)
                    data.framesRemaining = static_cast<int>(data.original);
                else
                    toRemove.Add(id);

                if (cb)
                    cb();
            }
        }
        else
        {
            data.remaining -= deltaTime;
            if (data.remaining <= 0.0f)
            {
                Callback cb = data.callback;
                if (data.loop)
                {
                    data.remaining += data.original;
                    if (data.remaining <= 0.0f)
                        data.remaining = data.original;
                }
                else
                {
                    toRemove.Add(id);
                }

                if (cb)
                    cb();
            }
        }
    }

    for (size_t i = 0; i < toRemove.Num(); ++i)
        s_Timers.erase(toRemove[i]);
}

void Timer::Shutdown() { s_Timers.clear(); }
