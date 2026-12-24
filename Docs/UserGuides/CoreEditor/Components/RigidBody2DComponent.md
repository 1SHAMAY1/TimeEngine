# RigidBody2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Physics & Collisions** (`RigidBody 2D`)

---

## 1. Plain-English Overview

**RigidBody2DComponent** gives an entity **2D physics simulation** — gravity, velocity, bouncing, damping, rotation, and collisions. It emits `CollisionEvent` notifications to scripts when it collides with other bodies.

**When to use it:**
- Falling crates, bouncing balls, swinging props, moving platforms (Kinematic), or immovable walls (Static).

**What it connects to:**
- **PhysicsWorld**: Syncs transform back and forth via `SyncToPhysics` / `SyncFromPhysics`.
- **TScript Events**: Emits `TScriptEventType::CollisionEvent`.
- **StaticBody2DComponent**: Automatically pairs with this component in `Static` mode.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Body Type** (`BodyType`) | `int` (`ERigidBodyType2D`) | `2` (`Dynamic`) | `0` = Static, `1` = Kinematic, `2` = Dynamic. |
| **Mass** | `float` | `1.0` | How heavy the object is (`0.0` for Static bodies). |
| **Gravity Scale** (`GravityScale`) | `float` | `1.0` | Multiplier for gravity (`0.0` = floating, `1.0` = normal, `2.0` = heavy). |
| **Linear Damping** (`LinearDamping`) | `float` | `0.0` | Air resistance slowing linear movement. |
| **Angular Damping** (`AngularDamping`) | `float` | `0.01` | Resistance slowing spin/rotation. |
| **Restitution** | `float` | `0.5` | Bounciness (`0.0` = no bounce, `1.0` = very bouncy). |
| **Fixed Rotation** (`FixedRotation`) | `bool` | `false` | Locks the body from spinning on collision. |

### "If You Want X, Set A = ..., B = ..."

| If you want... | Body Type | Mass | Gravity Scale | Restitution | Fixed Rotation |
|---|---|---|---|---|---|
| **Immovable wall / floor** | `Static` (`0`) | `0.0` | `0.0` | `0.0`–`0.2` | `true` |
| **Moving platform (scripted)** | `Kinematic` (`1`) | `1.0` | `0.0` | `0.0` | `true` |
| **Falling crate** | `Dynamic` (`2`) | `1.0`–`5.0` | `1.0` | `0.1` | `false` |
| **Bouncy ball** | `Dynamic` (`2`) | `1.0` | `1.0` | `0.9`–`1.0` | `false` |
| **Top-down sliding object** | `Dynamic` (`2`) | `1.0` | `0.0` | `0.2` | `true` |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Bouncy Ball
1. Add **RigidBody 2D** (`RigidBody2DComponent`) to your ball entity.
2. Keep **Body Type** = `Dynamic` (`2`), **Mass** = `1.0`, **Gravity Scale** = `1.0`.
3. Set **Restitution** to `0.9`.
4. Add a collision shape and hit Play.

### Recipe B: Create a Top-Down Physics Crate (No Gravity)
1. Add **RigidBody 2D**.
2. Set **Gravity Scale** to `0.0`.
3. Set **Linear Damping** to `3.0` so it slows down naturally when pushed.
4. Check **Fixed Rotation** if you don't want it to spin.

---

## 4. Common Mistakes & Troubleshooting

- **My dynamic body falls in a top-down game:**
  - Set **Gravity Scale** to `0.0`.
- **My body doesn't move when pushed by impulses/forces:**
  - Check that **Body Type** is `Dynamic` (`2`), not `Static` (`0`) or `Kinematic` (`1`).
- **A sleeping body didn't wake up:**
  - Call `WakeBody()` or `WakeTouching()` after changing static geometry underneath it.
