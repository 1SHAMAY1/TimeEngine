# StateTreeComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/StateTreeComponent.hpp`  
**Display Name:** `State Tree Component`  
**Preset Category:** `AI` (`State Tree Component`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**StateTreeComponent** runs a hierarchical **StateTree AI asset** (`.teasset`) on an entity. It evaluates states, conditions, and tasks every tick via `StateTreeEvaluator` and tracks the active state name and history.

- **When to use it:** Attach to any enemy, NPC, or automated actor driven by a StateTree asset.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **StateTree Asset Handle** (`StateTreeAssetHandle`) | `0` | Assign your AI brain | Handle of your `.teasset` StateTree |
| **Target Position** (`TargetPosition`) | `{0.0, 0.0}` | Give AI a point to investigate/patrol | `{x, y}` (or `SetTargetPosition`) |
| **Target Entity ID** (`TargetEntityID`) | `0` | Give AI a target to chase/attack | Entity ID (or `SetTargetEntity`) |

**Runtime helpers:** `SetStateTree(graph)`, `GetActiveStateName()`, `GetActiveNodeID()`, `GetStateHistory()`, `GetEvaluator()`.

---

## 3. Step-by-Step Recipes

### Recipe A: Attach an AI Brain to an Enemy
1. Add the **State Tree Component** preset (`AI` category) to your enemy entity.
2. Assign `StateTreeAssetHandle` to your `.teasset` StateTree.
3. Optionally set `TargetEntityID` to the player entity ID.

---

## 4. Common Mistakes & Troubleshooting

- **AI never changes states:** Check that `StateTreeAssetHandle` is non-zero and that your StateTree asset has a valid initial state.
- **Debugging which state is active:** Read `GetActiveStateName()` or inspect `GetStateHistory()`.
