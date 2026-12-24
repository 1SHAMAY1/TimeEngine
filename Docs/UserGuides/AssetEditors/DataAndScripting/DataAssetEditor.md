# DataAsset Editor (`.tedataasset`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **DataAsset** (`.tedataasset`) is a simple, flexible container for **named, typed properties** — think of it like a single index card where you can add whatever fields you want (numbers, text, booleans, lists, maps, structs, etc.) and edit them in a clean table.

**When to use it:**
- You need a single config file (for example: game balance constants, a character's base stats, or a weapon config).
- You want each asset to have its own custom list of properties (no fixed spreadsheet row schema required).

**What it connects to:**
- **Reflection Type System**: Every property uses the engine's unified type picker (`TETypeFilter_All`), supporting single values and containers (`Single`, array, map, etc.).
- **Runtime Class**: `DataAsset` (`Engine/Source/Framework/Asset/Include/DataAsset.hpp`).

---

## 2. Settings & Modes Permutation Matrix

The DataAsset Editor has two main parts: the **Add Property** bar at the top and the **Properties** table below (3 columns: `Property`, `Type`, `Value`).

| If you want... | What to pick in the Editor | Result |
|---|---|---|
| **A single number/text/toggle** | Pick a type (e.g. `Float`, `Int`, `String`, `Bool`) with container = `Single` | One editable value field in the `Value` column. |
| **A list of values** | Pick the element type and change the container kind in the Type Picker | A list/array value editor for that property. |
| **A dictionary (key → value)** | Pick the value type, set container to map, and pick a **Key Type** (default `String`) | A key-value map editor. |
| **Change an existing property's type** | Use the **Type** dropdown right inside the property's table row | Resets that property to the default value for the new type. |
| **Delete a property** | Click the red **trash icon** on the right side of the row | Removes the property and marks the asset dirty. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Weapon Config DataAsset
1. Create or open a `.tedataasset` file (e.g., `SwordConfig.tedataasset`).
2. In the **Add Property** bar, type `Damage`, select type `Float`, and click **Add Property**.
3. Add `Cooldown` (`Float`), `IsTwoHanded` (`Bool`), and `DisplayName` (`String`).
4. Edit each value in the **Value** column.
5. Click **Save Asset**.

### Recipe B: Change a Property Type Safely
1. Find the property row in the **Properties** table.
2. Open the **Type** dropdown in the middle column and select the new type (or container/key type).
3. Re-enter the value in the **Value** column (changing type resets the value to its default).
4. Click **Save Asset**.

---

## 4. Common Mistakes & Troubleshooting

- **"Add Property" does nothing:**
  - Make sure the **Property Name** box is not empty before clicking **Add Property**.
- **My property value reset unexpectedly:**
  - Changing a property's **Type** in the middle column intentionally resets it to the default value for the new type.
- **No properties show up:**
  - A brand-new `.tedataasset` starts empty (`PropertyCount: 0`). Use the **Add Property** bar at the top to add your first field.
- **I actually need 50 weapons with the exact same columns:**
  - Use a [DataTable Editor](DataTableEditor.md) (`.tedatatable`) instead of creating 50 separate DataAssets.
