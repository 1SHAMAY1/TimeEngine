# AnimationStateMachine2DComponent

> **What it is:** Drives a character's 2D animations using an Animation State Machine `.teasset` with parameters (`Float`, `Int`, `Bool`, `Trigger`).  
> **Header:** `Engine/Source/Runtime/Scene/Include/AnimationStateMachine2DComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `Animation State Machine 2D`

---

## 1. Plain-English Overview

Use **`AnimationStateMachine2DComponent`** for characters or enemies that switch between multiple animations—like `Idle`, `Walk`, `Jump`, and `Attack`—based on gameplay parameters.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **State Machine Asset** (`StateMachineAssetPath`) | `TEString` | `""` | Path to the State Machine `.teasset` |
| **Current State** (`CurrentState`) | `TEString` | `"Idle"` | Name of the active animation state |
| **Playback Speed** (`PlaybackSpeed`) | `float` | `1.0f` | Speed multiplier for all states |
| **Auto Play** (`AutoPlay`) | `bool` | `true` | Runs the state machine automatically |

| Parameter Method | Use it for... | Example |
|---|---|---|
| `SetFloat(name, val)` | Continuous values | `Speed`, `VelocityY` |
| `SetInt(name, val)` | Discrete modes | `ComboStep`, `WeaponType` |
| `SetBool(name, val)` | On/off flags | `IsGrounded`, `IsDead` |
| `SetTrigger(name)` | One-shot events | `Jump`, `Attack`, `Hurt` |

---

## 3. Step-by-Step Recipes

### Recipe A: Wire Up a Player Character
1. Select your `Player` entity.
2. Add **`AnimationStateMachine2DComponent`**.
3. Set **State Machine Asset** to your State Machine `.teasset`.
4. Drive transitions from gameplay code using `SetFloat`, `SetBool`, `SetInt`, or `SetTrigger`.

---

## 4. Common Mistakes & Troubleshooting

- **My character stays stuck in `"Idle"`.**  
  Check that your parameter names in `SetFloat` / `SetBool` / `SetTrigger` match the exact names defined in your State Machine `.teasset`.
- **Nothing plays.**  
  Verify **State Machine Asset** is set and **Auto Play** is `true`.
