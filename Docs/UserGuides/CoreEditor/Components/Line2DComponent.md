# Line2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **2D Rendering** (`Line 2D`)

---

## 1. Plain-English Overview

**Line2DComponent** draws a straight-segment line or polygon outline through a list of 2D points on your entity.

**When to use it:**
- Drawing laser beams, ropes, trails, wiring, path guides, or closed shape outlines in 2D.

**What it connects to:**
- **Renderer2D**: Draws the line segments using the entity's `worldModel` transform and optional `Material`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Width** | `float` | `0.05` | Thickness of the line in world units. |
| **Color** | `TEColor` | `White` | Color and opacity of the line. |
| **Closed Loop** (`Closed`) | `bool` | `false` | Connects the last point back to the first point to form a closed shape. |
| **Visible** | `bool` | `true` | Shows or hides the line without deleting its points. |

| If you want... | Width | Closed Loop | Visible |
|---|---|---|---|
| **Open path / laser / rope** | `0.05`–`0.20` | `false` | `true` |
| **Closed polygon outline** | `0.05`–`0.15` | `true` | `true` |
| **Temporarily hidden guide line** | *(any)* | *(any)* | `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Draw a Simple Open Trail or Rope
1. Add **Line 2D** (`Line2DComponent`) to an entity.
2. Add points in code/script via `AddPoint(p)` (or update existing ones with `SetPoint(index, p)`).
3. Keep **Closed Loop** unchecked, set **Width** (e.g., `0.1`), and pick a **Color**.

### Recipe B: Draw a Closed Outline
1. Add **Line 2D** and add at least 3 points.
2. Check **Closed Loop** (`Closed = true`) so the last point connects back to the first.

---

## 4. Common Mistakes & Troubleshooting

- **Nothing appears on screen:**
  - Make sure **Visible** is `true`, **Width** is greater than `0`, **Color** alpha is not `0`, and at least 2 points have been added (`GetPointCount() >= 2`).
- **The last edge is missing on my shape:**
  - Check **Closed Loop** (`Closed = true`).
