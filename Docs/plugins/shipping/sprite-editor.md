<div class="te-plugin-header">
  <img src="../../../Plugins/Shipping/SpriteEditorPlugin/Resources/Icons/PluginIcon.png" alt="SpriteEditorPlugin Icon" />
  <div>
    <strong>Shipping Plugin</strong> · <code>Plugins/Shipping/SpriteEditorPlugin/</code>
  </div>
</div>

# SpriteEditorPlugin

`SpriteEditorPlugin` adds an integrated 2D sprite authoring workspace (**`SpriteMode`** / **`SpriteEditorLayer`**) directly inside TimeEditor, covering pixel art, vector artwork, and procedural TScript sprite generation.

## Architecture & Submodes

All submodes implement `ISubmode` (`Plugins/Shipping/SpriteEditorPlugin/src/Submodes/ISubmode.hpp`):

| Submode | Header | Role |
| :--- | :--- | :--- |
| **Pixel Paint** | `Plugins/Shipping/SpriteEditorPlugin/src/Submodes/PixelPaintSubmode.hpp` | Raster pixel canvas for drawing and animating frame strips. |
| **Vector Editor** | `Plugins/Shipping/SpriteEditorPlugin/src/Submodes/VectorEditorSubmode.hpp` | Vector primitive authoring inside the sprite workspace. |
| **Procedural TScript** | `Plugins/Shipping/SpriteEditorPlugin/src/Submodes/TScriptSubmode.hpp` | Live procedural sprite generation backed by `SpriteTScriptHost`. |

Supporting editor utilities include `SpriteGizmoHelper`, `SpriteExportDialog` / `SpriteExportLayer`, and `SpriteCLICommand` (backing `TimeEngineCLI sprite` commands).

## Editor Mode & Export Captures

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/mode/Sprite_Mode.png" alt="Sprite Mode Overview" />
    <p><strong>Sprite Mode</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/mode/Sprite_Mode_Pixel_Paint.png" alt="Sprite Mode Pixel Paint" />
    <p><strong>Pixel Paint Submode</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/mode/Sprite_Mode_Vector_Editor.png" alt="Sprite Mode Vector Editor" />
    <p><strong>Vector Editor Submode</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/mode/Sprite_Mode_TScript.png" alt="Sprite Mode Procedural TScript" />
    <p><strong>Procedural TScript Submode</strong></p>
  </div>
</div>

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/modal/sprite_export.png" alt="Sprite Export Dialog" />
    <p><strong>Sprite Export</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/modal/sprite_export_single_frame.png" alt="Sprite Export Single Frame" />
    <p><strong>Export Single Frame</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/modal/sprite_export_spritesheet.png" alt="Sprite Export Spritesheet" />
    <p><strong>Export Spritesheet</strong></p>
  </div>
</div>

## CLI Integration

Generate PNG sprites or spritesheets headlessly using `TimeEngineCLI`:

```powershell
# List built-in procedural sprite templates
.\Scripts\Windows\TimeEngineCLI.bat sprite list-templates

# Export a template spritesheet
.\Scripts\Windows\TimeEngineCLI.bat sprite export-template --id <name> --out sprite_sheet.png --sheet

# Run a custom procedural TScript sprite file
.\Scripts\Windows\TimeEngineCLI.bat sprite run-tscript --in custom.teasset --out out.png
```

## Plugin Entry & Tests

`SpriteEditorPlugin` implements `IPlugin` (`OnLoad()`, `OnUnload()`, `RegisterTests()`, `DrawThumbnail(...)`) in `Plugins/Shipping/SpriteEditorPlugin/src/SpriteEditorPlugin.hpp`.
