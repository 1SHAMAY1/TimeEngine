# StickyNoteComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/StickyNoteComponent.hpp`  
> **Category:** Editor Tools

---

## 1. Plain-English Overview

`StickyNoteComponent` drops an **editor-only note** right inside your scene viewport—great for level design reminders, TODOs, or instructions for teammates.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `Title` | `TEString` | `"Sticky Note"` | Header text on the note |
| `Content` | `TEString` | `"Write notes here..."` | Body text |
| `ColorTheme` | `EStickyNoteColor` | `Yellow` | `Yellow`, `Blue`, `Green`, `Pink`, `Dark`, or `Custom` |
| `CustomColor` | `TEColor` | `(0.2, 0.5, 0.8, 1.0)` | Used when `ColorTheme = Custom` |
| `Size` | `TEVector2` | `{220, 130}` | Note width and height |
| `IsPinned` | `bool` | `false` | Keeps the note pinned in place |
| `IsCollapsed` | `bool` | `false` | Collapses the note down to its title bar (`26px` tall) |

| If You Want... | Set... |
| :--- | :--- |
| A compact reminder bar | `IsCollapsed = true` |
| Color-coded bug/art notes | `ColorTheme = Pink` (bugs) or `Green` (done) |
| Exact brand color | `ColorTheme = Custom`, then edit `CustomColor` |

---

## 3. Step-by-Step Recipes

### Leave a Level Design Note
1. Add the **Sticky Note** preset from the Editor Tools menu.
2. Set `Title` and `Content` in the **Inspector**.
3. Pick a `ColorTheme` and drag it next to the area it describes.

---

## 4. Common Mistakes & Troubleshooting

- **Note looks too small:** Width clamps to at least `50px` (`220px` fallback) and height to at least `30px` (`130px` fallback) when expanded.
