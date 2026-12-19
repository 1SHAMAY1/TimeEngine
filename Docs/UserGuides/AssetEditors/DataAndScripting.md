# Data, Localization & Scripting Asset Editors

> Covers **5 core editors**: DataAsset, DataTable, StringTable, Markdown, and TScript.

---

## Quick Reference

| Editor | Extension | Imports | Reimport | Base Class | Runtime Header |
|---|---|---|---|---|---|
| **DataAsset** | `.tedataasset` | — | No | `AssetEditor` | `DataAsset.hpp` |
| **DataTable** | `.tedatatable` | `.csv` | Yes | `AssetEditor` | `TEDataTable.hpp` |
| **StringTable** | `.testringtable` | — | No | `AssetEditor` | `TEStringTable.hpp` |
| **Markdown** | `.md`, `.markdown`, `.txt` | — | No | `AssetEditor` | `MarkdownAsset.hpp` |
| **TScript** | `.tscript` | — | No | `DualViewAssetEditor` | `TScriptAsset.hpp` |

---

## 1. DataAsset (`DataAssetEditor`)
- **Designer:** Edit generic typed key-value/reflected property containers (item stats, weapon configs, balance profiles) in an inspector-style grid.
- **Programmer:** `DataAssetEditor.hpp` | Runtime `DataAsset` (`DataAsset.hpp`).

## 2. DataTable (`DataTableAssetEditor`)
- **Designer:** Spreadsheet-style editor for row/column game tables. Import directly from `.csv` and re-import whenever external spreadsheets change.
- **Programmer:** `DataTableAssetEditor.hpp` | Runtime `TEDataTable` (`TEDataTable.hpp`).

## 3. StringTable (`StringTableAssetEditor`)
- **Designer:** Manage localization key-value dictionaries (e.g., `UI.Play` -> `"Play"`), search/filter keys, add/remove entries, save with `Ctrl+S`.
- **Programmer:** `StringTableAssetEditor.hpp` | Runtime `TEStringTable` (`TEStringTable.hpp`).

## 4. Markdown (`MarkdownAssetEditor`)
- **Designer:** Author in-project design docs, notes, and flowcharts (`.md`, `.markdown`, `.txt`) with live formatted preview via `UIMarkdownViewer`.
- **Programmer:** `MarkdownAssetEditor.hpp` | Runtime `MarkdownAsset` (`MarkdownAsset.hpp`).

## 5. TScript (`TScriptAssetEditor`)
- **Designer / Programmer:** Built-in `DualViewAssetEditor` for `.tscript` gameplay components with syntax-aware `UICodeEdit` and live parser validation diagnostics.
- **Full Language Reference:** See [`TScriptUserGuide.md`](../../../Engine/Source/Runtime/Scripting/Source/TScriptUserGuide.md) for syntax, `T_REGISTER_PROPERTY`, lifecycle callbacks (`on_ready`, `on_update`, `on_collision`), and API bindings.
- **Header:** `TScriptAssetEditor.hpp` | Runtime `TScriptAsset` (`TScriptAsset.hpp`).
