# PlayerCameraComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/PlayerCameraComponent.hpp`  
**Display Name:** `Camera Component`  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**PlayerCameraComponent** is the **camera lens** for your game. It supports smooth following, deadzones, pixel-perfect snapping, level bounds clamping, orthographic/perspective projection, and **three built-in screen shake modes** (trauma shake, continuous harmonic shake, and directional recoil deflection).

- **When to use it:** Attach to your player or a dedicated camera rig entity.

---

## 2. Properties & Permutation Matrix

| If you want... | Set these properties... | Default |
|---|---|---|
| **Smooth player follow** | `bFollowOwner = true`, `SmoothSpeed = 8.0`, `FollowOffset = {0, 0}` | On |
| **2D orthographic view** | `bPerspective = false`, `OrthographicSize = 5.0` | `false`, `5.0` |
| **3D perspective view** | `bPerspective = true`, `FOV = 60.0`, `NearClip = 0.1`, `FarClip = 1000.0` | `FOV 60°` |
| **Ignore tiny player jitter** | `bUseDeadzone = true`, `DeadzoneSize = {2.0, 2.0}` | Off |
| **Crisp retro pixel art** | `bPixelPerfect = true`, `PixelsPerUnit = 16.0` | Off |
| **Stop camera at level edges** | `bClampToBounds = true`, `MinBounds = {-100, -100}`, `MaxBounds = {100, 100}` | Off |
| **Punchy impact screen shake** | Call `AddTrauma(amount)`; tune `TraumaDecayRate` (`1.2`), `MaxShakeOffset` (`1.5`), `MaxShakeRotationDegrees` (`5.0`) | Ready |
| **Earthquake / rumble shake** | Call `TriggerShake(intensity, duration, frequency)` | Ready |
| **Weapon recoil kickback** | Call `Deflect(deflectionVector, recoverySpeed)` | Ready |

---

## 3. Step-by-Step Recipes

### Recipe A: Retro Pixel-Perfect Platformer Camera
1. Attach **PlayerCameraComponent** to your player.
2. Keep `bPerspective = false`, set `OrthographicSize = 6.0`.
3. Enable `bPixelPerfect = true` and set `PixelsPerUnit = 16.0` (matching your sprites).
4. Enable `bClampToBounds = true` and set `MinBounds` / `MaxBounds` to your level edges.

---

## 4. Common Mistakes & Troubleshooting

- **Camera feels laggy:** Increase `SmoothSpeed` (e.g., from `8.0` to `15.0`).
- **Camera stops moving near walls:** Check `bClampToBounds`, `MinBounds`, and `MaxBounds`.
- **Sprites shimmer when moving in pixel art games:** Turn on `bPixelPerfect = true` and match `PixelsPerUnit` to your art.
