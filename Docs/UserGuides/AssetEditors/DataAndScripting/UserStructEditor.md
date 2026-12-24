# User Struct Editor (`UserStruct`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **User Struct** (`UserStructAsset`) lets you design your own **custom data record / schema** visually — like a blueprint for a row in a spreadsheet (`ItemRow` with `Name`, `Damage`, `Cost`, `Rarity`). Once saved, it registers itself in TimeEngine's reflection registry so you can use it as the **Row Struct** of a [DataTable](DataTableEditor.md) or as a field inside a [DataAsset](DataAssetEditor.md).

> **Unified Asset Extension:** As of commit `be605362`, default asset extensions in TimeEngine are unified under `.teasset` (the asset type is stored inside the file).

**When to use it:**
- Whenever you need a custom **Row Struct** for a [DataTable](DataTableEditor.md) without writing C++.
- Whenever you want to bundle several related fields together and reuse them across multiple assets.

**What it connects to:**
- **Reflection Registry**: Auto-registers whenever you add, edit, or delete fields (`RegisterInReflection()`).
- **DataTable Editor**: Pick your `UserStruct` as the **Row Struct** to generate spreadsheet columns.
- **DataAsset / Other Structs**: Usable anywhere the unified Type Picker (`TETypeFilter_All`) is available.

---

## 2. Settings & Modes Permutation Matrix

| Control | What it does |
|---|---|
| **Add Field** bar | Enter **Field Name**, pick a **Type** + **Container** (`Single`, array, map, etc.) + optional **Map Key Type**, and click **Add Field**. |
| **Field Name** | Renames the field inside the struct. |
| **Field Type Picker** | Changes the field's type, container kind, or map key type. Resets its default value to the new type's default. |
| **Default** (indented row) | Sets the default value used whenever a new instance or DataTable row is created from this struct. |
| **Delete** | Removes the field from the struct and re-registers in reflection. |
| **Save Struct** | Saves the `UserStruct` asset to disk. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Row Struct for an Item DataTable
1. Create a new `UserStruct` asset (`.teasset`, e.g., `ItemData`) and open it.
2. Add fields using the **Add Field** bar:
   - `DisplayName` (`String`, `Single`)
   - `Damage` (`Float`, `Single`)
   - `Cost` (`Int`, `Single`)
   - `IsEquippable` (`Bool`, `Single`)
3. Set sensible defaults under each field's indented **Default** row.
4. Click **Save Struct**.
5. Open a [DataTable](DataTableEditor.md) and choose `ItemData` as its **Row Struct**.

---

## 4. Common Mistakes & Troubleshooting

- **"Add Field" does nothing:**
  - Make sure the **Field Name** box is not empty before clicking **Add Field**.
- **Changing a field's type wiped out its default value:**
  - This is intentional: changing type/container/key type regenerates the default value via `DataPropertyValue::CreateDefaultForType`.
- **My DataTable doesn't show the new field yet:**
  - Click **Save Struct** and reopen/sync the DataTable so it picks up the updated schema.
