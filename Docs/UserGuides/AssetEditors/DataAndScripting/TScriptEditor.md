# TScript Editor (`.tscript`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)  
> For the full language syntax and API reference, see [`TScriptUserGuide.md`](../../../../Engine/Source/Runtime/Scripting/Source/TScriptUserGuide.md).

---

## 1. What Is It? (Plain-English Overview)

The **TScript Editor** is TimeEngine's built-in gameplay script editor for `.tscript` files. Every `.tscript` asset acts like a **component you can attach to an entity** (`TComponent`), with exposed variables you manage in a visual panel and deterministic gameplay code you write in the script pane.

**When to use it:**
- Whenever you want to add custom behavior to an entity (movement, health, doors, pickups, timers, triggers) without writing C++.
- Whenever you want variables (like `Speed` or `Enabled`) to be editable directly in the editor.

**What it connects to:**
- **Dual-View Multi-Pane Editor (`DualViewAssetEditor`)**: Provides the Variables panel (bottom-left), Class Defaults panel (bottom-right), and the script code editor.
- **TComponent**: Default parent/reflected class for all `.tscript` assets.
- **Runtime Class**: `TScriptAsset` (`Engine/Source/Runtime/Scripting/Include/TScriptAsset.hpp`).

---

## 2. Settings & Modes Permutation Matrix

### Built-In Editor Behavior

| Setting | Value | What it means for you |
|---|---|---|
| **Base Class / Reflected Class** | `TComponent` | Every `.tscript` is a component attached to an entity. |
| **Multi-Pane Layout** | Enabled | Shows the code pane plus **Variables** (bottom-left) and **Class Defaults** (bottom-right). |
| **Variables Declaration** | Variables panel (Bottom-Left) | Declare variables in the UI panel — not at top-level in code (`AllowTopLevelVarInCode = false`). |
| **Class Declarations in Code** | Disabled (`AllowClassDeclInCode = false`) | Write lifecycle callbacks directly (`on_ready()`, `on_update(dt)`), no `class ... {}` wrapper needed. |
| **Default Variables on New Script** | `Speed` (`float` = `100.0`), `Enabled` (`bool` = `true`) | Ready to use immediately in new scripts. |

### Default Lifecycle Callbacks

| Callback | When it runs | Common use |
|---|---|---|
| `on_ready()` | Runs once when the entity enters the scene | Initial setup, caching starting values |
| `on_update(dt)` | Runs every frame with delta time `dt` | Deterministic movement, timers, state checks |

---

## 3. Step-by-Step Recipes

### Recipe A: Create Your First Gameplay Script
1. Create a new `.tscript` asset in the Content Browser and double-click it to open the **TScript Editor**.
2. Notice the two starter variables in the **Variables** panel (bottom-left): `Speed` (`float`, `100.0`) and `Enabled` (`bool`, `true`).
3. In the code pane, write your logic inside `on_ready()` and `on_update(dt)`:
   ```tscript
   on_ready() {
       // Runs once when the entity enters the scene
   }

   on_update(dt) {
       if (not Enabled) {
           return
       }
       // Per-frame deterministic gameplay logic
   }
   ```
4. Edit default values for `Speed` and `Enabled` in the **Class Defaults** panel (bottom-right) if needed.
5. Save with `Ctrl+S`.

### Recipe B: Add a Custom Variable
1. Use the **Variables** panel (bottom-left) to add a new variable (for example, `JumpForce` as `float`).
2. Reference `JumpForce` directly inside `on_update(dt)` or `on_ready()`.
3. Save with `Ctrl+S`.

---

## 4. Common Mistakes & Troubleshooting

- **I tried to declare a `class` or top-level variable in the code pane and got an error:**
  - TScript assets disallow class declarations and top-level variable declarations in code. Declare your variables in the **Variables** panel (bottom-left) and write `on_ready()` / `on_update(dt)` directly.
- **My script isn't running its update logic:**
  - Check the default `if (not Enabled) { return }` guard in `on_update(dt)` and make sure `Enabled` is set to `true` in **Class Defaults**.
