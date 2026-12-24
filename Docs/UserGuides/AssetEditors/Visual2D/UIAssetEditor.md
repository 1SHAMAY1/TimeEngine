# UI Asset Editor (`.teui`, `.tecanvas`)

> **What it is:** The UI Asset Editor is a dual-view editor for building responsive HUDs, menus, and screens with live preview, DPI scaling, TScript logic, and ViewModel data bindings.  
> **Supported Imports:** None  
> **Reimport Support:** No  
> **Connects to:** [Font Editor](FontEditor.md), [Texture Editor](TextureEditor.md), ViewModels, Scene UI

---

## 1. Plain-English Overview

A **UI Asset (`.teui` or `.tecanvas`)** holds everything for one screen or widget:
- **UI Components** (only components in the `UI` category are allowed in its hierarchy).
- **A Live Preview Canvas** with resolution presets (`1080p`, `720p`, `9:16`, `4K`) and **DPI Auto-Scale** readout.
- **TScript Source** (starts with `on_ready()` and `on_update(dt)` hooks).
- **ViewModel Bindings** so text, bars, and visibility update automatically when gameplay data changes.

---

## 2. Settings & Modes Permutation Matrix

### Preview Resolution Presets

| If you are testing for... | Click preset | Resolution |
|---|---|---|
| **Standard PC / Console HD** | `1080p` | `1920 x 1080` |
| **Lower-res / Steam Deck / Laptop** | `720p` | `1280 x 720` |
| **Portrait Mobile** | `9:16` | `1080 x 1920` |
| **4K TV / High-DPI Monitor** | `4K` | `3840 x 2160` |

### ViewModel Binding Converter Operations
Each binding connects: **`TargetProperty` <- `[Converter]` <- `VM.Field`**

| If you want to... | Converter Op | Extra Parameters |
|---|---|---|
| **Copy a value as-is** | `Direct` | None |
| **Convert a number/bool to text** | `ToText` | None |
| **Insert a value into a template string** | `FormatText` | **Format** (e.g. `{0} HP`) |
| **Flip a true/false value** | `InvertBool` | None |
| **Show/hide a widget from a bool** | `BoolToVisible` | None |
| **Divide a value to `0.0–1.0` (health bar)** | `Normalize` | **Divisor** (`>= 0.001`) |
| **Flip the sign of a number** | `Negate` | None |
| **Multiply then add (`x * A + B`)** | `ScaleOffset` | **A** (scale), **B** (offset) |
| **Keep a number inside a min/max range** | `Clamp` | **A** (min), **B** (max) |

---

## 3. Step-by-Step Recipes

### Recipe A: Bind a health bar to a ViewModel
1. In the bottom-right **ViewModel Bindings** panel, click **+ ViewModel** and choose your registered ViewModel type.
2. In the **Target** dropdown, pick your UI component's fill/progress property.
3. In the **Converter** dropdown, pick `Normalize`.
4. Set **Divisor** to your max health (e.g. `100`).
5. Type the source field (e.g. `VM.Health`) and click **+**.

### Recipe B: Display formatted text (like `"75 HP"`)
1. Pick your text component's text property as **Target**.
2. Choose `FormatText` as the **Converter**.
3. Enter `{0} HP` in the **Format** field.
4. Type `VM.Health` as the source and click **+**.

### Recipe C: Check responsive scaling across screens
1. In the **UI Preview (9-Slice & Auto-Scale)** panel, click `1080p`, `720p`, `9:16`, and `4K`.
2. Check the live `DPI x.xx` readout beside the buttons to confirm your layout scales cleanly on every aspect ratio.

---

## 4. Common Mistakes & Troubleshooting

- **"No registered ViewModels."**  
  Your ViewModel class hasn't been registered with `TEViewModelRegistry` yet.
- **I can't add a gameplay component to the UI hierarchy.**  
  By design, the UI Asset Editor only allows components whose category is `"UI"`.
- **My binding wasn't added when I clicked `+`.**  
  Both **Target** and **Source** (`VM.Field`) must be non-empty before clicking `+`.
