# TagComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/TagComponent.hpp`  
> **Category:** Core (Internal)

---

## 1. Plain-English Overview

`TagComponent` stores the human-readable **name** of an entity shown in the **Scene Hierarchy** and **Inspector**. It has no rendering or physics cost.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `Tag` | `TEString` | `""` | Display name of the entity |

| If You Want... | Set... |
| :--- | :--- |
| Clear organization in Scene Hierarchy | Use descriptive names like `Player`, `Floor_Main`, `Coin_01` |

---

## 3. Step-by-Step Recipes

### Rename an Entity
1. Select the entity in **Scene Hierarchy**.
2. Edit the **Tag** field in **Inspector** to give it a clear, unique name.

---

## 4. Common Mistakes & Troubleshooting

- **Hard to tell entities apart:** Avoid leaving multiple entities named identically when scripts or debug logs reference them.
