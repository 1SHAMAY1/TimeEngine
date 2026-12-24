# Data, Localization & Scripting Asset Editors

> Covers **9 core editors**: DataAsset, DataTable, StringTable, Markdown, TScript, Curve (`CurveFloat`/`CurveVector`/`CurveColor`), UserEnum, UserStruct, and ViewModel.  
> **Note:** As of commit `be605362`, default asset extensions in TimeEngine are unified under `.teasset` (the asset type is stored inside the file).

---

## Which Data Asset Should I Pick?

| If you want to... | Use this guide | Editor Class | Imports | Reimport |
|---|---|---|---|---|
| Store **one** custom bag of typed settings/stats (boss config, weapon profile, balance sheet) | [DataAsset Editor](DataAndScripting/DataAssetEditor.md) | `DataAssetEditor` | — | No |
| Store **many rows** of the **same struct** in a spreadsheet grid — or sync with Excel/CSV | [DataTable Editor](DataAndScripting/DataTableEditor.md) | `DataTableAssetEditor` | `.csv` | Yes |
| Store **translatable game text** by namespace, key, and culture (like `UI.PlayButton` → `"Play Game"`) | [StringTable Editor](DataAndScripting/StringTableEditor.md) | `StringTableAssetEditor` | — (in-editor CSV) | No |
| Write **design docs, notes, task lists, or flowcharts** right inside the project with live preview | [Markdown Asset Editor](DataAndScripting/MarkdownAssetEditor.md) | `MarkdownAssetEditor` | — | No |
| Write **gameplay logic** for an entity (`on_ready`, `on_update`) with exposed variables | [TScript Editor](DataAndScripting/TScriptEditor.md) | `TScriptAssetEditor` | — | No |
| Animate a **float, vector, or color ramp over time** with keyframes and tangents | [Curve Editor](DataAndScripting/CurveEditor.md) | `CurveFloatAssetEditor`, `CurveVectorAssetEditor`, `CurveColorAssetEditor` | — | No |
| Define a reusable **dropdown enum or bitmask flags** without C++ | [User Enum Editor](DataAndScripting/UserEnumEditor.md) | `UserEnumAssetEditor` | — | No |
| Define a reusable **struct / DataTable row schema** without C++ | [User Struct Editor](DataAndScripting/UserStructEditor.md) | `UserStructAssetEditor` | — | No |
| Hold **bindable properties for a HUD or UI screen** | [ViewModel Editor](DataAndScripting/ViewModelEditor.md) | `ViewModelAssetEditor` | — | No |

---

## Quick Comparison

- **One object with custom properties?** → **DataAsset**
- **Many objects sharing the same columns?** → **DataTable** (define columns with a **UserStruct**)
- **Reusable dropdown choices or bitflags?** → **UserEnum**
- **Smooth value/color change over time?** → **Curve**
- **Bindable data for a UI screen?** → **ViewModel**
- **Text that players read (and translators edit)?** → **StringTable**
- **Notes for your team?** → **Markdown**
- **Code that runs every frame?** → **TScript**

---

## Dedicated Guides

- [DataAsset Editor (`DataAssetEditor`)](DataAndScripting/DataAssetEditor.md)
- [DataTable Editor (`DataTableAssetEditor`, `.csv`)](DataAndScripting/DataTableEditor.md)
- [StringTable Editor (`StringTableAssetEditor`)](DataAndScripting/StringTableEditor.md)
- [Markdown Asset Editor (`MarkdownAssetEditor`, `.md`, `.markdown`, `.txt`)](DataAndScripting/MarkdownAssetEditor.md)
- [TScript Editor (`TScriptAssetEditor`, `.tscript`)](DataAndScripting/TScriptEditor.md)
- [Curve Editor (`CurveFloat`, `CurveVector`, `CurveColor`)](DataAndScripting/CurveEditor.md)
- [User Enum Editor (`UserEnumAssetEditor`)](DataAndScripting/UserEnumEditor.md)
- [User Struct Editor (`UserStructAssetEditor`)](DataAndScripting/UserStructEditor.md)
- [ViewModel Editor (`ViewModelAssetEditor`)](DataAndScripting/ViewModelEditor.md)

> **Full TScript Language Reference:** See [`TScriptUserGuide.md`](../../../Engine/Source/Runtime/Scripting/Source/TScriptUserGuide.md).
