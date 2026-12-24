# AnimatedSpriteComponent

> **What it is:** Plays 2D sprite-sheet frame clips (`AnimationClip`) directly on an entity with playback speed, flipping, and looping/ping-pong controls.  
> **Header:** `Engine/Source/Runtime/Scene/Include/AnimatedSpriteComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `Animated Sprite`

---

## 1. Plain-English Overview

Use **`AnimatedSpriteComponent`** when you want an entity to cycle through frames of a SpriteSheet `.teasset` using lightweight `AnimationClip` definitions—complete with `Play()`, `Pause()`, `Resume()`, and `Stop()`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Current Clip** (`CurrentClipName`) | `TEString` | `"Idle"` | Name of the active `AnimationClip` |
| **Sprite Sheet Path** (`SpriteSheetPath`) | `TEString` | `""` | Path to a SpriteSheet `.teasset` |
| **Sprite Sheet** (`SpriteSheetHandle`) | `AssetHandle` | `0` | Reference to the SpriteSheet `.teasset` |
| **Color** (`Color`) | `TEColor` | `White` | RGBA tint |
| **Playback Speed** (`PlaybackSpeed`) | `float` | `1.0f` | Speed multiplier (`2.0` = double speed) |
| **Auto Play** (`AutoPlay`) | `bool` | `true` | Starts playing automatically |
| **Flip X / Flip Y** (`FlipX`, `FlipY`) | `bool` | `false` | Mirrors the sprite horizontally/vertically |

Each `AnimationClip` stores: `Name`, `AtlasHandle`, `FrameIndices`, `FrameDuration` (default `0.1f`), `Loop` (`true`), and `PingPong` (`false`).

| If you want... | Loop | PingPong | AutoPlay |
|---|---|---|---|
| **Continuous idle/walk** | `true` | `false` | `true` |
| **One-shot attack/explosion** | `false` | `false` | `false` (call `Play()`) |
| **Smooth back-and-forth float** | `true` | `true` | `true` |

---

## 3. Step-by-Step Recipes

### Recipe A: Play a Clip on Spawn
1. Add **`AnimatedSpriteComponent`** to your entity.
2. Assign your SpriteSheet `.teasset` in **Sprite Sheet**.
3. Set **Current Clip** to your clip name (e.g. `"Idle"`).
4. Keep **Auto Play** checked.

### Recipe B: Flip a Character Left/Right
Toggle **`FlipX`** to `true` when facing left and `false` when facing right—no duplicate art required.

---

## 4. Common Mistakes & Troubleshooting

- **Nothing animates.**  
  Check that `AutoPlay` is `true`, `PlaybackSpeed` is `> 0`, and `CurrentClipName` matches a clip added with `AddClip()`.
- **Wrong frames play.**  
  Verify `FrameIndices` in your `AnimationClip` match the sliced frames in your SpriteSheet `.teasset`.
