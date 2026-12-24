# DataTable Editor (`.tedatatable`, `.csv`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **DataTable** (`.tedatatable`) is a **spreadsheet-style table** where every row shares the exact same columns, defined by a **Row Struct**. It works just like a game database table (for example: all weapons, all enemies, all quests, or all level rewards).

**When to use it:**
- You have many items that all share the same fields (e.g., `Name`, `Damage`, `Cost`, `Rarity`).
- You want to edit game balance data in Excel / Google Sheets and **Import from CSV** or **Export to CSV**.

**What it connects to:**
- **Row Struct** (`TEStruct`): Columns are strictly driven by a struct you pick (a `.testruct` asset, a TScript struct, or a C++ `TE_STRUCT`).
- **CSV Files (`.csv`)**: Supports importing, re-importing, and exporting.
- **Runtime Class**: `TEDataTable` (`Engine/Source/Framework/Asset/Include/TEDataTable.hpp`).

---

## 2. Settings & Modes Permutation Matrix

### Toolbar & Schema Controls

| Setting / Button | What it does |
|---|---|
| **Row Struct** dropdown | Picks the `TEStruct` that defines the table's columns. Automatically syncs all rows to that schema. |
| **New Row Key / Name** + **Add Row** | Adds a new row keyed by that unique name (only shown once a valid Row Struct is selected). |
| **Save Table** | Saves the `.tedatatable` asset and clears the dirty indicator. |
| **Export to CSV** | Saves the current table out to a `.csv` file so you can open it in Excel/Sheets. |
| **Import from CSV** | Loads rows from a `.csv` file and marks the table dirty. |
| **Delete** (per row) | Removes that row from the table and marks the table dirty. |

### Import Configuration (`DrawImportSettings`)

| If you want to... | Setting |
|---|---|
| **Import a `.csv` file as a DataTable asset** | `Import as Data Table (.tedatatable)` = `true` (default when importing `.csv`). Delimiters are parsed automatically into columns and rows. |

### "If You Want X, Do Y"

| If you want... | What to do |
|---|---|
| **Start a brand-new table in the editor** | Pick a **Row Struct** first → type a row key → click **Add Row** → fill cells → click **Save Table**. |
| **Round-trip edit in Excel / Google Sheets** | Click **Export to CSV** → edit in your spreadsheet app → click **Import from CSV** → click **Save Table**. |
| **Add a new column to all rows** | Add the field to the **Row Struct**, then reopen the DataTable. All rows automatically sync to the updated schema. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Struct-Driven Item Table
1. Make sure you have a struct ready (a `.testruct` asset, a TScript struct, or a C++ `TE_STRUCT`).
2. Create or open a `.tedatatable` asset.
3. Click the **Row Struct** dropdown in the top bar and pick your struct.
4. Type a row key (e.g., `IronSword`) into **New Row Key / Name** and click **Add Row**.
5. Fill in each column cell directly in the grid.
6. Click **Save Table**.

### Recipe B: Import Data from a `.csv` File
1. Open your `.tedatatable` asset (or drag a `.csv` file into the Content Browser with **Import as Data Table (.tedatatable)** checked).
2. In the editor toolbar, click **Import from CSV** and select your `.csv` file.
3. Check the imported rows in the grid.
4. Click **Save Table** to persist the changes.

---

## 4. Common Mistakes & Troubleshooting

- **I don't see the "Add Row" button or the grid:**
  - You haven't picked a **Row Struct** yet! The editor hides the grid until a valid struct is selected. Pick one from the **Row Struct** dropdown at the top.
- **My imported CSV didn't save automatically:**
  - **Import from CSV** marks the table dirty in memory — remember to click **Save Table** afterward.
- **I changed my mind on one row:**
  - Click the red **Delete** button in that row's `Actions` column to remove it cleanly.
