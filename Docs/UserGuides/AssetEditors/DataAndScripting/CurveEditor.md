# Curve Editor (`CurveFloat`, `CurveVector`, `CurveColor`)

> Back to [Data, Localization & Scripting Asset Editors](../DataAndScripting.md)

---

## 1. What Is It? (Plain-English Overview)

A **Curve Asset** lets you draw smooth value changes over time — like fading a light out, ramping up enemy speed, animating UI pop-ins, or blending colors across a gradient. TimeEngine registers three curve editors under the same base workspace:

- **`CurveFloatAssetEditor`** (`CurveFloat`) — 1 channel (single number over time).
- **`CurveVectorAssetEditor`** (`CurveVector`) — multiple channels (X / Y / Z over time).
- **`CurveColorAssetEditor`** (`CurveColor`) — RGBA color channels over time, with a live **Color Gradient Strip** preview below the graph.

> **Unified Asset Extension:** As of commit `be605362`, default asset extensions in TimeEngine are unified under `.teasset` (the asset type is stored inside the file).

**When to use it:**
- Whenever you want a value to change smoothly over time instead of jumping abruptly.
- Whenever you want designers to tweak easing, fade-ins, falloffs, or color ramps visually without touching code.

**What it connects to:**
- **Reflection Enums (`ECurveExtrapolation`)**: Controls what the curve does before the first key and after the last key.
- **Runtime Assets**: `CurveFloatAsset`, `CurveVectorAsset`, `CurveColorAsset`.

---

## 2. Settings & Modes Permutation Matrix

### Curve Variants

| Editor Class | Asset Type | Channels | Extra Preview |
|---|---|---|---|
| `CurveFloatAssetEditor` | `CurveFloat` | 1 (Value) | Standard Time (X) / Value (Y) plot |
| `CurveVectorAssetEditor` | `CurveVector` | Multi-channel (visibility checkboxes) | Standard plot with per-channel toggle |
| `CurveColorAssetEditor` | `CurveColor` | Up to 4 (R, G, B, A visibility checkboxes) | Live **Color Gradient Strip** beneath the plot |

### Toolbar & Workspace Controls

| Control | What it does |
|---|---|
| **Save** | Saves the curve asset. |
| **Add Key** | Inserts a new keyframe on the active channel (using `ECurveInterpMode::CubicBezier` interpolation). |
| **Channel Checkboxes** | Shows/hides individual channels on multi-channel Vector or Color curves. |
| **Extrapolation Dropdown** | Sets `ECurveExtrapolation` on the active channel (reflection-driven). |
| **Fit View** | Re-frames the viewport bounds to fit all visible keyframes with padding. |
| **Keyframe Inspector (Right Pane)** | Edit the selected keyframe's time, value, interpolation mode, and tangents. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Smooth Fade-In / Fade-Out Float Curve
1. Create a new `CurveFloat` asset (`.teasset`) and open it in the Curve Editor.
2. Click **Add Key** to place keyframes at `0.0`, `0.5`, and `1.0`.
3. Select each keyframe and adjust its Time/Value in the right-hand **Keyframe Inspector**.
4. Click **Fit View** if your curve goes outside the current screen bounds.
5. Click **Save**.

### Recipe B: Author a Color Gradient Ramp
1. Create a new `CurveColor` asset (`.teasset`) and open it.
2. Use the channel checkboxes (`R`, `G`, `B`, `A`) to isolate the channel you want to sculpt.
3. Add and adjust keyframes while watching the live **Color Gradient Strip** below the graph.
4. Click **Save**.

---

## 4. Common Mistakes & Troubleshooting

- **I can't see my keyframes after editing values:**
  - Click **Fit View** in the top toolbar to automatically re-frame the graph around all visible keyframes.
- **I edited the wrong channel on a Vector or Color curve:**
  - Uncheck the other channels temporarily using the channel visibility checkboxes in the toolbar so only the channel you're editing is visible.
- **My curve stops working properly outside `[0, 1]`:**
  - Check the **Extrapolation** dropdown (`ECurveExtrapolation`) in the toolbar to choose the right out-of-range behavior.
