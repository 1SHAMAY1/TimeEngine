# NavigationAgent2DComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/NavigationAgent2DComponent.hpp`  
**Display Name:** `Navigation Agent 2D Component`  
**Preset Category:** `AI` (`Navigation Agent 2D`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**NavigationAgent2DComponent** steers an AI entity along a **2D navigation mesh path** (`NavigationMesh2D`) toward a world position or another entity, with optional obstacle/agent avoidance.

- **When to use it:** Attach to enemies, NPCs, or units that need to walk around walls to reach a target.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Stopping Distance** (`StoppingDistance`) | `8.0f` | Stop closer or farther from target | Lower (`1.5`) or higher (`12.0`) |
| **Path Update Interval** (`PathUpdateInterval`) | `0.25f` | More responsive chasing vs. better performance | `0.1f` (fast) or `0.5f` (cheap) |
| **Avoidance Enabled** (`AvoidanceEnabled`) | `true` | Units steer around each other | `true` |
| **Target Position** (`TargetPosition`) | `{0.0, 0.0}` | Walk to a fixed coordinate | `{x, y}` (or call `SetTarget(worldPos)`) |

**Runtime helpers:** `SetTarget(worldPos)`, `SetTargetEntity(id)`, `StopNavigation()`, `IsNavigating()`, `HasReachedTarget()`, `GetCurrentPath()`.

---

## 3. Step-by-Step Recipes

### Recipe A: Enemy Chasing the Player
1. Add **Navigation Agent 2D** to your enemy entity.
2. Set `StoppingDistance = 1.5`, `PathUpdateInterval = 0.25`, and `AvoidanceEnabled = true`.
3. Call `SetTargetEntity(playerID)` from your AI script or `StateTreeComponent`.

---

## 4. Common Mistakes & Troubleshooting

- **Enemy stops too far away:** Lower `StoppingDistance` (default is `8.0f`, which can be large depending on your world scale).
- **Enemy doesn't move at all:** Ensure a `NavigationMesh2D` covers both the enemy and target positions, and that `SetTarget` or `SetTargetEntity` was called.
