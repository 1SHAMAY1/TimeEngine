# PlayerController Editor Guide

**Extension:** `.tecontroller`  
**Editor Class:** `PlayerControllerAssetEditor` (Dual-View multi-pane editor with ECS Hierarchy, no preview)  
**Category:** Gameplay  

---

## 1. Plain-English Overview

A **PlayerController** is the "driver" sitting between the player's keyboard/mouse and the character in the world. It reads actions from an **InputMappingContext** (`.teimc`) and runs TScript handlers when those actions happen.

- **When to use it:** Whenever you want to control a character, switch between different controllable actors, or keep input logic separate from character physics.
- **What it connects to:**
  - **InputMappingContext** (`.teimc`) via `m_MappingContextPath` (**Input Mapping Context**).
  - **Player** (`.teplayer`) via `m_DefaultControllerPath`.
  - **GameManager** (`.tegamemanager`) via `m_ControllerAssetPath` (**Controller**).
- **Editor layout:**
  - **Top-Left (ECS Hierarchy):** Attach controller-level components.
  - **Bottom-Left (Variables):** Declare variables like `InputEnabled`.
  - **Center (Code / TScript):** Write `on_ready()` and `on_action(string actionName)`.

> Note: `HasPreview = false`, `UsesECSTree = true`, `AllowClassDeclInCode = false`, `AllowTopLevelVarInCode = false`.

---

## 2. Settings & Modes Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Input Mapping Context** (`m_MappingContextPath`) | `""` | Respond to mapped keys/axes | Path to your `.teimc` asset |
| **Look At Cursor** (`m_bEnableLookAtCursor`) | `false` | Top-down twin-stick / mouse aiming | `true` |
| **Deadzone** (`m_Deadzone`) | `0.15f` | Ignore tiny analog drift | `0.15f` (increase to `0.25f` for worn sticks, lower to `0.05f` for ultra-sensitive) |

---

## 3. Step-by-Step Recipes

### Recipe A: Wire a Controller to Your InputMappingContext
1. Create a new **PlayerController** (`.tecontroller`).
2. Set **Input Mapping Context** to your `.teimc` asset.
3. For a top-down shooter, enable **Look At Cursor** (`true`). For a side-scroller platformer, leave it `false`.
4. In TScript, handle actions by exact name:
   ```tscript
   on_ready() {
       InputEnabled = true;
   }

   on_action(string actionName) {
       if (actionName == "Jump") {
           TE_CORE_INFO("Jump action triggered");
       }
   }
   ```
5. Assign this controller in both your **GameManager** (**Controller**) and optionally your **Player** (**Default Controller**).

---

## 4. Common Mistakes & Troubleshooting

- **`on_action` never fires:** Confirm **Input Mapping Context** is assigned and the `actionName` string matches your `.teimc` mapping name **exact case**.
- **Character doesn't aim at mouse:** Turn on **Look At Cursor** (`m_bEnableLookAtCursor = true`).
- **Tiny drift moves the character:** Raise **Deadzone** slightly (e.g., from `0.15` to `0.20`).
