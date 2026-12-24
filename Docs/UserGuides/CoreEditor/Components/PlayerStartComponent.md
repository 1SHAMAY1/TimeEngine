# PlayerStartComponent Guide

**Header:** `Engine/Source/Runtime/Scene/Include/PlayerStartComponent.hpp`  
**Display Name:** `Player Start Component`  
**Preset Category:** `Gameplay` (`Player Start`)  
**Asset Format:** `.teasset`

---

## 1. Plain-English Overview

**PlayerStartComponent** marks **where the player spawns** when a level begins. In the editor viewport it draws a bright cyan circle and marker square so you can easily drag it around your scene.

- **When to use it:** Place at least one in every playable scene where you want the player to appear on Play.

---

## 2. Properties & Permutation Matrix

| Property | Default | If you want... | Set it to... |
|---|---|---|---|
| **Player Index** (`PlayerIndex`) | `0` | Player 1 spawn | `0` |
| **Player Index** (`PlayerIndex`) | `0` | Player 2 spawn (local multiplayer) | `1` |
| **Enabled** (`bIsEnabled`) | `true` | Temporarily disable a checkpoint/spawn | `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Set a Level Spawn Point
1. Add the **Player Start** preset to your scene (or attach `PlayerStartComponent` to an empty entity).
2. Move the entity to the exact starting position.
3. Keep `PlayerIndex = 0` and `bIsEnabled = true`.

---

## 4. Common Mistakes & Troubleshooting

- **Player spawns at `(0, 0)` instead of my spawn point:** Make sure `bIsEnabled = true` and `PlayerIndex` matches the player being spawned (`0` for single-player).
