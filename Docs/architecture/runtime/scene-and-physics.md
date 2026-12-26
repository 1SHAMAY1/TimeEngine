# Scene (ECS) & Physics Architecture

## Scene & ECS (`Engine/Source/Runtime/Scene/`)

`Scene` orchestrates entities, components, serialization, animation, and runtime play loops.

### Core Classes (`Engine/Source/Runtime/Scene/Include/`)

| Header | Role |
| :--- | :--- |
| `EntityManager.hpp` | Entity ID allocation, recycling, and component storage lifecycle. |
| `ComponentRegistry.hpp` | Registration metadata linking `TComponent` subclasses to reflection and `SceneSerializer`. |
| `ComponentMask.hpp` / `ComponentTypeID.hpp` | Compact bitmasks and stable runtime type IDs for fast component queries. |
| `Scene.hpp` | Owns the active entity world, fixed/variable update hooks, rendering dispatch, and play/stop lifecycle. |
| `SceneManager.hpp` | Manages active scene switching and loading. |
| `SceneSerializer.hpp` | Plain-text `.teasset` serializer and deserializer for scenes and entities. |
| `AnimationSubsystem.hpp` | Updates `AnimatedSpriteComponent`, `FlipBookComponent`, and `AnimationStateMachine2DComponent`. |
| `WorldPartitionSubsystem.hpp` | Spatial partitioning helper for larger scenes. |
| `GameManager.hpp`, `PlayerBase.hpp`, `PlayerControllerBase.hpp`, `MovementMode.hpp`, `2DPlayer.hpp`, `2DPlayerController.hpp` | Built-in gameplay framework classes corresponding to dual-view gameplay assets. |
| `PropertyDrawers.hpp` | Editor property drawing hooks for reflected scene fields. |

All 39 component headers live under `Engine/Source/Runtime/Scene/Include/` (documented in [Component Reference](/reference/components/)).

### Sub-Scene Isolation

Entities instantiated by `SubSceneComponent` set `TransformComponent::bIsSubSceneInstance = true`. `SceneSerializer` skips entities carrying this flag when saving the parent scene so nested scenes stay single-sourced and clean in version control.

---

## Physics & Collision (`Engine/Source/Runtime/Physics/`)

TimeEngine wraps the **Velox** XPBD physics engine (`ThirdParty/Velox/`) behind `PhysicsWorld` and abstract collision components so vendor physics headers (`vx*`) never leak into scene, gameplay, or editor layers.

```mermaid
flowchart LR
    Scene["Scene Fixed Step"] --> PW["PhysicsWorld\n(Velox XPBD Solver)"]
    PW --> BP["BroadPhase\n(Spatial Pair Filtering)"]
    BP --> CS["CollisionSystem\n(Narrowphase & Manifold Resolution)"]
    CS --> Comps["RigidBody2D · StaticBody2D\nCharacterBody2D · Area2D · Colliders"]
```

### Core Headers (`Engine/Source/Runtime/Physics/Include/`)

- **Simulation:** `PhysicsWorld.hpp`, `RigidBodyComponent.hpp`
- **Collision Pipeline:** `BroadPhase.hpp`, `CollisionSystem.hpp`, `CollisionTypes.hpp`, `CollisionComponent.hpp`
- **Collider Shapes:** `BoxColliderComponent.hpp`, `CircleColliderComponent.hpp`, `CapsuleColliderComponent.hpp`, `TriangleColliderComponent.hpp`, `PolygonColliderComponent.hpp`, `SpriteColliderComponent.hpp`

### Determinism Invariants

- Physics steps run with a fixed timestep independent of render frame duration.
- Collider contours authored in `SpriteAssetEditor` normalize into sprite space (`-1.0` to `1.0`) and bind through `SpriteColliderComponent`.
- Tilemap physics (`TilemapComponent::AutoColliders`) generates static collision bounds automatically for collidable layers.
