# InputMappingContext Editor Guide

**Extensions:** `.teimc`, `.teinputmap`, `.teinput`  
**Editor Class:** `InputMappingContextAssetEditor` (Data Asset Editor)  
**Category:** Input  

---

## 1. Plain-English Overview

An **InputMappingContext** is your game's **keybinding sheet**. Instead of writing `if (Key == Space)` inside your character script, you map a friendly action name like `Jump` or `Move` to one or more physical inputs (keyboard keys, mouse buttons, or mouse axes).

- **When to use it:** Always! It lets you rebind controls, support multiple keys for the same action, and invert/scale axes cleanly.
- **What it connects to:**
  - **PlayerController** (`.tecontroller`) via the **Input Mapping Context** property (`m_MappingContextPath`).
- **Key features:**
  - Supports **Keyboard**, **MouseButton**, and **MouseAxis** (`0` = Mouse X, `1` = Mouse Y, `2` = Mouse Scroll).
  - Built-in **Key Listener** (`m_ListeningIndex`) so you can click to detect a key instead of looking up numeric key codes.
  - Per-mapping modifiers: `ScaleNegate`, `Multiplier`, and `Deadzone`.

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Set this on the `ActionKeyMapping` | Exact Behavior |
|---|---|---|
| A **keyboard key** (e.g., `Space`, `W`, `A`, `S`, `D`) | `BindingType = Keyboard`, `Code = <KeyCode>` | Triggers the action from a keyboard key. |
| A **mouse click** (e.g., Fire, Aim) | `BindingType = MouseButton`, `Code = <MouseCode>` | Triggers the action from a mouse button. |
| **Mouse movement or scroll wheel** | `BindingType = MouseAxis`, `Code = 0` (X), `1` (Y), or `2` (Scroll) | Reads continuous analog mouse movement or scrolling. |
| **Opposite direction on the same axis** (e.g., `A` = Left, `D` = Right) | `Modifier.ScaleNegate = true` on `A`, `false` on `D` | Flips the sign of that binding's value (`-1.0` instead of `+1.0`). |
| **Faster or slower sensitivity** | `Modifier.Multiplier = 2.0` (faster) or `0.5` (slower), default `1.0` | Scales the axis value by that factor. |
| **Ignore tiny accidental drift** | `Modifier.Deadzone = 0.05` (default) or higher (e.g., `0.15`) | Ignores raw axis values smaller than the deadzone. |
| **Allow players to rebind in settings** | `IsRemappable = true` (default) | Marks the binding as user-remappable. |
| **Lock a binding** (e.g., Pause/Menu) | `IsRemappable = false` | Prevents accidental rebinding in menus. |

---

## 3. Step-by-Step Recipes

### Recipe A: 2D Horizontal Move (`A` / `D`) + `Jump` (`Space`)
1. Create a new **InputMappingContext** (saved as `.teimc`).
2. Add a mapping:
   - Action name: `Move`
   - `BindingType = Keyboard`, click listen and press `D`
   - `Modifier.ScaleNegate = false`, `Multiplier = 1.0`
3. Add a second mapping:
   - Action name: `Move`
   - `BindingType = Keyboard`, click listen and press `A`
   - `Modifier.ScaleNegate = true`, `Multiplier = 1.0`
4. Add a third mapping:
   - Action name: `Jump`
   - `BindingType = Keyboard`, click listen and press `Space`
5. Save with `Ctrl+S`.
6. Open your **PlayerController** (`.tecontroller`) and assign this asset to **Input Mapping Context**.

### Recipe B: Mouse Look / Scroll Zoom
1. Add a mapping with `BindingType = MouseAxis`:
   - `Code = 0` for Mouse X (left/right)
   - `Code = 1` for Mouse Y (up/down)
   - `Code = 2` for Mouse Scroll (zoom)
2. Tune `Modifier.Multiplier` for sensitivity and `Modifier.Deadzone` (default `0.05`) if needed.

---

## 4. Common Mistakes & Troubleshooting

- **Pressing `Jump` does nothing:** Check that the **PlayerController** points to this exact `.teimc` file and that the action name in the script matches the mapping name **exactly** (`"Jump"` vs `"jump"`).
- **Left and Right both move Right:** You forgot to set `Modifier.ScaleNegate = true` on the left (`A`) binding.
- **Mouse look is way too sensitive:** Lower `Modifier.Multiplier` (for example from `1.0` to `0.2`).
- **Duplicate file names:** When creating from the Content Browser, TimeEngine automatically appends ` (1)`, ` (2)`, etc. to avoid overwriting an existing `.teimc` file.
