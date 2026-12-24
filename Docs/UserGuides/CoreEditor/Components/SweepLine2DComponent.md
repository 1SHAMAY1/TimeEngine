# SweepLine2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Physics & Spatial Query** (`Sweep Line 2D`)

---

## 1. Plain-English Overview

**SweepLine2DComponent** casts a straight 2D line/ray outward from your entity to detect the first obstacle in a given direction — like a laser sensor, ground check, or line-of-sight probe.

**When to use it:**
- Checking if there is a floor directly below a character or enemy.
- Detecting walls, ledges, or targets ahead of an entity.

**What it connects to:**
- **Scene / Spatial Query**: Runs `PerformSweep(Scene *scene)` and stores the outcome in `HitResult` (`TESpatialHitResult`).
- **Renderer2D**: Optionally renders a debug line when `DrawDebug` is enabled.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Direction** | `TEVector2` | `(0.0, 1.0)` | Which direction the sweep line points. |
| **Length** | `float` | `100.0` | How far the sweep reaches from the entity. |
| **Enabled** | `bool` | `true` | Enables or disables sweeping during `Tick`. |
| **Draw Debug** (`DrawDebug`) | `bool` | `true` | Draws a visible debug line in the viewport/game. |

| If you want... | Direction | Length | Enabled | Draw Debug |
|---|---|---|---|---|
| **Ground check below an entity** | `(0.0, -1.0)` | `10.0`–`50.0` | `true` | `true` (dev) / `false` (ship) |
| **Forward line-of-sight sensor** | `(1.0, 0.0)` | `100.0`–`300.0` | `true` | `true` (dev) / `false` (ship) |
| **Disable sensor temporarily** | *(any)* | *(any)* | `false` | `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Set Up a Forward Obstacle Sensor
1. Add **Sweep Line 2D** (`SweepLine2DComponent`) to your entity.
2. Set **Direction** to `(1.0, 0.0)` and **Length** to `120.0`.
3. Leave **Enabled** and **Draw Debug** checked while testing.
4. Read `HitResult` in gameplay logic to react when the sweep hits something.

---

## 4. Common Mistakes & Troubleshooting

- **I can't see the sweep line while debugging:**
  - Make sure **Draw Debug** is checked and **Length** is large enough to be visible at your camera zoom.
- **No hits are reported:**
  - Check **Enabled = true**, verify **Direction** points toward the target collider, and increase **Length**.
