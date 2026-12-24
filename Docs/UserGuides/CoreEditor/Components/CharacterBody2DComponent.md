# CharacterBody2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Physics & Collisions** (`Character Body 2D`)

---

## 1. Plain-English Overview

**CharacterBody2DComponent** is built specifically for **player and NPC characters** that need crisp, responsive platformer or top-down movement using `MoveAndSlide` — without tumbling or bouncing uncontrollably like a physics crate.

**When to use it:**
- Platformer players, enemies, and NPCs that need reliable floor/wall/ceiling detection (`IsOnFloor()`, `IsOnWall()`, `IsOnCeiling()`).

**What it connects to:**
- **MovementComponentBase**: Inherits base movement utilities.
- **PhysicsWorld**: Resolves sliding collisions via `MoveAndSlide(dt, physicsWorld)`.
- **TScript Events**: Emits `TScriptEventType::CollisionEvent`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Max Speed** (`MaxSpeed`) | `float` | `300.0` | Maximum movement speed. |
| **Gravity** | `float` | `980.0` | Downward pull applied to the character (`0.0` for top-down games). |
| **Max Slope Angle** (`MaxSlopeAngle`) | `float` | `45.0` | Steepest angle (degrees) still treated as walkable floor. |
| **Step Height** (`StepHeight`) | `float` | `10.0` | Maximum small ledge height the character can step up automatically. |
| **Floor Snap Length** (`FloorSnapLength`) | `float` | `8.0` | Distance to snap downward onto slopes so the character doesn't hop. |

| If you want... | Max Speed | Gravity | Max Slope Angle | Step Height | Floor Snap Length |
|---|---|---|---|---|---|
| **Side-scrolling platformer** | `300.0` | `980.0` | `45.0` | `10.0` | `8.0` |
| **Top-down RPG / action game** | `200.0`–`300.0` | `0.0` | `45.0` | `0.0` | `0.0` |
| **Heavy slow boss / mech** | `120.0` | `1200.0` | `30.0` | `16.0` | `12.0` |

---

## 3. Step-by-Step Recipes

### Recipe A: Set Up a Platformer Character
1. Add **Character Body 2D** (`CharacterBody2DComponent`) to your player entity.
2. Keep **Max Speed** = `300.0`, **Gravity** = `980.0`, **Max Slope Angle** = `45.0`.
3. In your movement script, set `Velocity` based on player input and call `MoveAndSlide(dt)`.
4. Check `IsOnFloor()` before allowing jumps.

### Recipe B: Convert to Top-Down Movement
1. Set **Gravity** to `0.0`.
2. Set **Step Height** and **Floor Snap Length** to `0.0`.

---

## 4. Common Mistakes & Troubleshooting

- **`IsOnFloor()` flickers on slopes:**
  - Increase **Floor Snap Length** slightly (e.g., from `8.0` to `12.0`) and ensure the slope is less than **Max Slope Angle**.
- **Character falls downward in a top-down game:**
  - Set **Gravity** to `0.0`.
