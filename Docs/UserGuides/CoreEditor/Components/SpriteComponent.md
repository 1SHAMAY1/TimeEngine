# SpriteComponent

> **What it is:** Draws a single 2D texture/image on an entity with an optional color tint and material.  
> **Header:** `Engine/Source/Runtime/Scene/Include/SpriteComponent.hpp`  
> **Editor Preset:** `2D Rendering` -> `Sprite`

---

## 1. Plain-English Overview

Use **`SpriteComponent`** whenever an entity needs to show a single static 2D image—like a crate, coin, tree, sign, or icon. You assign a Texture `.teasset` (and optionally a Material `.teasset`), and TimeEngine draws it using the entity's `TransformComponent`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | Plain-English Meaning |
|---|---|---|---|
| **Texture Path** (`TexturePath`) | `TEString` | `""` | Path to a Texture `.teasset` |
| **Texture Asset** (`TextureHandle`) | `AssetHandle` | `0` | Reference to the Texture `.teasset` |
| **Material Asset** (`MaterialHandle`) | `AssetHandle` | `0` | Optional Material `.teasset` override |
| **Color** (`Color`) | `TEColor` | `White` | RGBA tint multiplied with the texture |

| If you want... | TextureHandle | MaterialHandle | Color |
|---|---|---|---|
| **Normal un-tinted sprite** | Your Texture `.teasset` | `0` (default) | `White` |
| **Tinted / hit-flash sprite** | Your Texture `.teasset` | `0` | Red/custom tint (alpha `1.0`) |
| **Solid colored rectangle (no texture)** | `0` | `0` | Desired RGBA color |
| **Custom shader / lit sprite** | Your Texture `.teasset` | Your Material `.teasset` | `White` |

---

## 3. Step-by-Step Recipes

### Recipe A: Display a Static Prop
1. Create an entity in the Hierarchy and name it (e.g. `Crate`).
2. Add **`SpriteComponent`**.
3. Assign your Texture `.teasset` in **Texture Asset**.
4. Leave **Color** as `White` (or tint it slightly for variation).

### Recipe B: Change Tint from Code
```cpp
sprite->SetColor(TEColor(1.0f, 0.3f, 0.3f, 1.0f)); // Red flash
```

---

## 4. Common Mistakes & Troubleshooting

- **My sprite is just a white square.**  
  `TextureHandle` is `0` or failed to load—assign a valid Texture `.teasset`.
- **My sprite is invisible.**  
  Check that `Color` alpha is not `0` and the entity's `TransformComponent` scale is non-zero.
- **My sprite doesn't collide with anything.**  
  `SpriteComponent` is visual only. Add a `StaticBody2DComponent` or `RigidBody2DComponent` for physics.
