# StringTable Editor (`.testringtable`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **StringTable** (`.testringtable`) is a **translation dictionary** for all the text players see in your game (buttons, menus, HUD labels, dialogue). Every entry stores a **Namespace**, a **Key**, a **Culture** (like `en-US` or `fr-FR`), the **Translation** text, and an optional **Comment** for translators.

**When to use it:**
- Whenever you have UI labels, menus, or dialogue that might be translated into multiple languages.
- Whenever you want to edit all game text in one searchable place instead of hunting through scenes or scripts.

**What it connects to:**
- **CSV Files**: Built-in **Import CSV** and **Export CSV** buttons for working with translators.
- **Runtime Class**: `TEStringTable` (`Engine/Source/Framework/Asset/Include/TEStringTable.hpp`).

---

## 2. Settings & Modes Permutation Matrix

| Control / Column | Default | What it does |
|---|---|---|
| **Default** (culture) | `en-US` | The fallback language code used when adding entries without specifying a culture. |
| **Search filter** | *(empty)* | Filters the grid live across **Namespace**, **Key**, **Culture**, **Translation**, and **Comment** (case-insensitive). |
| **Culture filter** dropdown | `All` | Shows only entries matching the chosen culture, or `All` cultures together. |
| **Add / Update** row | `Namespace = UI`, `Culture = en-US` | Creates a new entry (or updates an existing one with the same Namespace/Key/Culture). |
| **Grid columns** | — | `Namespace`, `Key`, `Culture`, `Translation`, `Comment`, `Actions` — all editable inline. |
| **Export CSV / Import CSV** | — | Exports or imports the dictionary as a `.csv` file for external translation tools. |
| **Save (Ctrl+S)** | — | Saves the `.testringtable` file to disk. |

### "If You Want X, Set A = ..., B = ..."

| If you want... | Namespace | Key | Culture | Filter |
|---|---|---|---|---|
| **Add a main menu button** | `UI` | `PlayButton` | `en-US` | `All` |
| **Add a French translation for the same button** | `UI` | `PlayButton` | `fr-FR` | `All` or `fr-FR` |
| **Find all missing or specific dialogue lines** | *(type in Search)* | *(e.g. `Dialogue`)* | *(any)* | *(match)* |
| **Focus on editing only one language** | *(any)* | *(any)* | *(e.g. `fr-FR`)* | Culture = `fr-FR` |

---

## 3. Step-by-Step Recipes

### Recipe A: Add Your First Localized Entries
1. Create or open a `.testringtable` asset. New tables start with 4 helpful examples (`UI|PlayButton`, `UI|SettingsTitle`, `Dialogue|Greeting`, `HUD|HealthLabel`).
2. In the **Add / Update** row, enter:
   - **Namespace**: `UI`
   - **Key**: `QuitButton`
   - **Culture**: `en-US`
   - **Source String / Translation**: `Quit Game`
3. Click **Add**.
4. Click **Save (Ctrl+S)**.

### Recipe B: Send Text to Translators and Import It Back
1. Click **Export CSV** in the top toolbar and save the file.
2. Share the `.csv` file with your translators to add new language rows (e.g., `fr-FR`, `es-ES`).
3. Click **Import CSV** and pick the updated `.csv` file.
4. Use the **Culture** filter dropdown to review each language.
5. Click **Save (Ctrl+S)**.

---

## 4. Common Mistakes & Troubleshooting

- **Clicking "Add" does nothing:**
  - Both **Key** and **Source String / Translation** must be non-empty. (If **Namespace** is left blank, it defaults to `Global`; if **Culture** is left blank, it uses the table's **Default** culture.)
- **I can't find an entry I just added:**
  - Check the **Search** box and the **Culture** filter dropdown — set Culture back to `All` and clear the search box.
- **CSV import didn't save to disk:**
  - Remember to press `Ctrl+S` or click **Save (Ctrl+S)** after importing a CSV.
