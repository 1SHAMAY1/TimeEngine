# UIWidgetComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/UIWidgetComponent.hpp`  
**Display Name:** `UI Widget Component`  
**Preset Category:** `UI & HUD` (`UI Widget Container`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**UIWidgetComponent** attaches a reusable **UI Widget asset** (`.teasset`) directly to an entity. You can render it either flat on the player's **screen** (HUD, health bar, pause menu) or floating in the **world** (nameplate or health bar above an enemy's head).

- **When to use it:** Whenever you want to display an authored UI asset on screen or in world space.
- **What it connects to:** Loads a `.teasset` UI asset via `UIAssetPath`.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Widget Space** (`Space`) | `Screen` (`0`) | Fixed HUD overlay | `Screen` (`0`) |
| **Widget Space** (`Space`) | `Screen` (`0`) | Floating world-space nameplate | `World` (`1`) |
| **Draw Size** (`DrawSize`) | `{200.0, 100.0}` | Larger/smaller widget box | `{width, height}` |
| **Pivot** (`Pivot`) | `{0.5, 0.5}` | Anchor from top-left vs center | `{0.0, 0.0}` (top-left) or `{0.5, 0.5}` (center) |
| **Visible** (`Visible`) | `true` | Hide temporarily | `false` |
| **Interactable** (`Interactable`) | `true` | Display-only (ignore clicks) | `false` |
| **UI Asset Path** (`UIAssetPath`) | `""` | Load your UI layout | Path to your `.teasset` UI asset |

---

## 3. Step-by-Step Recipes

### Recipe A: Floating Health Bar Above an Enemy
1. Add a child entity to your enemy and attach **UIWidgetComponent**.
2. Set `Space = World` (`1`).
3. Set `DrawSize = {120, 24}` and `Pivot = {0.5, 0.5}`.
4. Set `Interactable = false` and assign `UIAssetPath` to your `.teasset` health bar asset.

---

## 4. Common Mistakes & Troubleshooting

- **Widget doesn't show up:** Check that `Visible = true`, `DrawSize` is non-zero, and `UIAssetPath` points to a valid `.teasset`.
- **Clicks pass through buttons:** Make sure `Interactable = true`.
