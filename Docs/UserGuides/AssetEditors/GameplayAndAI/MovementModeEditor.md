# MovementMode Editor Guide

**Extension:** `.temovemode`  
**Editor Class:** `MovementModeAssetEditor` (Dual-View multi-pane editor, no preview, no ECS tree)  
**Category:** Gameplay  

---

## 1. Plain-English Overview

A **MovementMode** is a single, reusable movement behavior — similar to UE5's Mover modes. Instead of stuffing Walking, Falling, Swimming, and Dashing into one huge script, you create one `.temovemode` asset per behavior.

- **When to use it:** Whenever you want clean, swappable movement rules (like `Walk`, `Dash`, `Swim`, `Climb`, or `Fly`).
- **What it connects to:**
  - **Player** (`.teplayer`) sets its starting mode via `m_DefaultMovementMode`.
  - **MovementComponentBase** at runtime runs the mode's lifecycle hooks (`OnEnterMode`, `OnExitMode`, `SimulationTick`, `CanTransitionTo`, `EvaluateTransitions`).
- **Editor layout:**
  - **Left (Variables):** Dynamic per-mode variables (`float`, `int`, `bool`, `string`, `vec2`) stored in `m_Variables`.
  - **Center (Code / TScript):** Write lifecycle hooks (`on_ready()`, `can_transition_to(string targetMode)`, `on_update(float dt)`).

> Note: `MovementModeAssetEditor` has `HasPreview = false`, `UsesECSTree = false`, `AllowClassDeclInCode = false`, and `AllowTopLevelVarInCode = false`.

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Configure this... | Exact Behavior |
|---|---|---|
| **Mode-specific tuning values** (e.g., `DashSpeed`, `GravityScale`) | Add in **Variables** panel (`float`, `int`, `bool`, `string`, or `vec2`) | Accessible at runtime via `GetFloat`, `GetInt`, `GetBool`, `GetString`, `GetVec2`. |
| **Allow transitioning to any mode** | `bool can_transition_to(string targetMode) { return true; }` | Default behavior; permits switching to any requested mode. |
| **Block invalid transitions** (e.g., can't Dash while Swimming) | Return `false` for blocked `targetMode` names inside `can_transition_to` | Prevents the movement component from entering that mode. |
| **Setup on entering this mode** | Use `on_ready()` / `OnEnterMode` | Runs once when the mode activates. |
| **Per-tick movement math** | Use `on_update(float dt)` / `SimulationTick` | Runs deterministically every simulation step. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a `Dash` Mode That Blocks Swimming
1. Create a new **MovementMode** (`.temovemode`) and name it `Dash`.
2. In the **Variables** panel (left), add:
   - `DashSpeed` (`float`, e.g., `20.0`)
   - `DashDuration` (`float`, e.g., `0.2`)
3. In the TScript editor, update `can_transition_to`:
   ```tscript
   bool can_transition_to(string targetMode) {
       if (targetMode == "Swim") {
           return false;
       }
       return true;
   }
   ```
4. Save with `Ctrl+S`.

---

## 4. Common Mistakes & Troubleshooting

- **Can't find an ECS Hierarchy or Preview pane:** That is normal for `MovementMode` — it is a pure logic/data mode asset. Preview it on your **Player** (`.teplayer`) or in a scene.
- **Mode transition silently ignored:** Check `can_transition_to(targetMode)` to make sure it isn't returning `false` for that mode name.
- **Default mode on Player doesn't match:** The string in `Player`'s **Default Movement Mode** must match your mode's name exactly.
