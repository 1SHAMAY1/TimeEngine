# ProjectileMovementComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/ProjectileMovementComponent.hpp`  
**Display Name:** `Projectile Movement Component`  
**Preset Category:** `Gameplay` (`Projectile Movement`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**ProjectileMovementComponent** moves **bullets, arrows, fireballs, and thrown objects** straight or along a gravity arc, optionally rotating the sprite to face its flight direction and auto-expiring after a set lifespan.

- **When to use it:** Attach to any spawned projectile entity.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Initial Speed** (`InitialSpeed`) | `15.0f` | Faster bullet / slower orb | Higher (`30.0`) or lower (`6.0`) |
| **Gravity Scale** (`GravityScale`) | `0.0f` | Straight laser / bullet | `0.0f` |
| **Gravity Scale** (`GravityScale`) | `0.0f` | Arcing arrow / grenade | `1.0f` (or higher for heavy arc) |
| **Lifespan** (`Lifespan`) | `5.0f` | Auto-destroy sooner | e.g., `2.0f` |
| **Rotation Follows Velocity** (`bRotationFollowsVelocity`) | `true` | Arrows point along their arc | `true` |
| **Flight Direction** (`FlightDirection`) | `{1.0, 0.0}` | Shoot left, up, or diagonal | Normalized direction vector |

---

## 3. Step-by-Step Recipes

### Recipe A: Arcing Arrow
1. Add **Projectile Movement** to your arrow entity.
2. Set `InitialSpeed = 20.0`, `GravityScale = 1.0`, `Lifespan = 4.0`, and `bRotationFollowsVelocity = true`.
3. Set `FlightDirection` to your aim vector when spawning.

---

## 4. Common Mistakes & Troubleshooting

- **Projectile stays floating forever:** Check `Lifespan > 0.0f` so old projectiles clean themselves up.
- **Arrow flies sideways:** Make sure your sprite art faces right (`{1.0, 0.0}`) by default when `bRotationFollowsVelocity = true`.
