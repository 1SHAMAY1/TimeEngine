# BoxComponent

> **What it is:** Draws a solid colored rectangle and automatically attaches/syncs a matching `BoxColliderComponent`.  
> **Header:** `Engine/Source/Runtime/Scene/Include/BoxComponent.hpp`  
> **Editor Preset:** `Shapes` -> `Box`

---

## 1. Plain-English Overview

Use **`BoxComponent`** for instant platforms, walls, blocks, and prototypes. When initialized, it automatically adds a **`BoxColliderComponent`** and keeps its size synced whenever you resize **`Size`**.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Size** (`Size`) | `TEVector2` | `(1.0, 1.0)` | Width and height of the box (auto-syncs collider) |
| **Base Color** (`BaseColor`) | `TEColor` | `White` | RGBA fill color |
| **Visible** (`bIsVisible`) | `bool` | `true` | Shows or hides the box |

| If you want... | Combine with |
|---|---|
| **Solid floor / wall** | `StaticBody2DComponent` |
| **Dynamic falling crate** | `RigidBody2DComponent` |
| **Invisible trigger area** | Set `Visible = false` + `Area2DComponent` |

---

## 3. Step-by-Step Recipes

### Recipe A: Quick Solid Floor
1. Create an entity named `Floor`.
2. Add **`BoxComponent`** and set **Size** to `(20.0, 1.0)`.
3. Add **`StaticBody2DComponent`** so physics bodies land on it.

---

## 4. Common Mistakes & Troubleshooting

- **Changing `Size` didn't seem to update anything.**  
  Check that you're editing `BoxComponent.Size`—it automatically mirrors to `BoxColliderComponent.Size`.
