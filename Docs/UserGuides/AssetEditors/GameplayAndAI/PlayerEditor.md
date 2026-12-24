# Player Editor Guide

**Extension:** `.teplayer`  
**Editor Class:** `PlayerAssetEditor` (Dual-View multi-pane editor with Preview & ECS Hierarchy)  
**Category:** Gameplay  

---

## 1. Plain-English Overview

A **Player** asset is the complete blueprint for your playable character. It bundles together what the character looks like (sprite/preview), how big its collider is, how fast it moves and jumps, which **AnimationStateMachine** drives its animations, which **MovementMode** it starts in, and which **PlayerController** controls it.

- **When to use it:** Whenever you are creating a playable hero, avatar, or controllable character.
- **What it connects to:**
  - **AnimationStateMachine** (`.teanimstate`) via `m_AnimStateMachinePath` (**Anim State Machine**).
  - **PlayerController** (`.tecontroller`) via `m_DefaultControllerPath` (**Default Controller**).
  - **MovementMode** (`.temovemode`) via `m_DefaultMovementMode` (defaults to `"Walk"`).
  - **GameManager** (`.tegamemanager`), which spawns this Player when the level starts.
- **Editor layout:**
  - **Top-Left (ECS Hierarchy):** Manage attached components (`PlayerMovementComponent2D`, `CapsuleColliderComponent`, etc.).
  - **Bottom-Left (Variables):** Declare TScript variables like `Health` and `MaxHealth`.
  - **Center (Code / TScript):** Write `on_ready()`, `on_update(float dt)`, and `on_collision(other)`.
  - **Top-Right (Preview):** Visual preview of the player sprite/setup.

> Note: Class declarations and top-level variables in code are disabled (`AllowClassDeclInCode = false`, `AllowTopLevelVarInCode = false`). Always declare variables in the **Variables** panel.

---

## 2. Settings & Modes Permutation Matrix

| Property / Setting | Default | If you want... | Set it to... |
|---|---|---|---|
| **Sprite Path** (`m_SpritePath`) | `""` | A specific character sprite | Path to your sprite/texture asset |
| **Default Movement Mode** (`m_DefaultMovementMode`) | `"Walk"` | Start walking, flying, or dashing | Exact name of your MovementMode (e.g., `"Walk"`) |
| **Max Speed** (`m_MaxSpeed`) | `8.0f` | Faster or slower top speed | Higher (e.g., `12.0`) or lower (e.g., `4.0`) |
| **Acceleration** (`m_Acceleration`) | `30.0f` | Snappier vs. slippery starts | Higher (`50.0`) for snappy, lower (`10.0`) for momentum |
| **Friction** (`m_Friction`) | `12.0f` | Quick stops vs. ice sliding | Higher (`25.0`) to stop fast, lower (`2.0`) for ice |
| **Jump Force** (`m_JumpForce`) | `10.0f` | Higher or shorter jumps | Higher (`14.0`) for floatier/higher jump |
| **Collider Size** (`m_ColliderSize`) | `{1.0f, 1.0f}` | Tall/thin or wide hitbox | `{width, height}` matching your sprite |
| **Anim State Machine** (`m_AnimStateMachinePath`) | `""` | Automatic Idle/Run/Jump animations | Your `.teanimstate` asset |
| **Default Controller** (`m_DefaultControllerPath`) | `""` | Default input routing | Your `.tecontroller` asset |
| **Player Tag** (`m_PlayerTag`) | `"Player"` | Identify player in collisions/queries | `"Player"` (or custom tag for multiplayer) |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Snappy 2D Platformer Hero
1. Create a new **Player** (`.teplayer`).
2. Set **Sprite Path** to your hero's sprite.
3. Set **Collider Size** to match the character body (e.g., `{0.8, 1.6}`).
4. Tune movement feel:
   - `Max Speed = 9.0`
   - `Acceleration = 45.0`
   - `Friction = 20.0`
   - `Jump Force = 12.0`
5. Assign **Anim State Machine** to your `.teanimstate` asset and **Default Controller** to your `.tecontroller` asset.
6. Keep **Default Movement Mode** as `"Walk"`.
7. In the **Variables** panel, add `Health` and `MaxHealth` so the default `on_ready()` script (`Health = MaxHealth;`) works cleanly.

---

## 4. Common Mistakes & Troubleshooting

- **Character feels like it's on ice:** Increase **Friction** (`m_Friction`) and **Acceleration** (`m_Acceleration`).
- **Character won't move or respond to keys:** Verify that **Default Controller** points to a valid `.tecontroller` that has an `.teimc` assigned, and that **GameManager** spawns this Player.
- **Animations don't switch:** Confirm **Anim State Machine** is assigned and not empty.
- **Variable errors in TScript:** Declare variables (like `Health`, `MaxHealth`) in the **Variables** panel on the bottom-left, not at the top of the script.
