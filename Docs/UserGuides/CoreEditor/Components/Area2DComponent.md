# Area2DComponent

> Back to [Components & Scene](../ComponentsAndScene.md)  
> Category: **Physics & Collisions** (`Area 2D (Trigger)`)

---

## 1. Plain-English Overview

**Area2DComponent** is an invisible **trigger zone** that detects when other entities enter or leave it — without physically blocking them.

**When to use it:**
- Coin/item pickups, damage zones, checkpoints, automatic doors, or cutscene triggers.

**What it connects to:**
- **CollisionComponent**: Base collision interface.
- **Callbacks & Events**: Fires `OnAreaEntered(EntityID)` and `OnAreaExited(EntityID)`, and emits `CollisionEvent | AreaEvent` to scripts.
- **Overlap Tracking**: Stores active overlaps queried via `GetOverlappingEntities()` and `HasOverlap(id)`.

---

## 2. Properties & Permutation Matrix

| Property | Type | Default | What it does |
|---|---|---|---|
| **Size** | `TEVector2` | `(100.0, 100.0)` | Width and height of the trigger zone. |
| **Monitoring Enabled** (`MonitoringEnabled`) | `bool` | `true` | Turns overlap detection on or off. |

| If you want... | Size | Monitoring Enabled |
|---|---|---|
| **Small pickup trigger** | `(32.0, 32.0)` | `true` |
| **Wide checkpoint / doorway zone** | `(150.0, 200.0)` | `true` |
| **One-shot trigger (after it fires)** | *(any)* | Set to `false` |

---

## 3. Step-by-Step Recipes

### Recipe A: Create a Pickup or Checkpoint Trigger
1. Add **Area 2D (Trigger)** (`Area2DComponent`) to your entity.
2. Adjust **Size** to match the pickup or doorway region.
3. Leave **Monitoring Enabled** checked (`true`).
4. Bind `OnAreaEntered` (or handle the area event in TScript) to award points, play a sound, or trigger a checkpoint.

---

## 4. Common Mistakes & Troubleshooting

- **Trigger never fires:**
  - Verify **Monitoring Enabled** is `true` and **Size** is large enough to overlap the incoming entity.
- **Trigger keeps firing every time the player passes through:**
  - After a one-shot trigger fires, set `MonitoringEnabled = false` so it stops tracking overlaps.
