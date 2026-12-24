# LightComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/LightComponent.hpp`  
**Display Name:** `Light Component`  
**Preset Category:** `Lights` (`Point Light`, `Spot Light`, `Line Light`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**LightComponent** adds a dynamic 2D **Point**, **Spot**, or **Line** light to your scene. It supports color, intensity, radius, falloff exponent, spotlight inner/outer cone angles, and line light length/width.

- **When to use it:** For torches, lamps, flashlights, neon tubes, and glowing pickups.

---

## 2. Properties & Permutation Matrix

### A. Light Types (`TELightType`)
| If you want... | Set `Type` / Preset to... | Key Properties |
|---|---|---|
| **Torch / lamp (all directions)** | `Point` (`Point Light`) | `Color`, `Intensity` (`1.0`), `Radius` (`5.0`), `FalloffExponent` (`2.0`) |
| **Flashlight / cone** | `Spot` (`Spot Light`) | `Direction` (`{0, -1}`), `InnerAngle` (`15.0°`), `OuterAngle` (`30.0°`) |
| **Neon bar / laser beam** | `Line` (`Line Light`) | `LineOffset` (`{0, 2}`), `Width` (`0.5`), `Radius`, `Color`, `Intensity` |

### B. All Properties & Defaults
- `Intensity`: `1.0f`
- `Color`: `TEColor::White()`
- `Radius`: `5.0f`
- `InnerAngle`: `15.0f`
- `OuterAngle`: `30.0f`
- `Direction`: `{0.0, -1.0}`
- `LineOffset`: `{0.0, 2.0}`
- `Width`: `0.5f`
- `FalloffExponent`: `2.0f`

---

## 3. Step-by-Step Recipes

### Recipe A: Warm Torch (Point Light)
1. Add the **Point Light** preset (`Lights` category).
2. Set `Color` to warm orange, `Intensity = 1.5`, `Radius = 8.0`, and `FalloffExponent = 2.0`.

### Recipe B: Flashlight Cone (Spot Light)
1. Add the **Spot Light** preset (`Lights` category).
2. Set `InnerAngle = 15.0`, `OuterAngle = 35.0`, `Radius = 10.0`, and aim `Direction`.

---

## 4. Common Mistakes & Troubleshooting

- **Spot light doesn't show a cone:** Make sure `OuterAngle` is larger than `InnerAngle`.
- **Light edge looks too harsh:** Lower `FalloffExponent` slightly (e.g., from `2.0` to `1.2`) and increase `Radius`.
