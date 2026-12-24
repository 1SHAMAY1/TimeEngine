# CircleComponent

> **What it is:** Draws a solid colored circle and automatically attaches/syncs a matching `CircleColliderComponent`.  
> **Header:** `Engine/Source/Runtime/Scene/Include/CircleComponent.hpp`  
> **Editor Preset:** `Shapes` -> `Circle`

---

## 1. Plain-English Overview

Use **`CircleComponent`** for balls, coins, wheels, projectiles, or quick circular prototypes. On initialization, it automatically adds a **`CircleColliderComponent`** and keeps its **`Radius`** in sync.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Radius** (`Radius`) | `float` | `0.5f` | Radius of the circle (auto-syncs collider) |
| **Base Color** (`BaseColor`) | `TEColor` | `White` | RGBA fill color |
| **Visible** (`bIsVisible`) | `bool` | `true` | Shows or hides the circle |

| If you want... | Combine with |
|---|---|
| **Bouncy rolling ball** | `RigidBody2DComponent` |
| **Fixed bumper / peg** | `StaticBody2DComponent` |
| **Pickup / coin area** | `Area2DComponent` |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Physics Ball
1. Create an entity named `Ball`.
2. Add **`CircleComponent`** and set **Radius** to `0.5`.
3. Add **`RigidBody2DComponent`**.
4. Pick a bright **Base Color** so it stands out.

---

## 4. Common Mistakes & Troubleshooting

- **The circle looks slightly stretched.**  
  Use uniform scale on `TransformComponent` (`X == Y`) and adjust **`Radius`** instead.
