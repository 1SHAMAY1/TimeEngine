# StateTree Asset Editor Guide

**Extension:** `.testatetree`  
**Editor Class:** `StateTreeAssetEditor` (Data Asset Editor with custom panel)  
**Category:** AI  

---

## 1. Plain-English Overview

A **StateTree** is the "brain" for enemies, NPCs, and automated actors. It organizes AI behavior into **states** (like `Patrol`, `Chase`, `Attack`), **tasks** (what the AI does while entering, ticking, or exiting a state), and **transitions** (rules for moving from one state to another).

- **When to use it:** Whenever an enemy or NPC needs structured decision-making instead of messy nested `if/else` scripts.
- **What it connects to:**
  - **Runtime graph:** `StateTreeGraph` holding `StateNode` items and `StateTransition` connections.
  - **Scene entities:** Attached via `StateTreeComponent` and updated by `StateTreeSystem`.
  - **Custom AI tasks:** Plugins (such as `NeuralAIPlugin`) can extend the task registry.
- **Default file format:** New assets start from the template:
  ```text
  StateTree: <Name>
  Type: StateTree
  PropertyCount: 0
  ```

---

## 2. Settings & Modes Permutation Matrix

Each `StateNode` in a `StateTreeGraph` supports three task phases and optional hierarchy/transition rules:

| If you want... | Configure this on the `StateNode` / `StateTransition` | Exact Behavior |
|---|---|---|
| An AI to **start in a specific state** | Set `InitialStateNodeID` to that node's `ID` | The evaluator enters that state first when the AI starts. |
| A **one-time setup action** (play sound, pick waypoint) | Add task to **EnterTasks** | Runs once when the state becomes active. |
| **Ongoing behavior** (move toward target, patrol) | Add task to **TickTasks** | Runs every update while the state is active. |
| A **cleanup action** (stop VFX, reset timer) | Add task to **ExitTasks** | Runs once when leaving the state. |
| **Nested / hierarchical states** (e.g., `Combat -> Melee`) | Set `ParentStateID` to the parent state's `ID` | Groups child states under a parent state (`0` means root/top-level). |
| **Automatic state switching** | Connect `FromStateID` -> `ToStateID` with an `IStateCondition` | Transitions when the condition evaluates to true. |
| **Unconditional transition** | Connect states with `Condition = nullptr` | Always eligible to transition. |

---

## 3. Step-by-Step Recipes

### Recipe A: Simple Guard AI (Patrol -> Chase -> Attack)
1. Create a new **StateTree** (`.testatetree`) asset.
2. Create three states: `Patrol`, `Chase`, and `Attack`.
3. Mark `Patrol` as the **Initial State**.
4. Add tasks:
   - `Patrol`: TickTask = move along waypoints.
   - `Chase`: TickTask = move toward player.
   - `Attack`: EnterTask = trigger attack animation; ExitTask = reset cooldown.
5. Connect transitions:
   - `Patrol` -> `Chase` (condition: player detected).
   - `Chase` -> `Attack` (condition: in attack range).
   - `Attack` -> `Chase` (condition: target out of range).
   - `Chase` -> `Patrol` (condition: target lost).
6. Save with `Ctrl+S` and attach the asset to your NPC's `StateTreeComponent`.

---

## 4. Common Mistakes & Troubleshooting

- **AI never does anything on spawn:** Make sure `InitialStateNodeID` is set to a valid state node ID (not `0`).
- **One-shot task runs every frame:** Move it from `TickTasks` to `EnterTasks`.
- **Changes lost when closing:** Remember to save explicitly with `Ctrl+S`.
- **Circular infinite switching:** Double-check opposing transition conditions (e.g., `Chase -> Attack` at distance `< 2.0` and `Attack -> Chase` at distance `> 2.5` to add hysteresis).
