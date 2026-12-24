# SpriteEditorPlugin

> **Tier:** Shipping | **Status:** `Shipping` | **Path:** `Plugins/Shipping/SpriteEditorPlugin/`

Piskel-inspired in-editor 2D pixel art, vector art, and procedural script sprite studio.

---

## For Designers

- **Workspace Mode:** Switch the editor mode to **Sprite Mode** (`SpriteMode` / `SpriteEditorLayer`).
- **3 Submodes (`ISubmode`):**
  - **Pixel Paint (`PixelPaintSubmode`):** Raster painting tools (`PixelToolType`), layers, pixel boolean ops (`PixelBooleanOp`), onion-skin/frame workflow.
  - **Vector Editor (`VectorEditorSubmode`):** Parametric shapes (`VectorShapeType`), fill modes (`VectorFillMode`), anchor handle editing (`AnchorHandlePart`), vector boolean ops (`VectorBooleanOp`).
  - **Code / Procedural (`CodeEditorSubmode`):** Live procedural sprite scripting evaluated by `SpriteScriptRuntime`.
- **Export:** Use the built-in **Export Dialog** (`SpriteExportDialog` / `SpriteExportLayer`) to export spritesheets, textures, or frames directly into project assets.

---

## For Programmers

| Class / File | Role |
|---|---|
| `SpriteEditorPlugin` (`src/SpriteEditorPlugin.hpp`) | `IPlugin` entry point registering `SpriteMode` and `SpriteEditorLayer` |
| `SpriteMode` (`src/SpriteMode.hpp`) | `EditorMode` managing submodes and canvas state |
| `SpriteEditorLayer` (`src/SpriteEditorLayer.hpp`) | UI layer hosting toolbars, layers, gizmos (`SpriteGizmoHelper`), and viewport |
| `ISubmode` (`src/Submodes/ISubmode.hpp`) | Extension interface for custom drawing submodes |
| `SpriteScriptRuntime` (`src/SpriteScriptRuntime.hpp`) | Procedural sprite expression/script evaluator |
| `SpriteModeLibrary` (`src/SpriteModeLibrary.hpp`) | Reusable sprite preset & tool library |
