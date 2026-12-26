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
