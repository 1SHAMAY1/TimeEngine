# SpriteEditorPlugin Architecture

The `SpriteEditorPlugin` is a standalone 2D sprite creation, pixel art studio, and vector path editing plugin for TimeEngine.

> [!NOTE]
> In short, **SpriteEditorPlugin** provides an in-engine creative studio for 2D game development without cluttering the core engine runtime. It features a Piskel-inspired multi-frame pixel art studio, bezier/polygonal vector shape tools, and headless/dialog PNG sprite sheet export pipelines.

---

## 🏛️ Subsystem Architecture

```mermaid
flowchart TD
    Plugin["SpriteEditorPlugin (IPlugin)"] --> Mode["SpriteMode (EditorMode)"]
    Mode --> Layer["SpriteEditorLayer (TimeGUI Layer)"]
    Mode --> ExportLayer["SpriteExportLayer (Layer Modal)"]
    
    subgraph Modular Submodes
        Mode --> SubPixel["PixelPaintSubmode (Piskel Studio)"]
        Mode --> SubVector["VectorEditorSubmode (Shapes & Paths)"]
        Mode --> SubTScript["TScriptSubmode (Procedural TScript)"]
    end

    subgraph CLI & Automation
        Plugin --> CLI["SpriteCLICommand (ICLICommand)"]
        Mode --> MCP["SpritePixelMCPTools (TE_REGISTER_MCP_TOOL)"]
    end
```

---

## 📂 Component Directory Breakdown

```
Engine/Plugins/SpriteEditorPlugin/
├── SpriteEditorPlugin.teplugin       # Standalone plugin manifest
├── ARCHITECTURE.md                  # Plugin architecture documentation
└── src/
    ├── SpriteEditorPlugin.hpp/.cpp   # Plugin entry point (IPlugin lifecycle)
    ├── SpriteEditorLayer.hpp/.cpp    # Standalone editor layer & toolbar
    ├── SpriteMode.hpp/.cpp           # State controller & undo/redo manager
    ├── SpriteEditorTypes.hpp         # PixelLayer, PixelFrame, and Vector structs
    ├── SpriteEditorUtils.hpp/.cpp   # Shared raster, shaded primitives, 9-slice, outline & palette utilities
    ├── CLI/
    │   └── SpriteCLICommand.hpp/.cpp # Headless ICLICommand ("sprite") registered in CLIRegistry
    ├── Submodes/
    │   ├── ISubmode.hpp              # Base lifecycle interface for submodes
    │   ├── PixelPaintSubmode.hpp/.cpp# Piskel-style pixel art & animation studio
    │   ├── VectorEditorSubmode.hpp/.cpp # Vector shapes, anchors & boolean operations
    │   ├── SpriteTScriptHost.hpp/.cpp # TScript host, single RGBA buffer, Variables & templates
    │   └── TScriptSubmode.hpp/.cpp   # TScript editor, live preview & Variables inspector
    ├── Dialogs/
    │   └── SpriteExportLayer.hpp/.cpp# Standalone PNG & Spritesheet export layer
    └── MCP/
        └── SpritePixelMCPTools.cpp   # Declarative macro-based AI tools (TE_REGISTER_MCP_TOOL)
```

---

## 🎨 Key Subsystems & Features

### 1. Pixel Art Studio (`PixelPaintSubmode`)
* **Tool Palette**: 1–4px Pen, Vertical Mirror Symmetry Pen, Paint Bucket, Global Color Replace, Dithering Pen, Eraser, Line, Rect, Circle, and Color Picker.
* **Animation Strip**: Thumbnail frame cards, duplicate, delete, and Onion Skinning ghosting.
* **Live Animated Preview**: Real-time looping preview with 1–30 FPS slider.
* **Multi-Layer System**: Layer stack with opacity controls and visibility toggles (`👁️`).
* **Transform Operations**: Flip Horizontal/Vertical, Rotate 90° CW.
* **Canvas Resize Modal**: Aspect ratio preservation and crop vs expand grid anchor settings.

### 2. Export Pipeline (`SpriteExportLayer`)
* Inherits from `TE::Layer`.
* Supports both **Single Active Frame** export and multi-frame **Animation Spritesheet** generation (calculates optimal Column × Row grid).
* Directly rasterizes layered frames to 32-bit RGBA `.png` using `stb_image_write`.

### 3. Headless CLI & Automation (`SpriteCLICommand` / `SpritePixelMCPTools`)
* **`SpriteCLICommand`** (`ICLICommand`) is registered with `CLIRegistry` in `SpriteEditorPlugin::OnLoad()` and unregistered in `OnUnload()`.
* Supports `TimeEngineCLI sprite list-templates`, `run-tscript`, and `export-template` with plain `key=value` output (zero JSON dependency).
* `TimeEngineCLI` discovers and loads `SpriteEditorPlugin` dynamically via `PluginManager` — no hardcoded plugin DLL paths.
* `SpritePixelMCPTools` uses `TE_REGISTER_MCP_TOOL` to expose pixel editing functions over JSON-RPC 2.0.
