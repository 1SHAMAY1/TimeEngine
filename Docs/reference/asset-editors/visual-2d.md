# Visual 2D Asset Editors

All screenshots below are captured directly from `Resources/Media/EditorScreenshots/OpenGL/`.

## Texture

`TextureAssetEditor` (`Engine/Source/Framework/Application/Include/TextureAssetEditor.hpp`) imports and wraps `.png`, `.jpg`, `.jpeg`, `.tga`, and `.bmp` images with filtering, wrapping, mipmap, and reimport controls.

![Texture Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/Texture2D.png)

## Sprite

`SpriteAssetEditor` (`Engine/Source/Framework/Application/Include/SpriteAssetEditor.hpp`) links a Texture `.teasset` and defines UV crop bounds, pivot anchor point, Pixels Per Unit (PPU), and custom 2D physics polygon colliders (with **Preview**, **Pivot Tool**, and **Collider Editor** modes).

![Sprite Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/Sprite.png)

## Sprite Sheet

`SpriteSheetAssetEditor` (`Engine/Source/Framework/Application/Include/SpriteSheetAssetEditor.hpp`) slices atlas textures into indexed grid frames and named clips consumed by `AnimatedSpriteComponent`.

![Sprite Sheet Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/SpriteSheet.png)

## FlipBook Animation

`FlipBookAssetEditor` (`Engine/Source/Framework/Application/Include/FlipBookAssetEditor.hpp`) sequences sprite frames with per-frame durations, looping, and live preview playback for `FlipBookComponent`.

![FlipBook Animation Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/FlipBookAnimation.png)

## TileSet

`TileSetAssetEditor` (`Engine/Source/Framework/Application/Include/TileSetAssetEditor.hpp`) defines tile regions, collision flags, and autotile terrain bitmasks for `TilemapComponent`.

![TileSet Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/TileSetAsset.png)

## Font

`FontAssetEditor` (`Engine/Source/Framework/Application/Include/FontAssetEditor.hpp`) imports `.ttf` and `.otf` font files and configures glyph rasterization and atlas settings with reimport support.

![Font Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/Font.png)

## Materials (4 Editors)

Registered in `Engine/Source/Framework/Application/Source/Editor/MaterialAssetEditor.cpp` (built directly into core — previously `MaterialSystemPlugin`):
- **`MaterialAssetEditor`** — Dual-view material editor with **Code View**, **Graph View**, live preview sphere, **Light Tester**, and diagnostics.
- **`MaterialModuleAssetEditor`** — Reusable shader/material building blocks (Code + Graph views).
- **`MaterialInstanceAssetEditor`** — Lightweight parameter overrides inheriting from a parent `Material`.
- **`MaterialParamCollectionAssetEditor`** — Global parameter sets shared across multiple materials.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/Material.png" alt="Material Editor Code View" />
    <p><strong>Material</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/Material_Graph.png" alt="Material Editor Graph View" />
    <p><strong>Material</strong> (Graph View + Light Tester)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/MaterialModule.png" alt="Material Module Code View" />
    <p><strong>MaterialModule</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/MaterialModule_Graph.png" alt="Material Module Graph View" />
    <p><strong>MaterialModule</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/MaterialInstance.png" alt="Material Instance Editor" />
    <p><strong>MaterialInstance</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/MaterialParamCollection.png" alt="Material Parameter Collection Editor" />
    <p><strong>MaterialParamCollection</strong></p>
  </div>
</div>

## UI Asset

`UIAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/Panels/UIAssetEditor.cpp`) is a dual-view editor for pure-ECS `UIAsset` (`m_Components`) files combining an **ECS Hierarchy** (visibility eye toggles, inline add-child controls), **Visual Node Graph** / **Code View**, **UI Preview (9-Slice & Auto-Scale)** with aspect presets (`1080p`, `720p`, `9:16`, `4K`), **ViewModel Bindings**, `Asset:*` pickers, inline `TEColor` swatch/hex editing, and **Class Defaults**.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/UIAsset.png" alt="UI Asset Editor Code View" />
    <p><strong>UIAsset</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/UIAsset_Graph.png" alt="UI Asset Editor Graph View" />
    <p><strong>UIAsset</strong> (Graph View + Live UI Preview)</p>
  </div>
</div>
