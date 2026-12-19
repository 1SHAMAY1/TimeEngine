# 2D Visual & UI Asset Editors

> Covers **7 core editors**: Texture, Sprite, SpriteSheet, FlipBook, TileSet, Font, and UIAsset.

---

## Quick Reference

| Editor | Extension | Imports | Reimport | Base Class | Runtime Header |
|---|---|---|---|---|---|
| **Texture** | `.tetexture` | `.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp` | Yes | `AssetEditor` | `Texture.hpp`, `TextureSerializer.hpp` |
| **Sprite** | `.tesprite` | — | No | `AssetEditor` | `Sprite.hpp`, `SpriteSerializer.hpp` |
| **SpriteSheet** | `.tesheet` | — | No | `AssetEditor` | `SpriteSheet.hpp`, `SpriteSheetSerializer.hpp` |
| **FlipBook** | `.teflipbook` | — | No | `AssetEditor` | `FlipBookAnimation.hpp` |
| **TileSet** | `.tetileset` | — | No | `AssetEditor` | `TileSetAsset.hpp` |
| **Font** | `.tefont` | `.ttf`, `.otf` | Yes | `AssetEditor` | `FontAsset.hpp` |
| **UIAsset** | `.teui`, `.tecanvas` | — | No | `DualViewAssetEditor` | `UIAsset.hpp` |

---

## 1. Texture (`TextureAssetEditor`)
- **Designer:** Import raw images via Content Browser; configure filtering, wrap mode, mipmaps/sRGB, and preview texture dimensions/channels. Supports **Reimport** from original source path.
- **Programmer:** `TextureAssetEditor.hpp` | Loads/saves via `TextureSerializer` and `Texture2D`.

## 2. Sprite (`SpriteAssetEditor`)
- **Designer:** Assign a source `.tetexture` (undoable via `ChangeAssetTextureCommand`), define custom UV crop bounds, pivot point, and 2D collider shapes.
- **Programmer:** `SpriteAssetEditor.hpp` | Runtime `Sprite` + `SpriteSerializer`.

## 3. SpriteSheet (`SpriteSheetAssetEditor`)
- **Designer:** Slice a source texture into grid/cell frames (rows, columns, padding, frame indices) with live frame preview for animations and tile palettes.
- **Programmer:** `SpriteSheetAssetEditor.hpp` | Runtime `SpriteSheet` + `SpriteSheetSerializer`.

## 4. FlipBook (`FlipBookAssetEditor`)
- **Designer:** Build 2D frame-by-frame animation sequences from a `.tesheet`, adjust FPS/looping, scrub playback, and attach timeline animation events. Save with `Ctrl+S`.
- **Programmer:** `FlipBookAssetEditor.hpp` | Runtime `FlipBookAnimation` (consumed by `AnimationStateMachine2D` and 2D sprite animators).

## 5. TileSet (`TileSetAssetEditor`)
- **Designer:** Define tile grid dimensions, source texture atlas, per-tile collision/metadata flags, and palette definitions for 2D tilemaps.
- **Programmer:** `TileSetAssetEditor.hpp` | Runtime `TileSetAsset`.

## 6. Font (`FontAssetEditor`)
- **Designer:** Import `.ttf` / `.otf` fonts into baked glyph atlas `.tefont` assets; tune pixel size, glyph range, and preview rendered text. Supports **Reimport**.
- **Programmer:** `FontAssetEditor.hpp` | Runtime `FontAsset`.

## 7. UIAsset (`UIAssetEditor`)
- **Designer:** Dual-view visual UI layout canvas (`.teui` / `.tecanvas`) with live viewport preview, widget hierarchy, layout anchors, and synchronized declarative script/code view.
- **Programmer:** `Editor/Panels/UIAssetEditor.hpp` (inherits `DualViewAssetEditor`) | Runtime `UIAsset`.

```cpp
// Load any visual asset via AssetManager
auto sprite = AssetManager::Load<Sprite>("Assets/Hero.tesprite");
auto flipbook = AssetManager::Load<FlipBookAnimation>("Assets/HeroRun.teflipbook");
```
