# ProceduralSpriteComponent

> **What it is:** The base component for code-drawn 2D shapes (`BoxComponent`, `CircleComponent`, `TriangleComponent`) with a base color and visibility toggle.  
> **Header:** `Engine/Source/Runtime/Scene/Include/ProceduralSpriteComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `Procedural Sprite`

---

## 1. Plain-English Overview

Use **`ProceduralSpriteComponent`** (or one of its subclasses like `BoxComponent`, `CircleComponent`, `TriangleComponent`) when you want to draw simple colored geometry without needing an image `.teasset`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Base Color** (`BaseColor`) | `TEColor` | `White` | RGBA fill color |
| **Visible** (`bIsVisible`) | `bool` | `true` | Shows or hides the shape |

| If you want... | Use this Component |
|---|---|
| **A rectangle / box** | `BoxComponent` (inherits this) |
| **A circle / ball** | `CircleComponent` (inherits this) |
| **A triangle / ramp** | `TriangleComponent` (inherits this) |

---

## 3. Step-by-Step Recipes

### Recipe A: Hide a Shape Temporarily
Uncheck **`Visible`** (`bIsVisible = false`) in the Inspector—the entity stays in the scene without rendering.

---

## 4. Common Mistakes & Troubleshooting

- **I added `ProceduralSpriteComponent` directly and nothing drew.**  
  `ProceduralSpriteComponent` is a base class. Add `BoxComponent`, `CircleComponent`, or `TriangleComponent` to actually render a shape.
