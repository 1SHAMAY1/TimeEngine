# AnimationStateMachine Editor Guide

**Extensions:** `.teanimstate`, `.teanimstate2d`  
**Editor Class:** `AnimationStateMachineAssetEditor` (Dual-View multi-pane editor)  
**Category:** Animation  

---

## 1. Plain-English Overview

An **AnimationStateMachine** is the "animation DJ" for your character. Instead of manually swapping sprite animations in your player code, you tell this asset what states exist (like `Idle`, `Run`, `Jump`, `Attack`) and write simple rules for when to switch between them.

- **When to use it:** Whenever a character or object needs to switch between multiple FlipBook animations based on gameplay state (speed, jumping, grounded, attacking).
- **What it connects to:**
  - **FlipBook animations** (`.teflipbook`) and textures assigned to each state in the **State Manager** (bottom-right).
  - **Player** (`.teplayer`) via the **Anim State Machine** property (`m_AnimStateMachinePath`).
- **Editor layout:**
  - **Left (Variables):** Declare parameters like `Speed`, `IsGrounded`, and `Jump`.
  - **Center (Code / TScript):** Write `on_ready()` and `on_update(dt)` rules that call `SetState("...")`.
  - **Top-Right (Preview):** Live animated preview of the currently selected/evaluated state with Play/Pause and speed controls.
  - **Bottom-Right (State Manager):** Add, rename, edit, and select states (`Idle`, `Run`, `Jump`, etc.).

> Note: Class declarations and top-level variables in code are disabled in this editor (`AllowClassDeclInCode = false`, `AllowTopLevelVarInCode = false`). Always declare parameters in the **Variables** panel on the left.

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Set this... | Exact Behavior |
|---|---|---|
| A character to **start in a specific animation** | Call `SetState("Idle");` inside `on_ready()` | The FSM immediately enters `"Idle"` when the asset starts. |
| A **continuous movement blend** (Idle vs. Run) | Variable `Speed` (number) + `if (Speed > 0.1) SetState("Run"); else SetState("Idle");` | Switches between `"Run"` and `"Idle"` whenever `Speed` crosses `0.1`. |
| A **one-shot jump trigger** | Variable `Jump` (bool) + `if (Jump) { SetState("Jump"); Jump = false; }` | Enters `"Jump"` once and immediately resets `Jump` so it does not loop-trigger every frame. |
| A **mid-air fall/jump state** | Variable `IsGrounded` (bool) + `else if (IsGrounded == false) SetState("Jump");` | Holds `"Jump"` until the character touches the ground again. |
| **Slower or faster preview** while tuning | Preview speed slider (`PreviewSpeed`, default `1.0f`) | Scales playback speed in the editor preview only (does not change runtime speed). |
| **Pause the preview** on a single frame | Toggle `IsPlaying` off in the Preview pane | Freezes `PreviewTime` so you can inspect alignment. |

---

## 3. Step-by-Step Recipes

### Recipe A: Basic Idle / Run / Jump Setup
1. Create a new **AnimationStateMachine** (`.teanimstate`).
2. In the **Variables** panel (left), make sure you have:
   - `Speed` (float/number, default `0.0`)
   - `IsGrounded` (bool, default `true`)
   - `Jump` (bool, default `false`)
3. In the **State Manager** (bottom-right), add or verify states named `Idle`, `Run`, and `Jump`, and assign a FlipBook to each.
4. Keep the default TScript rule in `on_update(dt)`:
   ```tscript
   on_ready() {
       SetState("Idle");
   }

   on_update(dt) {
       if (Jump) {
           SetState("Jump");
           Jump = false;
       } else if (IsGrounded == false) {
           SetState("Jump");
       } else if (Speed > 0.1) {
           SetState("Run");
       } else {
           SetState("Idle");
       }
   }
   ```
5. Open your **Player** (`.teplayer`) and assign this asset to **Anim State Machine**.

### Recipe B: Adding a New State (e.g., `Attack`)
1. Open the **State Manager** (bottom-right) and click to add a state named `Attack`.
2. Assign your attack FlipBook animation to `Attack`.
3. Add a bool variable `IsAttacking` in the **Variables** panel.
4. At the top of `on_update(dt)` (before `Speed`/`Idle` checks), add:
   ```tscript
   if (IsAttacking) {
       SetState("Attack");
   }
   ```

---

## 4. Common Mistakes & Troubleshooting

- **I declared a variable at the top of the script and it failed:** This editor forbids top-level variables in code. Move all parameters into the **Variables** panel on the left.
- **State name typo (`"idle"` vs `"Idle"`):** State names are case-sensitive. The string inside `SetState("...")` must exactly match the state name in the State Manager.
- **Jump state gets stuck forever:** Check that you reset `Jump = false;` after calling `SetState("Jump");` and that your gameplay code sets `IsGrounded = true` when landing.
- **Preview is blank:** Make sure the selected state has a valid FlipBook/texture assigned and that `IsPlaying` is turned on.
