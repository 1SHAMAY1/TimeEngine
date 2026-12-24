# ParallaxComponent

> **What it is:** Makes background layers scroll at a different speed than the camera (with optional auto-scroll and infinite wrapping) to create 2D depth.  
> **Header:** `Engine/Source/Runtime/Scene/Include/ParallaxComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `Parallax Layer`

---

## 1. Plain-English Overview

Use **`ParallaxComponent`** on sky, mountain, cloud, or foreground layers so far-away backgrounds move slower than the player—creating a rich sense of depth in side-scrollers and top-down games.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Scroll Factor** (`ScrollFactor`) | `TEVector2` | `(0.5, 0.5)` | `0.0` = locked to camera (sky), `1.0` = moves with world |
| **Auto Scroll Speed** (`AutoScrollSpeed`) | `TEVector2` | `(0.0, 0.0)` | Constant drift speed (great for clouds/water) |
| **Infinite Repeat X / Y** | `bool` | `false` | Wraps position modulo `RepeatBounds` |
| **Repeat Bounds Size** (`RepeatBounds`) | `TEVector2` | `(100, 100)` | Wrap distance when infinite repeat is enabled |

| If you want... | ScrollFactor | AutoScrollSpeed | Infinite Repeat X |
|---|---|---|---|
| **Distant mountains** | `(0.2, 0.1)` | `(0, 0)` | `true` |
| **Drifting clouds** | `(0.3, 0.0)` | `(1.5, 0)` | `true` |
| **Midground trees** | `(0.6, 0.5)` | `(0, 0)` | `true` |
| **Locked static sky** | `(0.0, 0.0)` | `(0, 0)` | `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Add Drifting Parallax Clouds
1. Create an entity named `Clouds` with a **`SpriteComponent`**.
2. Add **`ParallaxComponent`**.
3. Set **Scroll Factor** to `(0.3, 0.0)`, **Auto Scroll Speed** to `(1.5, 0.0)`, and check **Infinite Repeat X**.
4. Set **Repeat Bounds Size** to match your repeating texture width.

---

## 4. Common Mistakes & Troubleshooting

- **My layer doesn't seem to wrap.**  
  Make sure **Infinite Repeat X** (or **Y**) is checked and **Repeat Bounds Size** is greater than `0`.
