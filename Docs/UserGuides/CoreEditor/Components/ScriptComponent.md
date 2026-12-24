# ScriptComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/ECS/ScriptComponent.hpp`  
> **Category:** Scripting / ECS

---

## 1. Plain-English Overview

`ScriptComponent` attaches one or more **`TScript` (`.tscript`)** script instances to an entity and dispatches lifecycle events (`Ready`, `Update`, `Collision`, `Destroy`) to them.

---

## 2. Properties & Permutation Matrix

| Property / Method | Type | What It Controls |
| :--- | :--- | :--- |
| `Scripts` | `TEArray<TScriptInstance>` | List of attached script instances (`ScriptHandle`, `Enabled`) |
| `AddScript(handle)` | Method | Adds a script `.tscript` handle (ignores `0` and duplicates) |
| `RemoveScript(handle)` | Method | Removes a script by handle |
| `RemoveScriptAt(index)` | Method | Removes a script by index |
| `DispatchScriptReady()` | Method | Calls `Ready` on all attached scripts |
| `DispatchScriptUpdate(dt)` | Method | Calls `Update(dt)` on all attached scripts |
| `DispatchScriptCollision(otherID)` | Method | Calls `Collision` on all attached scripts |
| `DispatchScriptDestroy()` | Method | Calls `Destroy` on all attached scripts |

| If You Want... | Do... |
| :--- | :--- |
| One entity with multiple behaviors | Call `AddScript(...)` for each `.tscript` handle |
| Temporarily disable a script | Set `Enabled = false` on that `TScriptInstance` |

---

## 3. Step-by-Step Recipes

### Attach a Gameplay Script to an Entity
1. Create or import a `.tscript` asset in the Content Browser.
2. Add **`ScriptComponent`** to your entity.
3. Assign the `.tscript` handle (or call `AddScript(handle)`).
4. Press **Play** to trigger `Ready` and per-frame `Update`.

---

## 4. Common Mistakes & Troubleshooting

- **Script doesn't run:** Confirm `ScriptHandle != 0`, `Enabled == true`, and that `InitScripts(entityID, scene)` has been called by the scene runtime.
