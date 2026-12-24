# TileSet Editor (`.tetileset`)

> **What it is:** The TileSet Editor turns a `.tetexture` atlas into a reusable palette of tiles for 2D tilemaps—complete with per-tile collision shapes, animated tiles, multi-tile props, and autotile terrain rules.  
> **Supported Imports:** None (create a `.tetileset` asset and pick a `.tetexture` atlas inside)  
> **Reimport Support:** No  
> **Connects to:** [Texture Editor](TextureEditor.md) (input) -> 2D Tilemaps

---

## 1. Plain-English Overview

A **TileSet (`.tetileset`)** is the master palette for building 2D levels on a grid.

The editor is split into two halves:
- **Left Pane (Atlas):** Pick the atlas `.tetexture`, set tile sizes, click **Slice Grid**, and click tiles to select them (**Shift+Click** to multi-select).
- **Right Pane (3 Modes):**
  - **Select:** Inspect a tile, edit its collision/animation in **Edit Tile...**, or click **Register as Prop**.
  - **Props:** Manage single-tile or multi-tile stamps (trees, houses, pillars) with a **Blocks Movement** flag.
  - **Terrains:** Set up 3x3 neighbor autotile rules (`NW`, `N`, `NE`, `W`, `E`, `SW`, `S`, `SE`) for automatic edge/corner painting.

---

## 2. Settings & Modes Permutation Matrix

### Tile Collision Setup (in **Edit Tile...** modal)

| If you want a tile to... | Is Collidable | Collision Shape | Preset / Action |
|---|---|---|---|
| **Be purely decorative (walk through it)** | Off (`false`) | `None` | — |
| **Block the whole square** (walls, solid ground) | On (`true`) | `Full Box` | Solid green outline |
| **Block only the top half** (thin platform / ledge) | On (`true`) | `Custom Polygon` | Click **Half Top** preset |
| **Act as a ramp going up to the right** | On (`true`) | `Custom Polygon` | Click **Slope L** preset |
| **Act as a ramp going down to the right** | On (`true`) | `Custom Polygon` | Click **Slope R** preset |
| **Have any custom shape** | On (`true`) | `Custom Polygon` | **L-Click** to add/drag points, **R-Click** to remove (min 3) |

### Inspector Tabs (Right Pane)

| Tab | What it's for | Key Controls |
|---|---|---|
| **Select** | Inspect one tile, edit collision & animation, create props | **Edit Tile...**, **Register as Prop** |
| **Props** | Multi-tile objects (like a 2x3 tree) | **Name**, **Category**, **Blocks Movement**, **Add Selected Tile** (`OffX`/`OffY`), **Delete Prop** |
| **Terrains** | Autotiling rules for connected ground/walls | **Add Terrain**, 3x3 **Neighbor Connection Mask** checkboxes, **Bind to Selected Tile** |

---

## 3. Step-by-Step Recipes

### Recipe A: Slice a tileset atlas
1. Open your `.tetileset` asset.
2. In the left pane, pick your `.tetexture` in **Texture** (this auto-fills **Atlas W** and **Atlas H**).
3. Enter **Tile W**, **Tile H** (and **Margin** / **Spacing** if your atlas has borders or gaps).
4. Click **Slice Grid**.
5. Click **Save Asset**.

### Recipe B: Make an animated water tile
1. Click the first water tile on the atlas.
2. In the **Select** tab, click **Edit Tile...**.
3. Check **Animated Tile (water, lava, torch)**.
4. Set **FPS** (default `8.0`).
5. Click **Add Frame** for each extra frame and enter its **Tile ID**.
6. Click **Done**, then **Save Asset**. The tile now animates live on the atlas with a blue outline!

### Recipe C: Register a multi-tile prop (like a tree)
1. On the atlas, click the first tile of the tree, then **Shift+Click** the remaining tiles.
2. In the **Select** tab, click **Register as Prop**.
3. Switch to the **Props** tab to name it, set its **Category**, and check **Blocks Movement** if solid.
4. Click **Save Asset**.

### Recipe D: Set up an autotile terrain rule
1. Switch to the **Terrains** tab and click **Add Terrain**.
2. Name your terrain (e.g., `Grass`).
3. Check the 3x3 neighbor boxes (`NW`, `N`, `NE`, `W`, `E`, `SW`, `S`, `SE`) representing where matching neighbor tiles touch this tile.
4. Click the matching tile on the atlas, then click **Bind to Selected Tile**.
5. Repeat for other edge/corner tiles and click **Save Asset**.

---

## 4. Common Mistakes & Troubleshooting

- **"Warning: 'Is Collidable' is OFF — shape is inactive at runtime."**  
  You selected `Full Box` or `Custom Polygon` while **Is Collidable** was unchecked. Turn **Is Collidable** on!
- **"Assigned texture unloaded (GPU ID: 0)"**  
  The atlas `.tetexture` isn't loaded. Open it in the [Texture Editor](TextureEditor.md) and reimport it.
- **I can't remove a polygon vertex.**  
  Right-clicking only deletes a vertex when the polygon has more than 3 points.
