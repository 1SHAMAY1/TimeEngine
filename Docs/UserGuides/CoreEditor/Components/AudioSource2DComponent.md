# AudioSource2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Audio** (`Audio Source 2D`)

---

## 1. Plain-English Overview

**AudioSource2DComponent** plays a sound effect, music track, or ambient loop from an entity in your scene. It supports both flat 2D playback (like UI or music) and distance-based **2D Spatial Audio** (so sounds get quieter as you walk away).

**When to use it:**
- Attaching footsteps, campfires, waterfalls, dialogue, or background music to entities in your scene.

**What it connects to:**
- **Audio Assets (`.teasset`)**: Point `ClipPath` to your audio `.teasset` (or raw audio file).
- **AudioBus (`BusName`)**: Routes playback through a mixer bus such as `SFX`, `Music`, or `VO` (defaults to `SFX`).
- **AudioListenerComponent**: Defines where the player's "ears" are for spatial distance attenuation.
- **AudioEngine**: Handles `Play()`, `Stop()`, `Pause()`, `Resume()`, and `IsPlaying()`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Audio Clip Path** (`ClipPath`) | `TEString` | `""` | Path to the audio `.teasset` or sound file to play. |
| **Audio Bus** (`BusName`) | `TEString` | `"SFX"` | Mixer bus name this source routes into. |
| **Volume** | `float` | `1.0` | Loudness multiplier for this source. |
| **Pitch** | `float` | `1.0` | Pitch/speed multiplier for this source. |
| **Pan** | `float` | `0.0` | Left/right stereo balance (`-1.0` left, `0.0` center, `1.0` right). |
| **Loop** | `bool` | `false` | Repeats continuously until stopped. |
| **Play On Start** (`PlayOnStart`) | `bool` | `false` | Automatically begins playing when the scene starts. |
| **2D Spatial Audio** (`Spatial`) | `bool` | `true` | Attenuates volume based on distance to the active `AudioListenerComponent`. |
| **Min Distance** (`MinDistance`) | `float` | `1.0` | Distance inside which the sound plays at full volume. |
| **Max Distance** (`MaxDistance`) | `float` | `50.0` | Distance beyond which the sound fades to quiet/minimum. |
| **Roll-Off Factor** (`RollOff`) | `float` | `1.0` | How quickly volume drops off between `MinDistance` and `MaxDistance`. |

### "If You Want X, Set A = ..., B = ..."

| If you want... | Bus Name | Loop | Play On Start | Spatial | Min / Max Distance |
|---|---|---|---|---|---|
| **Background music** | `"Music"` | `true` | `true` | `false` | *(ignored)* |
| **Looping campfire / waterfall** | `"SFX"` | `true` | `true` | `true` | `5.0` / `40.0` |
| **One-shot sound (triggered by script)** | `"SFX"` | `false` | `false` | `true` | `1.0` / `50.0` |
| **Flat 2D UI sound** | `"UI"` / `"SFX"` | `false` | `false` | `false` | *(ignored)* |

---

## 3. Step-by-Step Recipes

### Recipe A: Add Looping 2D Spatial Ambience (e.g., Campfire)
1. Add **Audio Source 2D** (`AudioSource2DComponent`) to your campfire entity.
2. Set **Audio Clip Path** to your crackling fire `.teasset`.
3. Check **Loop**, **Play On Start**, and **2D Spatial Audio**.
4. Set **Min Distance** = `5.0`, **Max Distance** = `40.0`, **Roll-Off Factor** = `1.0`.
5. Make sure your camera or player has an active [AudioListenerComponent](AudioListenerComponent.md).

### Recipe B: Add Flat Background Music
1. Add **Audio Source 2D** to a scene manager entity.
2. Set **Audio Bus** to `"Music"`.
3. Check **Loop** and **Play On Start**, and **uncheck** **2D Spatial Audio**.

---

## 4. Common Mistakes & Troubleshooting

- **I hear no sound at all:**
  - Make sure **Audio Clip Path** is non-empty and valid, **Volume** is above `0.0`, and either **Play On Start** is checked or your script calls `Play()`.
- **Spatial sound fades out too quickly or never changes with distance:**
  - Verify **2D Spatial Audio** is checked, tune **Min Distance** / **Max Distance**, and confirm there is an active [AudioListenerComponent](AudioListenerComponent.md) in the scene.
