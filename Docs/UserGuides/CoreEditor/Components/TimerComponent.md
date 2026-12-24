# TimerComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/TimerComponent.hpp`  
> **Category:** Utility

---

## 1. Plain-English Overview

`TimerComponent` lets an entity manage **named repeating or one-shot timers** without writing manual frame delta accumulators.

---

## 2. Properties & Permutation Matrix

Each `TimerEntry` stores:

| Field | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `Name` | `TEString` | `""` | Unique timer identifier |
| `Interval` | `float` | `1.0f` | Duration in seconds |
| `Remaining` | `float` | `1.0f` | Time left before triggering |
| `bRepeat` | `bool` | `true` | Repeats automatically if `true`; fires once if `false` |
| `bActive` | `bool` | `true` | Whether the timer is currently ticking |

| If You Want... | Call... |
| :--- | :--- |
| A repeating spawner every 2 seconds | `AddTimer("Spawn", 2.0f, true)` |
| A one-shot cooldown of 0.5 seconds | `AddTimer("Cooldown", 0.5f, false)` |
| Pause/resume during gameplay | `PauseTimer("Spawn")` / `ResumeTimer("Spawn")` |
| Clean up everything | `ClearAllTimers()` |

---

## 3. Step-by-Step Recipes

### Add a Simple Cooldown Timer
1. Add **`TimerComponent`** to your entity.
2. In code/script, call `AddTimer("FireCooldown", 0.5f, false)`.
3. Use `ResetTimer("FireCooldown")` when restarting the cooldown, or `RemoveTimer("FireCooldown")` when done.

---

## 4. Common Mistakes & Troubleshooting

- **Timer stops running after entity removal:** Timers are automatically cleaned up in `OnDetach()` and the destructor.
