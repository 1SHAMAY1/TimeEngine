# Font Editor (`.tefont`)

> **What it is:** The Font Editor imports `.ttf` or `.otf` font files and bakes them into a glyph atlas texture (`.tefont`) for crisp in-game text and UI labels.  
> **Supported Imports:** `.ttf`, `.otf`  
> **Reimport Support:** Yes (select a new font or **Rebake Atlas**)  
> **Connects to:** [UI Asset Editor](UIAssetEditor.md), HUDs, menus, text rendering

---

## 1. Plain-English Overview

A **Font Asset (`.tefont`)** takes a vector font file (`.ttf` or `.otf`) and pre-renders every character into a single image atlas so TimeEngine can draw text fast at runtime.

You can also store **multiple styles** (like Regular, Bold, Italic) inside a single `.tefont` asset and preview your text live before saving.

---

## 2. Settings & Modes Permutation Matrix

### Import Settings (When first importing a `.ttf` / `.otf`)

| If your text will be... | Font Size (px) | Atlas Size |
|---|---|---|
| **Small body text / dense UI** | `16` – `24` | `512 x 512` |
| **Standard HUD & menu text (default)** | `32` | `1024 x 1024` |
| **Large titles / high-DPI 4K text** | `48` – `128` | `2048 x 2048` |

### Editor Controls

| Control | What it does |
|---|---|
| **Style dropdown / Rename / Delete / Add** | Manage multiple font styles inside one `.tefont` asset |
| **Select TTF File...** | Pick a `.ttf` or `.otf` file and bake it immediately at the current **Size** |
| **Size (`12` – `128 px`)** | Target glyph pixel size (only takes effect after clicking **Rebake Atlas**) |
| **Rebake Atlas** | Re-generates the glyph atlas texture using the new **Size** |
| **Live Typography Preview + Scale (`0.5x` – `3.0x`)** | Type sample text and test wrapping/scaling without changing the baked asset |

---

## 3. Step-by-Step Recipes

### Recipe A: Bake a font at a sharper size
1. Open your `.tefont` asset.
2. Adjust **Size** (e.g., from `32 px` to `48 px`).
   - Notice the hint: *"Pending bake size: ... — click 'Rebake Atlas' to apply."*
3. Click **Rebake Atlas**.
4. Check the **Glyph Atlas Texture** preview on the right and the **Live Typography Preview** on the left.
5. Click **Save Font**.

### Recipe B: Add a second style (like Bold) to the same Font Asset
1. Type `Bold` in the **New style...** box and click **Add**.
2. Click **Select TTF File...** and pick your bold `.ttf` or `.otf`.
3. Adjust **Size** if needed and click **Rebake Atlas**.
4. Click **Save Font**.

---

## 4. Common Mistakes & Troubleshooting

- **I changed the Size slider, but the text didn't get sharper!**  
  Changing **Size** sets a pending bake size—you must click **Rebake Atlas** to rebuild the atlas texture, then click **Save Font**.
- **"(No Atlas Generated - select a TTF file to bake)"**  
  Click **Select TTF File...** and pick a valid `.ttf` or `.otf` file.
- **I can't delete the font style.**  
  The **Delete** button is only shown when you have more than 1 style, so the asset always has at least one style.
