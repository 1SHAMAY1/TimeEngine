# SpriteEditorPlugin User Guide

**Location:** `Plugins/Shipping/SpriteEditorPlugin/`  
**Category:** Shipping Plugin (2D Art & Sprite Authoring)  
**Default Asset Extension:** `.teasset` (exports sprites/textures for use in the engine)

---

## 1. Plain-English Overview

**SpriteEditorPlugin** gives you an in-editor **2D art studio** right inside TimeEngine. You can draw crisp **Vector** shapes (rectangles, circles, polygons, Bezier pen paths with gradients, shadows, glows, and boolean ops) OR paint in **Pixel Paint** mode — all without leaving the editor.

- **When to use it:** Whenever you want to create, tweak, or export 2D sprites directly inside TimeEngine instead of round-tripping to an external art app.
- **Two main modes (`SpriteCreationMode`):**
  - **Vector** — Resolution-independent shapes (`VectorElement`) with fill, stroke, gradients, shadows, glows, and boolean operations.
  - **PixelPaint** — Pixel-by-pixel painting with blend modes and boolean pixel operations.

---

## 2. Settings & Modes Permutation Matrix

| If you want... | Set this... | Options / Values |
|---|---|---|
| **Crisp, scalable icons or UI shapes** | `SpriteCreationMode = Vector` | Uses `VectorElement` shapes |
| **Retro pixel art** | `SpriteCreationMode = PixelPaint` | Uses pixel canvas + `PixelBlendMode` |
| **Choose a vector tool** | `VectorShapeType` | `Selection`, `Pen`, `Rectangle`, `Circle`, `Triangle`, `Semicircle`, `CurveArc`, `Polygon`, `NodeEdit`, `AddVertex` |
| **Solid vs. gradient fill** | `VectorFillMode` | `Solid`, `LinearGradient`, `RadialGradient` (uses `GradientEndColor`, `GradientAngleDeg`) |
| **Stroke line ends** | `VectorStrokeCap` | `Butt`, `Round` (default), `Square` |
| **Stroke corners** | `VectorStrokeJoin` | `Miter`, `Round` (default), `Bevel` |
| **Combine or cut out vector shapes** | `VectorBooleanOp` | `None`, `Union`, `Subtract`, `Intersect`, `Exclude` |
| **Add a drop shadow** | `EnableShadow = true` | Tune `ShadowColor` and `ShadowOffset` |
| **Add an outer glow** | `EnableGlow = true` | Tune `GlowColor` and `GlowRadius` |
| **Pixel layer blending** | `PixelBlendMode` | `Normal`, `Multiply`, `Add`, `Overlay` |
| **Pixel selection/mask math** | `PixelBooleanOp` | `Replace`, `Add` (Union), `Subtract`, `Intersect` |

---

## 3. Step-by-Step Recipes

### Recipe A: Draw a Rounded Vector Icon with a Gradient & Shadow
1. Open the **Sprite Editor** mode from the plugin.
2. Select **`Vector`** mode.
3. Choose `VectorShapeType = Rectangle` (or `Polygon` and adjust `PolygonSides`, default `6`).
4. Set `FillMode = LinearGradient`, pick your start `FillColor`, `GradientEndColor`, and `GradientAngleDeg` (`90.0` for top-to-bottom).
5. Turn on `EnableShadow = true` and adjust `ShadowOffset` (default `{0.015, 0.015}`).
6. Export your finished sprite via the **Sprite Export Dialog**.

### Recipe B: Cut a Hole Out of a Vector Shape
1. Draw your base shape (e.g., a `Circle`).
2. Draw a smaller shape overlapping it.
3. On the smaller shape, set `VectorBooleanOp = Subtract`.

---

## 4. Common Mistakes & Troubleshooting

- **My shape looks invisible:** Check that `Visible = true`, `Opacity > 0.0`, and `FillColor` alpha is not `0.0`.
- **I can't move or edit a shape:** Check that `Locked = false`.
- **Vector corners look spiky:** Switch `VectorStrokeJoin` from `Miter` to `Round` or `Bevel`.
- **Pixel edits look too strong or washed out:** Verify `PixelBlendMode` is set back to `Normal`.
