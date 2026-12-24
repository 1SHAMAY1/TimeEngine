# User Enum Editor (`UserEnum`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **User Enum** (`UserEnumAsset`) lets you create your own **named dropdown list of choices** (or **bitmask flags**) visually — without writing C++. Every time you edit and save it, it automatically registers itself in TimeEngine's reflection registry so other assets (like DataAssets, UserStructs, DataTables, and scripts) can pick it right away.

> **Unified Asset Extension:** As of commit `be605362`, default asset extensions in TimeEngine are unified under `.teasset` (the asset type is stored inside the file).

**When to use it:**
- Whenever you have a fixed set of choices like `WeaponType` (`Sword`, `Bow`, `Staff`) or `DamageElement` (`Physical`, `Fire`, `Ice`).
- Whenever you want combinable **Bitmask Flags** like `StatusFlags` (`None = 0`, `Poisoned = 1`, `Burned = 2`, `Frozen = 4`).

**What it connects to:**
- **Reflection Registry**: Immediately updated whenever you add, edit, delete, or toggle **Bitmask Flags** (`RegisterInReflection()`).
- **Other Data Assets**: Usable anywhere the engine's Type Picker is shown (`DataAsset`, `UserStruct`, `DataTable`, etc.).

---

## 2. Settings & Modes Permutation Matrix

| Setting / Mode | Normal Enum (`Bitmask Flags` = `false`) | Bitmask Enum (`Bitmask Flags` = `true`) |
|---|---|---|
| **Bitmask Flags checkbox** | Unchecked (default) | Checked |
| **Default next value when adding** | Increments by `+1` (`0, 1, 2, 3...`) | Doubles as power of 2 (`1, 2, 4, 8...`) |
| **Auto Power-of-2 button** | Hidden | Visible — assigns `0` to `None`, then `1, 2, 4, 8...` to all other entries |
| **Value column display** | Decimal integer | Decimal integer + hex readout (`0x1`, `0x2`, `0x4`...) |

### Table Columns

| Column | What it does |
|---|---|
| **Name** | Internal identifier used by the engine/reflection. |
| **Display Name** | Friendly label shown in editor dropdowns. |
| **Value** | Numeric value (or bitflag value in Bitmask mode). |
| **Actions** | Red **Delete** icon button to remove the entry. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Normal Dropdown Enum (e.g., `ItemRarity`)
1. Create a new `UserEnum` asset (`.teasset`) and open it.
2. Leave **Bitmask Flags** unchecked.
3. In **Add Entry**, type `Common` (value `0`) and click **Add Entry**.
4. Repeat for `Rare` (`1`), `Epic` (`2`), `Legendary` (`3`) — the value auto-increments each time.
5. Click **Save Enum**.

### Recipe B: Create a Bitmask Flag Enum (e.g., `StatusEffects`)
1. Create a new `UserEnum` asset (`.teasset`) and open it.
2. Check **Bitmask Flags**.
3. Add entries: `None`, `Burning`, `Frozen`, `Poisoned`.
4. Click **Auto Power-of-2** in the top toolbar to automatically set `None = 0`, `Burning = 1`, `Frozen = 2`, `Poisoned = 4`.
5. Click **Save Enum**.

---

## 4. Common Mistakes & Troubleshooting

- **"Add Entry" does nothing:**
  - The **Enumerator Name** box must not be empty.
- **My bitmask values collided or aren't powers of 2:**
  - Click **Auto Power-of-2** in the toolbar to cleanly reassign `0` (for `None`) and `1, 2, 4, 8...` for all other flags.
- **Remember to Save:**
  - Editing updates the live reflection registry immediately, but you still need to click **Save Enum** so it persists to disk.
