# FolderComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/FolderComponent.hpp`  
> **Category:** Core (Internal)

---

## 1. Plain-English Overview

`FolderComponent` turns an entity into a lightweight **folder** in the **Scene Hierarchy** so you can group props, lights, enemies, or UI without affecting gameplay.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `IsOpen` | `bool` | `true` | Whether the folder is expanded in the Hierarchy tree |

| If You Want... | Set... |
| :--- | :--- |
| A tidy Hierarchy | Set `IsOpen = false` on finished groups like `BackgroundProps` |

---

## 3. Step-by-Step Recipes

### Group Scene Props
1. Create a folder entity and name it `Props` (`TagComponent`).
2. Drag all decorative prop entities into `Props`.
3. Collapse the folder (`IsOpen = false`) when you're done arranging them.

---

## 4. Common Mistakes & Troubleshooting

- **Folder behaves like a game object:** Don't attach physics or sprite components to folder entities—use them only for organization.
