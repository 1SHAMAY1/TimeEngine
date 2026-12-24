# 2D Visual & UI Asset Editors

Welcome to the **Visual 2D & UI** guide hub! This page helps you pick the right asset type for whatever you are building in TimeEngine, then sends you straight to a step-by-step guide for that editor.

---

## Which Visual2D Asset Should I Use?

Think of your 2D art like a pipeline from **raw image** to **playable game object**:

| If you want to... | Use this Editor | File Extension | Connects to |
|---|---|---|---|
| **Bring a raw image into the engine** (`.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp`) and control sharpness, tiling, or mipmaps | [Texture Editor](Visual2D/TextureEditor.md) | `.tetexture` | Sprites, SpriteSheets, TileSets, UI |
| **Display a single image** (a hero, prop, tree, or icon) with a custom crop, pivot point, or 2D physics collider | [Sprite Editor](Visual2D/SpriteEditor.md) | `.tesprite` | Scene entities (`SpriteRenderer`), UI |
| **Chop one big image into frames** (a character sheet or item sheet) so you can animate it later | [SpriteSheet Editor](Visual2D/SpriteSheetEditor.md) | `.tesheet` | FlipBooks |
| **Play a frame-by-frame 2D animation** (walk, jump, attack, idle) with speed, looping, and gameplay events | [FlipBook Animation Editor](Visual2D/FlipBookAnimationEditor.md) | `.teflipbook` | `FlipBookComponent`, `AnimationStateMachine2D` |
| **Build a 2D level grid** with ground tiles, collision shapes, animated water/lava, multi-tile props, and autotiling | [TileSet Editor](Visual2D/TileSetEditor.md) | `.tetileset` | 2D Tilemaps |
| **Import a font** (`.ttf`, `.otf`) and bake it into a crisp atlas for text and HUD labels | [Font Editor](Visual2D/FontEditor.md) | `.tefont` | UI Text, Menus, HUDs |
| **Design a HUD, menu, or UI screen** with layout preview, responsive DPI scaling, scripts, and ViewModel data bindings | [UI Asset Editor](Visual2D/UIAssetEditor.md) | `.teui`, `.tecanvas` | Scene UI / Menus / HUDs |
| **Author surface colors, roughness, parameters, and optional TScript** (plus Modules, Instances, Param Collections) | [Material Editor](Visual2D/MaterialEditor.md) | `.teasset` | 2D Surfaces / Sprites / Light Tester |

---

## Quick Comparison: Sprite vs. SpriteSheet vs. FlipBook vs. TileSet

It is easy to mix these up when you are getting started. Here is the simple rule:

- **Texture (`.tetexture`)** = *The raw picture on disk*, plus how the GPU draws it (blurry vs. crispy pixels, repeating vs. clamped edges).
- **Sprite (`.tesprite`)** = *One cut-out picture* from a Texture, plus where its anchor (pivot) is and its collision outline.
- **SpriteSheet (`.tesheet`)** = *A cookie cutter* that slices one Texture into many rectangular sub-frames. It does **not** animate by itself.
- **FlipBook (`.teflipbook`)** = *The flipbook movie* that plays sub-frames from a SpriteSheet at a chosen FPS, with looping and event notifies.
- **TileSet (`.tetileset`)** = *A box of LEGO bricks* for painting 2D levels on a grid, with per-tile collision, animated tiles, multi-tile props, and autotile terrain rules.

---

## Typical Workflows

### Static Object (Tree, Crate, Pick-up)
1. Import your `.png` -> creates a **Texture (`.tetexture`)**.
2. Create a **Sprite (`.tesprite`)** -> pick the Texture, set **Pivot**, optionally add a **2D Physics Polygon Collider**.

### Animated Character (Walk, Idle, Attack)
1. Import your character strip `.png` -> creates a **Texture (`.tetexture`)**.
2. Create a **SpriteSheet (`.tesheet`)** -> pick the Texture, slice it into frames with **Slice Grid** or **Auto Contour Slice**.
3. Create a **FlipBook (`.teflipbook`)** -> pick the SpriteSheet, click frames to build the animation, set **FPS** and **Loop Mode**, and add **Notify** events (like `Footstep` or `HitboxOn`).

### 2D Tilemap Level
1. Import your tileset atlas `.png` -> creates a **Texture (`.tetexture`)**.
2. Create a **TileSet (`.tetileset`)** -> pick the Texture, slice the grid, configure tile collisions / animated tiles / props / terrains.

### Game HUD or Main Menu
1. Import a `.ttf` or `.otf` font -> creates a **Font (`.tefont`)**.
2. Create a **UI Asset (`.teui` / `.tecanvas`)** -> add UI components, test at `1080p` / `720p` / `9:16` / `4K`, and bind ViewModel fields.

---

## Loading Visual2D Assets in Code

```cpp
// Load any visual asset via AssetManager
auto sprite = AssetManager::Load<Sprite>("Assets/Hero.tesprite");
auto flipbook = AssetManager::Load<FlipBookAnimation>("Assets/HeroRun.teflipbook");
```

---

## All Visual2D Guides

- [Texture Editor (`.tetexture`)](Visual2D/TextureEditor.md)
- [Sprite Editor (`.tesprite`)](Visual2D/SpriteEditor.md)
- [SpriteSheet Editor (`.tesheet`)](Visual2D/SpriteSheetEditor.md)
- [FlipBook Animation Editor (`.teflipbook`)](Visual2D/FlipBookAnimationEditor.md)
- [TileSet Editor (`.tetileset`)](Visual2D/TileSetEditor.md)
- [Font Editor (`.tefont`)](Visual2D/FontEditor.md)
- [UI Asset Editor (`.teui`, `.tecanvas`)](Visual2D/UIAssetEditor.md)
- [Material Editor (`.teasset`)](Visual2D/MaterialEditor.md)
