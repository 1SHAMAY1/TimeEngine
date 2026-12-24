# StaticBody2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Physics & Collisions** (`Static Body 2D`)

---

## 1. Plain-English Overview

**StaticBody2DComponent** marks an entity as an **immovable solid object** — like floors, walls, platforms, and terrain. Dynamic bodies bounce off it, but it never moves or falls under gravity.

**When to use it:**
- Any wall, floor, ceiling, or static obstacle that should never move when hit.

**What it connects to:**
- **RigidBody2DComponent**: When added via the editor preset or initialized, `StaticBody2DComponent` automatically ensures a `RigidBody2DComponent` is attached and configures it to `ERigidBodyType2D::Static` with `Mass = 0.0`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Enabled** | `bool` | `true` | Enables or disables the static body component. |

| Companion Setting (Auto-Configured) | Value | Why |
|---|---|---|
| `RigidBody2DComponent.BodyType` | `Static` (`0`) | Locks the body in place so collisions never push it. |
| `RigidBody2DComponent.Mass` | `0.0` | Infinite effective mass for static obstacles. |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Solid Floor or Wall
1. Add **Static Body 2D** (`StaticBody2DComponent`) to your floor/wall entity. (The preset automatically attaches a `RigidBody2DComponent` set to `Static` with `Mass = 0.0`.)
2. Add a collider shape component (e.g., Box or Circle) so other bodies have a surface to collide against.
3. Position and scale your entity where you want the obstacle.

---

## 4. Common Mistakes & Troubleshooting

- **My floor started falling when I hit Play:**
  - Check its companion `RigidBody2DComponent`: make sure **Body Type** is `Static` (`0`) and **Mass** is `0.0`.
- **Objects pass right through my static body:**
  - Make sure the entity also has a collision shape component (like a Box or Circle) so the physics world knows its bounds.
