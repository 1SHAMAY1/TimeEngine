# AmbientLightComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/AmbientLightComponent.hpp`  
**Display Name:** `Ambient Light Component`  
**Preset Category:** `Lights` (`Ambient Light`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**AmbientLightComponent** sets the **base background lighting gradient** for your scene using three colors: **Sky**, **Horizon**, and **Ground**. It keeps unlit areas from turning pitch black and instantly sets the mood (sunny day, sunset, midnight cave).

- **When to use it:** Add one per scene to establish overall ambient mood and brightness.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Sky Color** (`SkyColor`) | `{0.05, 0.05, 0.07, 1.0}` | Bright daytime sky / dark night | Light blue / deep navy |
| **Horizon Color** (`HorizonColor`) | `{0.12, 0.12, 0.15, 1.0}` | Warm sunset glow | Soft orange/pink |
| **Ground Color** (`GroundColor`) | `{0.04, 0.03, 0.02, 1.0}` | Grassy/earthy bounce | Muted green or brown |
| **Intensity** (`Intensity`) | `1.0f` | Brighter or darker overall ambient | Higher (`1.5`) or lower (`0.3`) |
| **Horizon Height** (`HorizonHeight`) | `0.5f` | Raise/lower the horizon line | `0.0` to `1.0` |
| **Horizon Spread** (`HorizonSpread`) | `0.2f` | Sharper vs. softer gradient blend | Lower (`0.05`) or higher (`0.5`) |

---

## 3. Step-by-Step Recipes

### Recipe A: Moody Night Cave
1. Add the **Ambient Light** preset (`Lights` category).
2. Keep `SkyColor = {0.03, 0.04, 0.08, 1.0}`, `HorizonColor = {0.05, 0.06, 0.10, 1.0}`, `GroundColor = {0.02, 0.02, 0.03, 1.0}`.
3. Lower `Intensity` to `0.5` so your `LightComponent` torches pop brightly.

---

## 4. Common Mistakes & Troubleshooting

- **Scene looks completely black:** Increase `Intensity` or brighten `SkyColor` / `HorizonColor` / `GroundColor`.
