# PlayerMovementComponent2D Guide

**Header:** `Engine/Source/Runtime/Scene/Include/PlayerMovementComponent2D.hpp`  
**Display Name:** `Player Movement 2D Component`  
**Preset Category:** `Gameplay` (`Player Movement 2D`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**PlayerMovementComponent2D** drives **2D character movement** using swappable **MovementMode** assets (`.teasset`) such as `Walk`, `Dash`, or `Swim`. It handles acceleration, friction, jumping, grounded checks, and deterministic per-tick movement updates.

- **When to use it:** Attach to any 2D playable character entity.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Default Movement Mode** (`DefaultMovementMode`) | `"Walk"` | Starting movement behavior | Exact name of a registered mode |
| **Active Movement Mode** (`ActiveMovementMode`) | `"Walk"` | Currently running mode | Updated automatically by `SetMovementMode(name)` |
| **Acceleration** (`Acceleration`) | `30.0f` | Snappier vs. heavier starts | Higher (`50.0`) or lower (`12.0`) |
| **Friction** (`Friction`) | `12.0f` | Quick stops vs. slippery ice | Higher (`25.0`) or lower (`2.0`) |
| **Jump Force** (`JumpForce`) | `10.0f` | Higher or lower jumps | Higher (`14.0`) or lower (`7.0`) |
| **Is Grounded** (`bIsGrounded`) | `false` | Allow jumping | Set `true` when standing on ground |

---

## 3. Step-by-Step Recipes

### Recipe A: Snappy 2D Platformer Movement
1. Add **Player Movement 2D** to your player entity.
2. Set `Acceleration = 45.0`, `Friction = 20.0`, `JumpForce = 12.0`.
3. Feed input each tick with `AddInputVector(input)` and call `Jump()` when the jump action fires.

---

## 4. Common Mistakes & Troubleshooting

- **`Jump()` does nothing:** Make sure `bIsGrounded` is set to `true` when the character touches the ground.
- **Switching modes does nothing:** Confirm the target mode name is registered via `RegisterMovementMode(name, mode)` and spelled with exact case.
