# FlipBookComponent

> **What it is:** Plays a single FlipBook animation `.teasset` on an entity with playback rate, auto-play, and horizontal/vertical flipping.  
> **Header:** `Engine/Source/Runtime/Scene/Include/FlipBookComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `FlipBook 2D`

---

## 1. Plain-English Overview

Use **`FlipBookComponent`** when you already built a FlipBook animation `.teasset` and simply want to play it on an entity (like a spinning coin, torch flame, or simple animated prop). If you need multiple states with automatic transitions (Idle -> Run -> Jump), use **`AnimationStateMachine2DComponent`** instead.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Animation Asset** (`AnimationAssetPath`) | `TEString` | `""` | Path to the FlipBook `.teasset` |
| **Playback Rate** (`PlaybackRate`) | `float` | `1.0f` | Speed multiplier (`0.5` = half, `2.0` = double) |
| **Auto Play** (`AutoPlay`) | `bool` | `true` | Starts playing as soon as the scene begins |
| **Flip X / Flip Y** (`FlipX`, `FlipY`) | `bool` | `false` | Mirrors the frame horizontally or vertically |

| If you want... | AutoPlay | PlaybackRate | FlipX |
|---|---|---|---|
| **Looping torch or coin** | `true` | `1.0` | `false` |
| **Slow-motion effect** | `true` | `0.25` | `false` |
| **Triggered animation** | `false` (call `Play()`) | `1.0` | `false` |
| **Mirrored facing direction** | `true` | `1.0` | `true` |

---

## 3. Step-by-Step Recipes

### Recipe A: Add a Playing Torch Animation
1. Create an entity named `Torch`.
2. Add **`FlipBookComponent`**.
3. Set **Animation Asset** to your FlipBook `.teasset`.
4. Leave **Auto Play** checked and **Playback Rate** at `1.0`.

### Recipe B: Control Playback from Code
Use `Play()`, `Pause()`, `Resume()`, and `Stop()` (which resets frame and time to `0`).

---

## 4. Common Mistakes & Troubleshooting

- **It stays frozen on frame 0.**  
  Check that **Auto Play** is `true` and **Playback Rate** is not `0`.
- **No animation appears.**  
  Make sure **Animation Asset** points to a valid FlipBook `.teasset`.
