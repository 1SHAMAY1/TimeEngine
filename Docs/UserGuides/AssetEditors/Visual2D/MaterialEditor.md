# Material Editor (`.teasset`)

> **What it is:** The Material Editor is a dual-view editor for authoring surface colors, parameters, quality tiers, optional reactive TScript logic, and reusable material assets.  
> **Default Extension:** `.teasset` (commit `be605362` unified default asset extensions to `.teasset`)  
> **Also includes:** `MaterialModuleAssetEditor`, `MaterialInstanceAssetEditor`, and `MaterialParamCollectionAssetEditor` (all registered in `MaterialAssetEditor.cpp`)  
> **Connects to:** Sprites, 2D surfaces, Light Tester preview, optional `---TSCRIPT---` reactive scripts

---

## 1. Plain-English Overview

A **Material** controls how a surface looks—its base color, shiny/rough feel, extra tunable parameters, and optional script behavior.

In TimeEngine, `MaterialAssetEditor.cpp` provides **four** closely related asset editors:
- **Material (`MaterialAssetEditor`):** The main surface material with a live preview shape (`Quad`, `Circle`, `Rounded Box`), optional **Light Tester** highlight, **Base Color**, a dynamic **Parameter Table**, attached **Modules**, **Parameter Collections**, and optional **TScript**.
- **Material Module (`MaterialModuleAssetEditor`):** A reusable building block (categorized as `Custom`, `Color`, `UV`, `Lighting`, `Noise`, or `PostProcess`) with its own `---TSCRIPT---` block.
- **Material Instance (`MaterialInstanceAssetEditor`):** A lightweight override of a parent material (defaults to `Resources/Assets/Materials/Mat_Sprite_Default.teasset`) where you tweak `BaseColor`, `Roughness`, or `Metallic` without duplicating the whole material.
- **Material Param Collection (`MaterialParamCollectionAssetEditor`):** Shared global parameters (like `GlobalIntensity` and `GlobalTint`) that multiple materials can read at once.

---

## 2. Settings & Modes Permutation Matrix

### Toolbar Controls (Material Preview)

| If you want to... | Control | Options / Behavior |
|---|---|---|
| **Test performance/visual tier** | **Quality Tier** | `Low (Potato)`, `Medium`, `High`, `Ultra`, `Auto` (calls `MaterialLibrary::SetQualityLevel`) |
| **Preview on a different shape** | **Shape** | `Quad`, `Circle`, `Rounded Box` |
| **Check how light reacts to Roughness** | **Light Tester** | Checkbox toggles a simulated specular highlight controlled by **Light Intensity** (`0.1`–`3.0`) and **Light Angle** (`0.0`–`6.28`) |

### Default Material Template & Properties

| Setting | Default Value | Plain-English Meaning |
|---|---|---|
| `Domain` | `Surface2D` | Draws on 2D surfaces |
| `EvalMode` | `Auto` | Lets the engine choose evaluation mode |
| `BlendMode` | `AlphaBlend` | Standard transparency blending |
| `CullMode` | `None` | Renders both sides (typical for 2D) |
| `DepthTest` / `DepthWrite` | `false` / `false` | Standard 2D layering |
| `BaseColor` | `0.35 0.72 1.00 1.00` | Main RGBA tint color |
| `Roughness` | `0.35` | `0` = mirror-shiny highlight, `1` = soft/matte highlight |
| `Metallic` | `0.25` | Metalness parameter |
| `NormalScale` | `1.00` | Strength multiplier for normal details |

### Parameter Table Types

| If you need... | Type | UI Control |
|---|---|---|
| **A decimal number** (glow, speed, roughness) | `Float` | `DragFloat` (step `0.01`) |
| **A whole number** (mode index, frame count) | `Int` | `DragInt` |
| **An on/off switch** | `Bool` | `Checkbox` |
| **An RGBA tint** | `Color` | `ColorEdit4` |

### Material Module Categories
When creating a **Material Module**, pick its category: `Custom`, `Color`, `UV`, `Lighting`, `Noise`, or `PostProcess`.

---

## 3. Step-by-Step Recipes

### Recipe A: Create a shiny material and test it with light
1. Open your `.teasset` material in the Material Editor.
2. Check **Light Tester** in the top toolbar.
3. In **Material Properties** (bottom-right), adjust **Base Color** and lower **Roughness** (e.g., `0.15`) to see a sharper specular highlight.
4. Drag **Light Intensity** and **Light Angle** to move the light around the preview shape (`Quad`, `Circle`, or `Rounded Box`).
5. Save the asset.

### Recipe B: Add a custom parameter (e.g. a glow color)
1. In the **Parameter Table** section of **Material Properties**, open the type dropdown (`Float`, `Int`, `Bool`, `Color`).
2. Select `Color` and click **+ Add Param**.
3. Edit the new `Param_N` color swatch and save.

### Recipe C: Create a reusable variation with a Material Instance
1. Create a new **Material Instance** `.teasset`.
2. It starts referencing `Resources/Assets/Materials/Mat_Sprite_Default.teasset`.
3. Override `BaseColor`, `Roughness`, or `Metallic` as needed without duplicating the parent material.

---

## 4. Common Mistakes & Troubleshooting

- **I don't see Light Intensity or Light Angle sliders.**  
  They are only shown when the **Light Tester** checkbox in the toolbar is turned ON.
- **I can't remove a Material Module.**  
  Each attached module under **Modules** has an `X` button next to it to remove it from the material.
- **My saved material file has `---TSCRIPT---` at the bottom.**  
  That's normal! The optional reactive TScript block lives after `---TSCRIPT---` and has zero overhead if you leave it empty.
