# VisibilityNotifierComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/VisibilityNotifierComponent.hpp`  
> **Category:** Utility

---

## 1. Plain-English Overview

`VisibilityNotifierComponent` checks each tick whether an entity's bounding box is **currently inside the camera view** (`IsOnScreen()`). Use it to pause off-screen enemies, trigger spawns, or cull expensive effects.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `BoundsSize` | `TEVector2` | `{32.0f, 32.0f}` | Width and height of the visibility check box |

| If You Want... | Set... |
| :--- | :--- |
| Accurate culling for a large boss sprite | Increase `BoundsSize` to match the boss dimensions |
| Quick off-screen check in code | Read `IsOnScreen()` |

---

## 3. Step-by-Step Recipes

### Detect When an Enemy Enters the Screen
1. Add **`VisibilityNotifierComponent`** to the enemy entity.
2. Match `BoundsSize` to the enemy's visual size.
3. Query `IsOnScreen()` to activate AI or effects only while visible.

---

## 4. Common Mistakes & Troubleshooting

- **Entity pops in/out near screen edges:** Your `BoundsSize` is probably smaller than the actual sprite.
