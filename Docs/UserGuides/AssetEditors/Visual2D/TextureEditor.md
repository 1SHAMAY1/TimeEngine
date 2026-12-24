# Texture Editor (`.tetexture`)

> **What it is:** The Texture Editor controls how TimeEngine imports and draws a raw image file.  
> **Supported Imports:** `.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp`  
> **Reimport Support:** Yes (**Reimport** or **Reimport With New Source...**)  
> **Connects to:** [Sprite Editor](SpriteEditor.md), [SpriteSheet Editor](SpriteSheetEditor.md), [TileSet Editor](TileSetEditor.md), [UI Asset Editor](UIAssetEditor.md)

---

## 1. Plain-English Overview

Whenever you bring a raw image (like a PNG or JPG) into TimeEngine, it becomes a **`.tetexture` asset**. Think of this editor as the "display settings" for that picture.

Use the Texture Editor when you want to:
- Make pixel art look sharp instead of blurry.
- Make a background or floor pattern tile seamlessly.
- Turn on mipmaps so large textures do not shimmer when zoomed far out.
- Fix dark halos around transparent edges using **Premultiplied Alpha**.
- Preview individual color channels (**R**, **G**, **B**, **A**) and test tiling right inside the editor.
- Swap or reload the original image file without breaking any Sprites or TileSets that already use it.

> **Important:** Saving changes in the Texture Editor writes them to the `.tetexture` asset. Click **Save** in the left panel when you are done.

---

## 2. Settings & Modes Permutation Matrix

Use this table to pick the exact combination of settings for your art:

| If you want... | Filter Mode | Wrap Mode | Generate Mipmaps | Premultiplied Alpha |
|---|---|---|---|---|
| **Crisp pixel art character / icon** | `Nearest (Point / Pixel Art)` | `Clamp To Edge` | Off (`false`) | Off (unless exported premultiplied) |
| **Seamless repeating pixel art floor / wall** | `Nearest (Point / Pixel Art)` | `Repeat` | Off (`false`) | Off |
| **Smooth painted / HD sprite or UI icon** | `Linear (Bilinear)` | `Clamp To Edge` | Off (`false`) | Off (or On if dark fringes appear) |
| **Seamless repeating HD ground / wallpaper** | `Linear (Bilinear)` | `Repeat` | On (`true`) if zoomed far out, else Off | Off |
| **Symmetric repeating pattern (no visible seam)** | `Linear (Bilinear)` or `Nearest` | `Mirrored Repeat` | Optional | Off |
| **Sprite with dark outlines around transparent edges** | Match your art style | `Clamp To Edge` | Off | On (`true`) |

### Preview Controls (Do NOT change the saved file)
These controls on the right side only affect how the preview canvas looks while you inspect the image:
- **Channels (`R`, `G`, `B`, `A`):** Uncheck any channel to hide it and inspect alpha masks or color channels.
- **Zoom (`10%` – `500%`):** Zoom in/out. Click **Reset Zoom** to return to `100%`.
- **UV Tiling (`0.5x` – `4.0x`):** Preview how your **Wrap Mode** behaves when repeated. Click **Reset Tiling** to return to `1.0x`.

---

## 3. Step-by-Step Recipes

### Recipe A: Set up a crisp pixel art image
1. Double-click your `.tetexture` asset to open the Texture Editor.
2. In **Sampling Settings**, change **Filter Mode** to `Nearest (Point / Pixel Art)`.
3. Change **Wrap Mode** to `Clamp To Edge` (so edges do not bleed across).
4. Leave **Generate Mipmaps** unchecked.
5. Click **Save**.

### Recipe B: Test a seamless tileable background
1. Set **Wrap Mode** to `Repeat` (or `Mirrored Repeat` to flip alternating tiles).
2. On the right panel, drag **UV Tiling** up to `2.0x` or `3.0x`.
3. Look for seams where the edges meet.
4. Click **Reset Tiling** when done, then click **Save**.

### Recipe C: Update the image after editing it in Photoshop / Aseprite
- **Same file path:** Click **Reimport**. TimeEngine reloads the original image from disk.
- **Different file path:** Click **Reimport With New Source...**, pick the new `.png`/`.jpg`/`.jpeg`/`.tga`/`.bmp`, and TimeEngine updates the asset while keeping all links intact.

---

## 4. Common Mistakes & Troubleshooting

- **My pixel art looks blurry!**  
  The default **Filter Mode** is `Linear (Bilinear)`. Switch it to `Nearest (Point / Pixel Art)` and click **Save**.
- **Thin unwanted lines appear on the edges of my sprite.**  
  The default **Wrap Mode** is `Repeat`, which wraps pixels from the opposite edge. Switch **Wrap Mode** to `Clamp To Edge`.
- **Preview says `"Texture GPU Handle Unloaded (ID: 0)"`.**  
  The texture failed to upload to the GPU (often because the source image path is missing or invalid). Try **Reimport** or **Reimport With New Source...**.
- **My preview looks black/invisible.**  
  Check the **R / G / B / A** checkboxes at the top of the preview panel—one or more channels may be turned off.
- **Changes didn't stick after closing the tab.**  
  Make sure you clicked **Save** in the left panel.
