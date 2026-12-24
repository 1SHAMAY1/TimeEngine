# SaveGame Editor Guide

**Extension:** `.tesave`  
**Editor Class:** `SaveGameAssetEditor` (Data Asset Editor)  
**Category:** Data  

---

## 1. Plain-English Overview

A **SaveGame** asset is your game's **save slot template**. It stores persistent key-value data (`Int`, `Float`, `String`, `Bool`), metadata (`Version`, `SlotName`, `Timestamp`, `PlaytimeSeconds`), and an optional serialized snapshot of the ECS world state (`m_SerializedWorldState`).

- **When to use it:** Whenever you want players to keep progress, scores, settings, or checkpoints between play sessions.
- **What it connects to:**
  - **`SaveGameManager`** (static API for saving/loading slots synchronously or asynchronously).
  - **Embedded TScript hooks:** `on_save()` and `on_load()` call `SaveGame.CaptureWorldState()` and `SaveGame.RestoreWorldState()`.

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Use this field / method | Exact Behavior |
|---|---|---|
| **Store whole numbers** (Score, Level, Coins) | `SetInt(key, val)` / `GetInt(key, default)` | Saves/loads `int64_t` in the slot. |
| **Store decimals** (Health, Volume, Timer) | `SetFloat(key, val)` / `GetFloat(key, default)` | Saves/loads `double` in the slot. |
| **Store text** (PlayerName, CurrentScene) | `SetString(key, val)` / `GetString(key, default)` | Saves/loads `TEString` in the slot. |
| **Store true/false flags** (HasKey, BossDefeated) | `SetBool(key, val)` / `GetBool(key, default)` | Saves/loads `bool` in the slot. |
| **Quick single-value save without loading the whole object** | `SaveGameManager::SaveInt/SaveFloat/SaveString/SaveBool` | Writes directly to the named slot. |
| **Avoid frame hitches during autosave** | `SaveGameManager::SaveGameToSlotAsync` / `LoadGameFromSlotAsync` | Runs save/load asynchronously and fires `onComplete`. |
| **Check or manage slots** | `DoesSaveExist`, `DeleteSaveSlot`, `GetAllSaveSlots`, `GetSaveDirectory` | Queries or deletes save slots on disk. |
| **Save/restore full ECS world** | `SetSerializedWorldState` / `SaveGame.CaptureWorldState()` | Captures or restores the serialized scene snapshot. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Default SaveGame Template
1. Create a new **SaveGame** (`.tesave`) asset.
2. Check the metadata fields:
   - `Version`: `1`
   - `SlotName`: `"Slot0"`
   - `PlaytimeSeconds`: `0.0`
3. Add any default key-value properties you want every new save to start with.
4. Save with `Ctrl+S`.

### Recipe B: Save & Load via TScript Hooks
Use the built-in hooks inside the `SaveGame` script template:
```tscript
class GameSaveData : SaveGame

    on_save() {
        SaveGame.CaptureWorldState()
        TE_CORE_INFO("Saved game state.")
    }

    on_load() {
        SaveGame.RestoreWorldState()
        TE_CORE_INFO("Loaded game state.")
    }
```

---

## 4. Common Mistakes & Troubleshooting

- **Loaded value is always the default (`0`, `0.0`, `""`, `false`):** Double-check that the key name matches **exact case** and that you called the matching type getter (`GetInt` for `SetInt`, etc.).
- **Game stutters during autosave:** Switch from `SaveGameToSlot` to `SaveGameToSlotAsync`.
- **Two players overwrite each other's saves:** Pass a distinct `userIndex` (default `0`) or distinct `slotName` to `SaveGameManager`.
