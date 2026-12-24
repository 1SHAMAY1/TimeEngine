# Sprite Editor (`.tesprite`)

> **What it is:** The Sprite Editor turns a Texture (`.tetexture`) into a single usable 2D image with a custom crop, pivot point, world scale (PPU), and optional 2D physics polygon collider.  
> **Supported Imports:** None (create a `.tesprite` asset and pick a `.tetexture` inside)  
> **Reimport Support:** Has a **Reimport Texture** button for the linked `.tetexture`  
> **Connects to:** [Texture Editor](TextureEditor.md), Scene entities, 2D Physics

---

## 1. Plain-English Overview

A **Sprite (`.tesprite`)** is a single cut-out image that you place in your game world.

Use the Sprite Editor when you want to:
- Pick which `.tetexture` image the sprite displays.
- Crop a smaller rectangle out of a larger image using **UV Bounds**.
- Choose the **Pivot Anchor Point** (for example, the character's feet so they stand on the ground).
- Set **Pixels Per Unit (PPU)** to control how big the sprite appears in the game world.
- Draw a custom **2D Physics Polygon Collider** directly on the image.

> **Tip:** If you name your sprite the same as a `.tetexture` in the same folder (e.g., `Hero.tesprite` and `Hero.tetexture`), the editor will automatically find and link it for you.

---

## 2. Settings & Modes Permutation Matrix

### Viewport Tool Modes (Right Panel)
Switch between the three radio buttons above the preview canvas:

| Mode | What it shows | How to interact |
|---|---|---|
| **Preview** | Clean sprite image over a checkerboard background | Adjust **Zoom** (`20%` – `500%`) to inspect the image |
| **Pivot Tool** | Yellow crosshair + circle showing the anchor point | **Left-click and drag** anywhere on the canvas to move the pivot |
| **Collider Editor** | Red polygon wireframe + draggable vertex handles | **Left-click and drag** handles to reshape the collider (active vertex turns yellow) |

### Common Setup Matrix

| If you want... | UV Bounds | Pivot Preset | PPU | Collider |
|---|---|---|---|---|
| **Full image centered (crate, icon, coin)** | `0, 0` to `1, 1` | `Center (0.5, 0.5)` | Default (match project, e.g. `32`–`100`) | **Auto Box Contour** or custom vertices |
| **Character or tree standing on ground** | Crop tight around art | `Bottom-Center (0.5, 0.0)` | Match project scale | **Auto Box Contour** or custom polygon |
| **Top-left anchored UI/HUD graphic** | `0, 0` to `1, 1` | `Top-Left (0.0, 1.0)` | Match project scale | None (click **Clear Points**) |
| **One item cropped from an atlas texture** | Adjust `U0, V0, U1, V1` | Choose `Center` or `Bottom-Center` | Match project scale | Custom polygon |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a sprite from a texture
1. Open your `.tesprite` asset.
2. In the left panel, click **Source Texture** and pick your `.tetexture` asset (this action supports **Undo/Redo**).
3. Click **Reset Full Image UVs (0..1)** if you want the whole image.
4. Click **Save Sprite**.

### Recipe B: Put the pivot at a character's feet
1. Click the **Pivot Tool** radio button on the right panel (or click any **Pivot Preset** button).
2. Click **Bottom-Center (0.5, 0.0)** in the left panel—or drag the yellow crosshair directly on the image.
3. Click **Save Sprite**.

### Recipe C: Add a 2D physics polygon collider
1. In the left panel under **2D Physics Polygon Collider**, click **Auto Box Contour** to generate a starting box around your sprite.
   - The right panel automatically switches to **Collider Editor** mode.
2. To add more detail, click **Add Vertex Point** (or **Clear Points** to start over).
3. Drag the red circle handles on the canvas—or fine-tune each `Pt # X` / `Pt # Y` slider in the left panel.
4. Click **Save Sprite**.

---

## 4. Common Mistakes & Troubleshooting

- **"No source texture assigned."**  
  Pick a `.tetexture` in the **Source Texture** picker on the left.
- **"Texture GPU Handle Unloaded (ID: 0)"**  
  The linked `.tetexture` failed to load on the GPU. Click **Reimport Texture** or open the `.tetexture` in the [Texture Editor](TextureEditor.md).
- **My collider doesn't match the image size.**  
  Collider points are stored in normalized sprite space (`-1.0` to `1.0`). Dragging the handles on the canvas automatically maps them to the visible sprite bounds.
- **I accidentally cropped the image.**  
  Click **Reset Full Image UVs (0..1)** in the left panel to show the full texture again.
