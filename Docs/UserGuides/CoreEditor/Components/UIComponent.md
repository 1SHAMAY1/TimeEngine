# UIComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/UI/UIComponent.hpp`  
**Base Class:** `TComponent` (also defines `UICanvasComponent`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**UIComponent** is the building block for all in-engine UI elements — panels, buttons, backgrounds, and canvases (`UICanvasComponent`). It gives you anchoring, padding, z-order layering, tint colors, rounding, and built-in **9-slice scaling** so borders never stretch awkwardly.

- **When to use it:** Use `UICanvasComponent` as the root of a UI layout and `UIComponent` (or subclasses) for individual UI elements inside it.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Anchors** (`Anchors`) | `{0, 0, 0, 0}` | Pin to a corner or stretch | `{minX, minY, maxX, maxY}` |
| **Position** (`Position`) | `{0, 0}` | Offset relative to parent | `{x, y}` |
| **Size** (`Size`) | `{200, 48}` | Custom width/height | `{w, h}` |
| **Pivot** (`Pivot`) | `{0, 0}` | Scale/rotate from center | `{0.5, 0.5}` |
| **Padding** (`Padding`) | `{4, 4, 4, 4}` | Inner spacing | `{left, top, right, bottom}` |
| **Z-Order** (`ZOrder`) | `0` | Draw on top of other UI | Higher integer (e.g., `10`) |
| **Visible** (`Visible`) | `true` | Hide element | `false` |
| **Interactable** (`Interactable`) | `true` | Non-clickable decoration | `false` |
| **Tint Color** (`TintColor`) | `{0.16, 0.20, 0.28, 0.95}` | Custom color/opacity | RGBA vector |
| **Texture Path** (`TexturePath`) | `""` | Draw a sprite/image | Path to your `.teasset` texture |
| **9-Slice Margins** (`NineSliceMargins`) | `{8, 8, 8, 8}` | Plain un-sliced full quad | `{0, 0, 0, 0}` |
| **Rounding** (`Rounding`) | `4.0` | Sharp square corners | `0.0` |

**`UICanvasComponent` extras:** `ReferenceResolution` (`{1920, 1080}`), `ScaleRule` (`EUIDPIScaleRule::ShortestSide`), `ClipToBounds` (`true`).

---

## 3. Step-by-Step Recipes

### Recipe A: Crisp Rounded HUD Panel
1. Create a root entity with **UICanvasComponent** (`ReferenceResolution = {1920, 1080}`).
2. Add a child entity with **UIComponent**.
3. Set `Size = {320, 80}`, `Rounding = 8.0`, `Padding = {8, 8, 8, 8}`, and `ZOrder = 1`.

---

## 4. Common Mistakes & Troubleshooting

- **Element is drawn behind another panel:** Increase `ZOrder`.
- **Texture borders look stretched:** Set `NineSliceMargins` to match your border pixel width (or `{0, 0, 0, 0}` for a full quad).
