# RichTextPlugin User Guide

**Location:** `Plugins/Experimental/RichTextPlugin/`  
**Category:** Experimental Plugin (Styled & Animated Rich Text)  
**Status:** Active (parser, layout, animator, renderer, table, data asset, component, and asset editor)

---

## 1. Plain-English Overview

**RichTextPlugin** renders **styled, multi-color, animated text** with inline icons, clickable links, bold/italic/underline/strikethrough, gradients, and typewriter/wave/shake/rainbow effects.

- **When to use it:** For RPG dialogue boxes, floating damage numbers, tooltips, or stylized UI headings.
- **Key parts in `src/`:** `RichTextDataAsset`, `RichTextAssetEditor`, `RichTextComponent`, `RichTextParser`, `RichTextLayout`, `RichTextAnimator`, `RichTextRenderer`, `RichTextTable`.

---

## 2. Settings & Modes Permutation Matrix

### A. Alignment (`ERichTextAlign`)
`Left` (default), `Center`, `Right`, `Justify`.

### B. Text Effects (`ERichTextEffect`)
| If you want... | Set `ERichTextEffect` to... |
|---|---|
| **Standard static text** | `None` |
| **Gentle floating letters** | `Wave` |
| **Angry / impact jitter** | `Shake` |
| **Cycling color spectrum** | `Rainbow` |
| **Dialogue reveal letter-by-letter** | `Typewriter` |
| **Smooth fade in/out** | `Fade` |

### C. `RichTextStyle` Options
- **Typography:** `FontAsset`, `FontSize` (`16.0`), `Scale` (`1.0`), `Bold`, `Italic`, `Underline`, `Strikethrough`.
- **Colors:** `TextColor`, `BackgroundColor`, `IsGradient`, `GradientTo`, `GradientDirection` (`0` = Horizontal, `1` = Vertical).
- **Extras:** `EffectParams` (`TEVector4` for speed, amplitude, frequency), `IconTexture`, `SpriteName`, `LinkID` (clickable hitbox via `RichTextLinkHitbox`).

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Dialogue Box with Animated Highlight Text
1. Create a `RichTextDataAsset` and open it in `RichTextAssetEditor`.
2. Add a style (e.g., `GoldTitle`) with `TextColor`, `Bold = true`, and `Effect = Wave`.
3. Attach a `RichTextComponent` to your UI entity and assign the asset.

---

## 4. Common Mistakes & Troubleshooting

- **Gradient isn't showing:** Make sure `IsGradient = true` and `GradientTo` is different from `TextColor`.
- **Clickable links don't register:** Verify `LinkID` is non-empty on the style so `RichTextLinkHitbox` is generated.
