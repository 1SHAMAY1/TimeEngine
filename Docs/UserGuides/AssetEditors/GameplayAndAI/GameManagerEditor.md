# GameManager Editor Guide

**Extension:** `.tegamemanager`  
**Editor Class:** `GameManagerAssetEditor` (Dual-View multi-pane editor with ECS Hierarchy, no preview)  
**Category:** Gameplay  

---

## 1. Plain-English Overview

A **GameManager** is the "referee" for your level or game mode. It decides which **Player** and **PlayerController** to spawn, sets the default **Time Scale** (normal speed, slow-motion, or paused), and tracks match rules like score and timers.

- **When to use it:** Every playable level or game mode should have a GameManager so player spawning and rules live in one clean place.
- **What it connects to:**
  - **Player** (`.teplayer`) via `m_PlayerAssetPath` (**Player**).
  - **PlayerController** (`.tecontroller`) via `m_ControllerAssetPath` (**Controller**).
  - **SaveGame** (`.tesave`) for saving/loading match progress.
- **Editor layout:**
  - **Top-Left (ECS Hierarchy):** Attach level/manager components.
  - **Bottom-Left (Variables):** Declare match variables like `Score` and `MatchDuration`.
  - **Center (Code / TScript):** Write `on_ready()` and `on_update(dt)`.

> Note: `HasPreview = false`, `UsesECSTree = true`, `AllowClassDeclInCode = false`, `AllowTopLevelVarInCode = false`.

---

## 2. Settings & Modes Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Player** (`m_PlayerAssetPath`) | `""` | Choose which character spawns | Your `.teplayer` asset |
| **Controller** (`m_ControllerAssetPath`) | `""` | Choose which controller drives the player | Your `.tecontroller` asset |
| **Auto Spawn Player** (`m_bAutoSpawnPlayer`) | `true` | Automatically spawn on level start | `true` |
| **Auto Spawn Player** (`m_bAutoSpawnPlayer`) | `true` | Spawn manually later (e.g., after a cutscene) | `false` |
| **Time Scale** (`m_DefaultTimeScale`) | `1.0f` | Normal speed | `1.0f` |
| **Time Scale** (`m_DefaultTimeScale`) | `1.0f` | Slow-motion start | `0.5f` (or `0.25f`) |
| **Time Scale** (`m_DefaultTimeScale`) | `1.0f` | Start paused | `0.0f` |

---

## 3. Step-by-Step Recipes

### Recipe A: Standard Level Rules (Score + Countdown Timer)
1. Create a new **GameManager** (`.tegamemanager`).
2. Assign **Player** to your `.teplayer` asset and **Controller** to your `.tecontroller` asset.
3. Keep **Auto Spawn Player** set to `true` and **Time Scale** set to `1.0`.
4. In the **Variables** panel (bottom-left), declare `Score` (int/number, `0`) and `MatchDuration` (float, e.g., `120.0`).
5. Use the default TScript:
   ```tscript
   on_ready() {
       Score = 0;
   }

   on_update(dt) {
       if (MatchDuration > 0.0) {
           MatchDuration = MatchDuration - dt;
       }
   }
   ```
6. Save with `Ctrl+S`.

---

## 4. Common Mistakes & Troubleshooting

- **Player doesn't spawn when hitting Play:** Check that **Auto Spawn Player** is `true` and both **Player** and **Controller** are assigned.
- **Game looks frozen on start:** Check **Time Scale** — if it is `0.0f`, simulation time will not advance.
- **Variables missing errors:** Declare `Score` and `MatchDuration` in the **Variables** panel on the bottom-left.
