# RotationComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/RotationComponent.hpp`  
> **Category:** Gameplay (inherits `MovementComponentBase`)

---

## 1. Plain-English Overview

`RotationComponent` spins an entity automatically every frame—ideal for coins, gears, windmills, floating pickups, or spinning hazards.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `RotationSpeed` | `float` | `90.0f` | Rotation speed in degrees per second |
| `TargetAngle` | `float` | `0.0f` | Target angle when rotating toward a specific orientation |
| `bAutoRotate` | `bool` | `true` | Automatically spins continuously when enabled |

| If You Want... | Set... |
| :--- | :--- |
| Continuous clockwise spin | `bAutoRotate = true`, `RotationSpeed = 90.0f` |
| Reverse spin direction | Use a negative `RotationSpeed` (e.g., `-90.0f`) |
| Pause spinning without removing the component | `bAutoRotate = false` |

---

## 3. Step-by-Step Recipes

### Make a Spinning Coin
1. Add `SpriteComponent` (with your `.teasset` coin sprite) to an entity.
2. Add **`RotationComponent`**.
3. Leave `bAutoRotate = true` and tune `RotationSpeed` (for example, `120.0f`).

---

## 4. Common Mistakes & Troubleshooting

- **Entity isn't spinning:** Check that `bAutoRotate` is `true` and `RotationSpeed` is not `0`.
