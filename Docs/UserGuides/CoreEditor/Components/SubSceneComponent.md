# SubSceneComponent

> **Header:** `Engine/Source/Runtime/Scene/Include/SubSceneComponent.hpp`  
> **Category:** Scene

---

## 1. Plain-English Overview

`SubSceneComponent` embeds **another scene** inside the current one. Use it to reuse rooms, modular chunks, or complex entity groups across multiple levels.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What It Controls |
| :--- | :--- | :--- | :--- |
| `ScenePath` | `TEString` | `""` | Path to the scene asset to instantiate |
| `bAutoLoad` | `bool` | `true` | Automatically spawns the sub-scene on attach |
| `bLiveReload` | `bool` | `false` | Automatically refreshes when the source scene changes |

| If You Want... | Set... |
| :--- | :--- |
| A reusable room loaded automatically | `ScenePath = "<path>"`, `bAutoLoad = true` |
| Instant updates while editing the child scene | `bLiveReload = true` |
| Manual script control over loading | `bAutoLoad = false`, then call `Instantiate()` / `Reload()` |

---

## 3. Step-by-Step Recipes

### Embed a Reusable Room
1. Create an empty entity and add `SubSceneComponent`.
2. Set `ScenePath` to your reusable room scene.
3. Leave `bAutoLoad = true` so it spawns automatically inside your level.

---

## 4. Common Mistakes & Troubleshooting

- **Nothing spawns:** Verify `ScenePath` is non-empty and points to a valid scene file.
- **Changes inside the sub-scene aren't saved with the parent:** Spawned sub-scene entities are marked transient (`bIsSubSceneInstance = true`) so the parent scene stays clean.
