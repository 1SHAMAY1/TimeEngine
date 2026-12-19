# Core Time Subsystem Architecture

The Core Time subsystem in TimeEngine provides frame timing, repeating tick counters (`Ticker`), and static delayed/looping timer callbacks (`Timer`).

> [!NOTE]
> In short, think of the **Time Subsystem** as the engine's internal clock and stopwatch: `Timer` allows scheduling tasks after $N$ seconds or frames (like delayed explosions or looping spawners), while `Ticker` acts as a metronome triggering periodic callbacks at fixed time rates.

---

## Component Overview

1. **[`TE::Timer`](Timer.hpp)**: Static manager for scheduling delayed or looping callbacks based on elapsed time or frame counts.
2. **[`TE::Ticker`](Ticker.hpp)**: Class instance managing interval-based tick callbacks with accumulators.

---

## Subsystem Architecture & Execution Rules

### 1. `TE::Timer` (Delayed & Frame-based Scheduling)

#### `Timer::Set(duration, callback, loop)`
- **When Used**: Schedule a callback after $X$ seconds (e.g. despawning a projectile after 3.0 seconds, or firing a repeating status effect every 1.0s).
- **When NOT to use**: Do NOT use for per-frame physics accumulation.

```cpp
// Schedule a looping timer every 2.0 seconds
auto ref = TE::Timer::Set(2.0f, []() {
    TE_CORE_INFO("Enemy spawned!");
}, true);
```

#### `Timer::SetFrames(frameCount, callback, loop)` & `Timer::NextFrame(callback)`
- **When Used**: Schedule work to execute after $N$ engine update frames or defer execution to the next frame.

```cpp
// Defer UI refresh to next frame after scene graph changes
TE::Timer::NextFrame([]() {
    RefreshHierarchyUI();
});
```

#### `Timer::Clear(ref)`
- **When Used**: Cancel an active timer before it triggers.

```cpp
TE::Timer::Clear(myTimerRef);
```

#### `Timer::Update(deltaTime)`
- **When Used**: Called internally once per frame inside `Application::Run()` update loop to progress all active timers.

---

#### `Timer::Pause(ref)`, `Timer::Resume(ref)`, `Timer::IsActive(ref)` & `Timer::Shutdown()`
- **When Used**: Pause, resume, or query an active timer handle. `Timer::Shutdown()` is called during `Application` shutdown to release all active timers. `TimerComponent` delegates its scheduling, pausing, resuming, and cleanup directly to `Timer`.

---

### 2. `Ticker` & `TickerManager` (Unified Ticking Framework)

`Ticker` is the engine's reusable ticking framework supporting three modes (`ETickMode`):
- **`PerFrame`**: Fires every frame with frame `dt` (`rate == 0.0f`).
- **`RateLimited`**: Fires when `m_Elapsed >= m_Rate` (e.g., `0.1f` for 10 Hz AI/navigation updates).
- **`FixedStep`**: Drift-free fixed-timestep accumulator (`UpdateFixed(dt, maxSubsteps = 8)`) that subtracts `m_Rate` per substep and clamps excess backlog to prevent spiral of death.

`TickerManager` organizes ticks into ordered `ETickPhase` buckets:
`Input` → `PrePhysics` → `FixedPhysics` → `PostPhysics` → `Logic` → `PostLogic` → `Render`.

Use `TE_REGISTER_TICKER(Name, Phase, Mode, Rate, Func)` to auto-register engine-wide ticker callbacks.

```cpp
// Create a deterministic 60 Hz fixed-step ticker
Ticker fixedTicker([](float& fixedDt, float total) {
    // Fixed update logic (physics, network tick)
}, 1.0f / 60.0f, ETickMode::FixedStep);

// Update inside runtime loop
fixedTicker.UpdateFixed(dt, 8);
```
