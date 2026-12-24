# SpriteSheet Editor (`.tesheet`)

> **What it is:** The SpriteSheet Editor slices a single `.tetexture` image into multiple rectangular frames (**SubFrames**) so a FlipBook can animate them.  
> **Supported Imports:** None (create a `.tesheet` asset and pick a `.tetexture` inside)  
> **Reimport Support:** No  
> **Connects to:** [Texture Editor](TextureEditor.md) (input) -> [FlipBook Animation Editor](FlipBookAnimationEditor.md) (output)

---

## 1. Plain-English Overview

A **SpriteSheet (`.tesheet`)** is a **slicer only**. It takes one image containing lots of poses (like a walk cycle grid) and draws cyan boxes around every frame.

> **Important:** A SpriteSheet does **not** play animations by itself. Once you slice your frames here, create a [FlipBook (`.teflipbook`)](FlipBookAnimationEditor.md) to animate them.

---

## 2. Settings & Modes Permutation Matrix

### Slicing Methods

| If your art is... | Use this button | What to configure |
|---|---|---|
| **Evenly spaced rows & columns** (e.g. 32x32 or 64x64 grid) | **Slice Grid** | Set **Cell Width**, **Cell Height**, **Padding X/Y**, **Offset X/Y** |
| **Irregular sizes or packed tightly with empty space** | **Auto Contour Slice** | Automatically detects non-transparent islands (alpha threshold `0.05`) |

### Grid Parameter Reference

| Setting | Plain-English Meaning | Minimum |
|---|---|---|
| **Cell Width** | Width of one frame in pixels | `1` |
| **Cell Height** | Height of one frame in pixels | `1` |
| **Padding X** | Empty gap (in pixels) *between* columns | `0` |
| **Padding Y** | Empty gap (in pixels) *between* rows | `0` |
| **Offset X** | Margin (in pixels) from the left edge before frame 1 | `0` |
| **Offset Y** | Margin (in pixels) from the top edge before frame 1 | `0` |

> **Tip:** Changing any grid number automatically re-slices the grid and updates the cyan overlay boxes live!

---

## 3. Step-by-Step Recipes

### Recipe A: Slice a standard grid sprite sheet (e.g., 64x64 frames)
1. Open your `.tesheet` asset.
2. Assign your `.tetexture` in **Source Texture** (or name the `.tesheet` the same as the `.tetexture` in the same folder to auto-link).
3. Enter **Cell Width** = `64` and **Cell Height** = `64`.
4. Leave **Padding X/Y** and **Offset X/Y** at `0` (unless your sheet has gaps or borders).
5. Look at the **Slice Overlay Preview** on the right—use **Zoom** (`20%` – `400%`) to verify the cyan boxes line up with every frame.
6. Click **Save SpriteSheet**.

### Recipe B: Slice an irregular / packed sprite sheet
1. Assign your `.tetexture` in **Source Texture**.
2. Click **Auto Contour Slice**.
3. Check **SubFrames (`N` frames)** in the left panel and inspect the cyan boxes on the right.
4. Click **Save SpriteSheet**.

---

## 4. Common Mistakes & Troubleshooting

- **The cyan boxes are drifting off the art as you go right/down.**  
  Your sheet has gaps between frames or a border around the outside. Adjust **Padding X/Y** (gap between frames) and **Offset X/Y** (border before the first frame).
- **No frames show up (`0 frames`).**  
  Check that **Source Texture** is assigned and that **Cell Width / Cell Height** are not bigger than the image.
- **How do I play this animation?**  
  Open or create a `.teflipbook` asset in the [FlipBook Animation Editor](FlipBookAnimationEditor.md) and pick this `.tesheet` as its source.
