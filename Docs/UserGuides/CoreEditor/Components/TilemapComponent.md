# TilemapComponent

> **What it is:** Renders and manages a multi-layer 2D tile grid using a TileSet `.teasset`, with optional auto-generated colliders, autotiling, flood fill, prop stamping, and TMX import.  
> **Header:** `Engine/Source/Runtime/Scene/Include/TilemapComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `Tilemap Layer`

---

## 1. Plain-English Overview

Use **`TilemapComponent`** to build entire 2D levels on a grid—ground, walls, background layers, decorations, and water—all powered by one TileSet `.teasset`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Grid Width / Height** (`GridWidth`, `GridHeight`) | `int` | `32` x `32` | Number of tiles horizontally and vertically |
| **Tile Size** (`TileSize`) | `TEVector2` | `(32, 32)` | Size of one tile cell |
| **Auto Colliders** (`AutoColliders`) | `bool` | `true` | Automatically generates collider entities for collidable tiles |
| **TileSet Asset** (`TileSetHandle`) | `AssetHandle` | `0` | Reference to your TileSet `.teasset` |
| **Material Asset** (`MaterialHandle`) | `AssetHandle` | `0` | Optional Material `.teasset` override |

| If you want... | Layer `bIsCollidable` | `AutoColliders` | Operation |
|---|---|---|---|
| **Solid ground / walls** | `true` | `true` | Paint tiles or `PaintAutotile()` |
| **Decorative background layer** | `false` | `true` or `false` | Put on a lower `ZIndex` |
| **Fill a big room quickly** | `true` or `false` | `true` | `FillRect()` or `FloodFill()` |
| **Place a multi-tile tree/house** | Per prop | `true` | `StampProp()` |

---

## 3. Step-by-Step Recipes

### Recipe A: Set Up a Level Tilemap
1. Create an entity named `LevelTilemap`.
2. Add **`TilemapComponent`**.
3. Assign your TileSet `.teasset` in **TileSet Asset**.
4. Set **Grid Width**, **Grid Height**, and **Tile Size** to match your atlas.
5. Keep **Auto Colliders** checked for solid ground layers.

### Recipe B: Add a Non-Collidable Background Layer
Call `AddLayer("Background", -1, false)` so tiles render behind gameplay without blocking movement.

---

## 4. Common Mistakes & Troubleshooting

- **My player walks right through walls.**  
  Check that **Auto Colliders** is `true` on the component and that the layer's `bIsCollidable` flag is `true`.
- **No tiles draw.**  
  Make sure **TileSet Asset** (`TileSetHandle`) is assigned to a valid TileSet `.teasset`.
