# AudioListenerComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Audio** (`Audio Listener`)

---

## 1. Plain-English Overview

**AudioListenerComponent** acts as the **player's ears** in the scene. Spatial sounds (`AudioSource2DComponent` with `Spatial = true`) measure their distance from the active listener to decide how loud they should sound.

**When to use it:**
- Put **one** active `AudioListenerComponent` on your main camera or player entity so 2D spatial audio works properly.

**What it connects to:**
- **AudioSource2DComponent**: Uses the listener's world position for distance attenuation.
- **AudioEngine**: Tracks the active listener during `Tick`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Active Listener** (`Active`) | `bool` | `true` | Marks this listener as the active ears for the scene. |

| If you want... | Active |
|---|---|
| **Normal single-camera game** | `true` on the main camera/player entity |
| **Switch cameras during a cutscene** | Set `Active = false` on the old camera and `Active = true` on the new camera |

---

## 3. Step-by-Step Recipes

### Recipe A: Attach Ears to Your Player or Camera
1. Select your main camera (or player) entity in the Scene Hierarchy.
2. Add **Audio Listener** (`AudioListenerComponent`).
3. Leave **Active Listener** checked (`true`).

---

## 4. Common Mistakes & Troubleshooting

- **Spatial sounds always sound far away or don't follow the player:**
  - Check that your player/camera has an `AudioListenerComponent` with **Active Listener** set to `true`.
