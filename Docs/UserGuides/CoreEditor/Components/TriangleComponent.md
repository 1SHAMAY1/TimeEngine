# TriangleComponent

> **What it is:** Draws a solid colored triangle from 3 local points and automatically attaches/syncs a matching `TriangleColliderComponent`.  
> **Header:** `Engine/Source/Runtime/Scene/Include/TriangleComponent.hpp`  
> **Editor Preset:** `Shapes` -> `Triangle`

---

## 1. Plain-English Overview

Use **`TriangleComponent`** for ramps, slopes, spikes, arrows, or wedges. On initialization, it automatically adds a **`TriangleColliderComponent`** and keeps its 3 vertices (`Point1`, `Point2`, `Point3`) in sync.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Point 1** (`Point1`) | `TEVector2` | `(-0.5, -0.5)` | First corner in local space |
| **Point 2** (`Point2`) | `TEVector2` | `(0.5, -0.5)` | Second corner in local space |
| **Point 3** (`Point3`) | `TEVector2` | `(0.0, 0.5)` | Third corner in local space |
| **Base Color** (`BaseColor`) | `TEColor` | `White` | RGBA fill color |
| **Visible** (`bIsVisible`) | `bool` | `true` | Shows or hides the triangle |

| If you want... | Point1 | Point2 | Point3 |
|---|---|---|---|
| **Upward pyramid / spike** | `(-0.5, -0.5)` | `(0.5, -0.5)` | `(0.0, 0.5)` |
| **Right-facing ramp** | `(-0.5, -0.5)` | `(0.5, -0.5)` | `(0.5, 0.5)` |
| **Left-facing ramp** | `(-0.5, -0.5)` | `(0.5, -0.5)` | `(-0.5, 0.5)` |

---

## 3. Step-by-Step Recipes

### Recipe A: Build a Solid Ramp
1. Create an entity named `Ramp`.
2. Add **`TriangleComponent`** and set `Point1 = (-0.5, -0.5)`, `Point2 = (0.5, -0.5)`, `Point3 = (0.5, 0.5)`.
3. Add **`StaticBody2DComponent`**.

---

## 4. Common Mistakes & Troubleshooting

- **My triangle looks flat / invisible.**  
  Make sure all 3 points aren't on the same straight line.
