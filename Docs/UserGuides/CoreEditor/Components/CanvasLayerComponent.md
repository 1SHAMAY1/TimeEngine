# CanvasLayerComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **UI & HUD** (`Canvas Layer (HUD)`)

---

## 1. Plain-English Overview

**CanvasLayerComponent** is a **screen-space UI/HUD layer** that holds and draws a list of `UIWidget` elements on top of your game world (like health bars, score counters, pause menus, or overlays).

**When to use it:**
- Whenever you want to organize HUD or menu widgets into separate draw layers (for example: `HUD` on layer `0`, `PauseMenu` on layer `10`, `LoadingScreen` on layer `100`).

**What it connects to:**
- **UIWidget**: Holds a `TEArray<TERef<UIWidget>>` managed via `AddWidget()`, `RemoveWidget()`, and `ClearWidgets()`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Layer Order** (`LayerOrder`) | `int` | `0` | Controls stacking order (higher numbers draw on top). |
| **Visible** | `bool` | `true` | Shows or hides all widgets on this layer. |
| **Input Enabled** (`InputEnabled`) | `bool` | `true` | Allows or blocks mouse/keyboard input to widgets on this layer. |

| If you want... | Layer Order | Visible | Input Enabled |
|---|---|---|---|
| **Always-on gameplay HUD** | `0` | `true` | `true` (or `false` if non-interactive) |
| **Pause menu overlay** | `10` | `false` until paused | `true` when visible |
| **Non-blocking watermark / fade overlay** | `100` | `true` | `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Toggleable Pause Menu Layer
1. Add **Canvas Layer (HUD)** (`CanvasLayerComponent`) to a UI entity.
2. Set **Layer Order** to `10` so it draws above the gameplay HUD (`0`).
3. Start with **Visible** = `false` and **Input Enabled** = `false`.
4. Add your menu widgets via `AddWidget(...)`.
5. When the player presses Pause, toggle **Visible** and **Input Enabled** to `true`.

---

## 4. Common Mistakes & Troubleshooting

- **My HUD is hidden behind another UI layer:**
  - Increase **Layer Order** on the layer that should appear in front.
- **Clicks pass through or get blocked unexpectedly:**
  - Check **Input Enabled** — disable it on decorative/fade overlays so they don't eat player clicks.
