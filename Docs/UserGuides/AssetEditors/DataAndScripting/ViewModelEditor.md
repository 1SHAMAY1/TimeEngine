# ViewModel Editor (`ViewModel`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **ViewModel** (`ViewModelAsset`) is a **typed data bridge for your UI** — it holds the live properties that a screen or HUD displays (like `Health`, `MaxHealth`, `PlayerName`, `Score`, or `Ammo`), keeping your UI widgets cleanly separated from your gameplay code.

> **Unified Asset Extension:** As of commit `be605362`, default asset extensions in TimeEngine are unified under `.teasset` (the asset type is stored inside the file).

**When to use it:**
- Whenever you are building a HUD, inventory screen, health bar, or settings menu and want a clean set of typed properties to bind your UI to.

**What it connects to:**
- **Inherits from `DataAssetEditor`**: Uses the same property table workflow (Add Property, Type Picker, Value Editor, Delete, Save Asset) as the [DataAsset Editor](DataAssetEditor.md).
- **UI Assets**: Supplies clean bindable properties for UI canvases and widgets.

---

## 2. Settings & Modes Permutation Matrix

When you create a new ViewModel asset, it starts with 3 ready-to-use properties:

| Default Property | Type | Default Value |
|---|---|---|
| `Health` | `Float` | `100.0` |
| `MaxHealth` | `Float` | `100.0` |
| `PlayerName` | `String` | `Hero` |

Because `ViewModelAssetEditor` uses the `DataAssetEditor` property table, you can add, rename/retype, edit, and delete properties using the exact same controls:

| If you want... | Action |
|---|---|
| **A single UI value** (e.g. `Score`, `Ammo`, `IsPaused`) | Add a property with container = `Single` and the matching type (`Int`, `Float`, `Bool`, `String`). |
| **A list or map for UI** (e.g. inventory slots) | Pick the element/value type and choose the container kind in the Type Picker. |
| **Change a property's type** | Pick a new type in the row's **Type** column (resets its default value). |
| **Remove an unused property** | Click the red **trash icon** on the right side of the row. |

---

## 3. Step-by-Step Recipes

### Recipe A: Customize the Default Player HUD ViewModel
1. Create a new `ViewModel` asset (`.teasset`, e.g., `PlayerHUD`) and open it.
2. You will already see `Health`, `MaxHealth`, and `PlayerName`.
3. Add `Score` (`Int`, `0`) and `Ammo` (`Int`, `30`) using the **Add Property** bar.
4. Click **Save Asset**.

---

## 4. Common Mistakes & Troubleshooting

- **I don't know where to add properties:**
  - Use the **Add Property** bar at the top (Property Name + Type Picker + **Add Property** button), just like in [DataAsset Editor](DataAssetEditor.md).
- **My changes weren't saved:**
  - Click **Save Asset** in the top toolbar before closing the tab.
