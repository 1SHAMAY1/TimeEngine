# Scenes, Entities & Components Guide

> **What it is:** A plain-English guide to how TimeEngine builds game worlds out of **Scenes**, **Entities**, and **Components**—plus exact component combinations for common game objects.  
> **Source location:** Real component headers in `Engine/Source/Runtime/Scene/Include/`  
> **Asset format:** All asset references use the unified **`.teasset`** format.

---

## 1. Plain-English Overview

Think of building a game in TimeEngine like building with LEGO bricks:

- **Scene:** Your level or room (for example, `MainMenu` or `Level1`).
- **Entity:** A single "thing" inside that Scene—a player, a crate, a coin, a camera, a sound emitter, or a UI screen. An empty entity does nothing by itself.
- **Component:** A LEGO brick you snap onto an entity to give it a job (a picture, physics, sound, AI, camera, etc.).

### The Two Bricks Almost Every Entity Has
- **[`TagComponent`](Components/TagComponent.md):** Gives the entity a human-readable name in the Hierarchy.
- **[`TransformComponent`](Components/TransformComponent.md):** Stores where the entity is (Position), how it is turned (Rotation), and how big it is (Scale).

### Parent / Child Hierarchy & Organization
- **Parenting:** Drag one entity onto another in the Hierarchy to make it a child. Moving, rotating, or scaling the parent moves the child with it (great for a weapon held by a player or a camera following a hero).
- **[`FolderComponent`](Components/FolderComponent.md):** Keeps your Hierarchy tidy with visual folders—no gameplay overhead.
- **[`SubSceneComponent`](Components/SubSceneComponent.md):** Nests another scene inside the current one (great for reusable rooms, prefabs, or chunks).
- **[`StickyNoteComponent`](Components/StickyNoteComponent.md):** Leaves an editor-only note in your scene.

---

## 2. Component Combination & Permutation Matrix

Don't guess which components to add. Find what you want to build and snap these bricks together:

| If you want to build... | Required / Recommended Components | Key Notes |
|---|---|---|
| **Static visual prop** (tree, sign, rock) | `TransformComponent` + `SpriteComponent` | Assign a `.teasset` sprite or texture |
| **Simple geometric shape** (block, debug box, ball) | `TransformComponent` + `BoxComponent` / `CircleComponent` / `TriangleComponent` / `Line2DComponent` | Great for prototyping or UI shapes |
| **Solid ground / wall** (doesn't move) | `TransformComponent` + `SpriteComponent` (or `BoxComponent`) + `StaticBody2DComponent` | Blocks dynamic and character bodies |
| **Bouncy / pushable physics crate** | `TransformComponent` + `SpriteComponent` + `RigidBody2DComponent` | Adjust mass/restitution/gravity in the body |
| **Animated player character** | `TransformComponent` + `FlipBookComponent` (or `AnimatedSpriteComponent`) + `AnimationStateMachine2DComponent` + `CharacterBody2DComponent` + `PlayerMovementComponent2D` | Add `PlayerCameraComponent` if the camera should follow |
| **Spawn point for the player** | `TransformComponent` + `PlayerStartComponent` | Marks where the player enters the level |
| **Camera follower** | `TransformComponent` + `PlayerCameraComponent` | Attach to the player (or as a child entity) |
| **Trigger zone / coin pickup / checkpoint** | `TransformComponent` + `Area2DComponent` (+ optional `SpriteComponent`) | Detects overlaps without physically blocking |
| **Projectile / bullet / fireball** | `TransformComponent` + `SpriteComponent` (or `CircleComponent`) + `ProjectileMovementComponent` | Add `Area2DComponent` or `RigidBody2DComponent` for hit detection |
| **Audio emitter** (footsteps, waterfall, SFX) | `TransformComponent` + `AudioSource2DComponent` | Assign a `.teasset` audio asset; pair with `AudioListenerComponent` on the player/camera |
| **2D Tilemap level** | `TransformComponent` + `TilemapComponent` | Uses a `.teasset` tile set |
| **UI Canvas / HUD screen** | `TransformComponent` + `CanvasLayerComponent` + `UIWidgetComponent` | Renders screen-space HUDs and menus |
| **AI / enemy with behavior & pathfinding** | `TransformComponent` + `CharacterBody2DComponent` + `NavigationAgent2DComponent` + `StateTreeComponent` | Drives movement with a `.teasset` state tree |
| **2D Lighting** | `TransformComponent` + `AmbientLightComponent` (global) / `LightComponent` (local lamp/torch) | Gives mood and contrast to 2D scenes |
| **Parallax background layer** | `TransformComponent` + `SpriteComponent` + `ParallaxComponent` | Scrolls slower than foreground layers |
| **Repeating timer / cooldown** | `TransformComponent` + `TimerComponent` | Fires timed logic without writing a manual accumulator |
| **Off-screen culling / visibility hook** | `TransformComponent` + `VisibilityNotifierComponent` | Detect when an entity enters or leaves the camera view |
| **Scripted behavior entity** | `TransformComponent` + `ScriptComponent` | Attach one or more `.tscript` assets |

---

## 3. All 39 Component Guides (by Job)

### Core & Organization (10)
- [TransformComponent](Components/TransformComponent.md) — Position, Rotation, Scale, and Parent/Child hierarchy
- [TagComponent](Components/TagComponent.md) — Entity name/label in the Hierarchy
- [FolderComponent](Components/FolderComponent.md) — Visual folder organization in the Hierarchy
- [StickyNoteComponent](Components/StickyNoteComponent.md) — Editor-only pinned/collapsible notes
- [SubSceneComponent](Components/SubSceneComponent.md) — Embed reusable sub-scenes
- [RotationComponent](Components/RotationComponent.md) — Automatic continuous or target rotation
- [TimerComponent](Components/TimerComponent.md) — Named repeating or one-shot timers
- [VisibilityNotifierComponent](Components/VisibilityNotifierComponent.md) — On-screen/off-screen detection
- [DynamicSchemaComponent](Components/DynamicSchemaComponent.md) — Plugin-defined data-driven component slots
- [ScriptComponent](Components/ScriptComponent.md) — Attach and dispatch `TScript` scripts

### Visuals & Shapes (10)
- [SpriteComponent](Components/SpriteComponent.md)
- [AnimatedSpriteComponent](Components/AnimatedSpriteComponent.md)
- [FlipBookComponent](Components/FlipBookComponent.md)
- [AnimationStateMachine2DComponent](Components/AnimationStateMachine2DComponent.md)
- [ProceduralSpriteComponent](Components/ProceduralSpriteComponent.md)
- [TilemapComponent](Components/TilemapComponent.md)
- [ParallaxComponent](Components/ParallaxComponent.md)
- [BoxComponent](Components/BoxComponent.md)
- [CircleComponent](Components/CircleComponent.md)
- [TriangleComponent](Components/TriangleComponent.md)

### Lines, Physics & Audio (9)
- [Line2DComponent](Components/Line2DComponent.md)
- [SweepLine2DComponent](Components/SweepLine2DComponent.md)
- [StaticBody2DComponent](Components/StaticBody2DComponent.md)
- [RigidBody2DComponent](Components/RigidBody2DComponent.md)
- [CharacterBody2DComponent](Components/CharacterBody2DComponent.md)
- [Area2DComponent](Components/Area2DComponent.md)
- [AudioSource2DComponent](Components/AudioSource2DComponent.md)
- [AudioListenerComponent](Components/AudioListenerComponent.md)
- [CanvasLayerComponent](Components/CanvasLayerComponent.md)

### UI, Gameplay, AI & Lighting (10)
- [UIWidgetComponent](Components/UIWidgetComponent.md)
- [UIComponent](Components/UIComponent.md)
- [PlayerStartComponent](Components/PlayerStartComponent.md)
- [PlayerCameraComponent](Components/PlayerCameraComponent.md)
- [PlayerMovementComponent2D](Components/PlayerMovementComponent2D.md)
- [ProjectileMovementComponent](Components/ProjectileMovementComponent.md)
- [NavigationAgent2DComponent](Components/NavigationAgent2DComponent.md)
- [StateTreeComponent](Components/StateTreeComponent.md)
- [AmbientLightComponent](Components/AmbientLightComponent.md)
- [LightComponent](Components/LightComponent.md)

---

## 4. Step-by-Step Recipes

### Recipe A: Make a Bouncy Physics Crate
1. Create a new empty entity in the Hierarchy and name it `Crate` (`TagComponent`).
2. Add a **`SpriteComponent`** and assign your crate `.teasset` (or add a **`BoxComponent`** for quick prototyping).
3. Add a **`RigidBody2DComponent`** so gravity and collisions move it.
4. Make sure your floor has a **`StaticBody2DComponent`** so the crate lands on it instead of falling through.
5. Press **Play** to test!

### Recipe B: Set Up an Animated Player
1. Create an entity named `Player`.
2. Add **`CharacterBody2DComponent`** + **`PlayerMovementComponent2D`** for responsive movement.
3. Add **`FlipBookComponent`** and **`AnimationStateMachine2DComponent`** to swap between idle/walk/jump animations.
4. Add **`PlayerCameraComponent`** (or make a child entity with it) so the view follows the player.
5. Add **`AudioListenerComponent`** so 2D sounds pan correctly relative to the player.

### Recipe C: Create a Trigger Zone (Damage, Pickup, or Door)
1. Create an entity named `TriggerZone`.
2. Add **`Area2DComponent`** and size it to cover your doorway or pickup area.
3. Optionally add a **`SpriteComponent`** so players can see it.
4. Use `Area2DComponent` instead of `StaticBody2DComponent` when you want entities to pass *through* while firing an overlap event.

---

## 5. Common Mistakes & Troubleshooting

- **My crate falls right through the floor.**  
  The floor is missing a **`StaticBody2DComponent`**. Visual components (`SpriteComponent`, `BoxComponent`) do **not** collide by themselves.
- **I can't hear positional audio properly.**  
  Make sure there is one active **`AudioListenerComponent`** in the scene (usually on the player or camera) and that your sound entity has an **`AudioSource2DComponent`**.
- **My entity is invisible in the viewport.**  
  Check that it has a visual component (`SpriteComponent`, `FlipBookComponent`, `TilemapComponent`, or a shape component) and that its `TransformComponent` scale is not `0`.
- **My UI doesn't sit cleanly on top of the game.**  
  Wrap your UI widgets with a **`CanvasLayerComponent`** so they render in their own screen-space layer.
- **My trigger zone physically stops the player.**  
  You probably used `StaticBody2DComponent` instead of **`Area2DComponent`**.
