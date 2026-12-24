# TransformComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/TransformComponent.hpp`  
> **Category:** Core (Internal)

---

## 1. Plain-English Overview

`TransformComponent` tells TimeEngine **where** an entity is in the world, **which way it faces**, and **how big it is**. It also tracks parent/child relationships so moving a parent moves all its children automatically. Every normal entity in a scene has one.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `Position` | `TEVector` | `{0, 0, 0}` | Location in world space (or local offset if parented) |
| `Rotation` | `TERotator` | `{0, 0, 0}` | Angle of the entity |
| `Scale` | `TEScale` | `{1, 1, 1}` | Size multiplier on each axis |
| `Parent` | `EntityID` | `0` | Parent entity ID (`0` means top-level root) |
| `Children` | `TEArray<EntityID>` | empty | Child entity IDs that inherit this transform |
| `bIsSubSceneInstance` | `bool` | `false` | Transient flag skipped when saving parent scenes |

| If You Want... | Set... |
| :--- | :--- |
| A weapon to follow a player's hand | Set weapon's `Parent` to the player entity ID |
| To mirror a sprite horizontally | Set `Scale.x` to `-1` |
| To keep an entity at the scene root | Leave `Parent = 0` |

---

## 3. Step-by-Step Recipes

### Attach a Child Entity (Weapon or Camera)
1. Create both the parent entity (e.g., `Player`) and the child entity (e.g., `Sword`).
2. In **Scene Hierarchy**, drag `Sword` onto `Player`.
3. Adjust `Sword`'s `Position` as a local offset relative to `Player`.

---

## 4. Common Mistakes & Troubleshooting

- **Entity is invisible:** Check that `Scale` is not `0` on X or Y.
- **Child snaps to an unexpected spot:** Remember `Position` is relative to the parent when `Parent != 0`.
