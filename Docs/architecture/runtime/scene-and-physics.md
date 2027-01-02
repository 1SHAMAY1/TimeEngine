# Scene (ECS) & Physics Architecture

## Scene & ECS (`Engine/Source/Runtime/Scene/`)

`Scene` orchestrates entities, components, serialization, animation, and runtime play loops.

### Core Classes (`Engine/Source/Runtime/Scene/Include/`)

| Header | Role |
| :--- | :--- |
| `EntityManager.hpp` | Generational 64-bit `EntityID` allocation (`EntitySlotTable`), 16 KB SoA `Archetype` chunk storage, and transition graph. |
| `ComponentRegistry.hpp` | Side-table metadata (`ComponentID`, `TEHashId`, `ComponentFactory`, `InspectorDrawerFn`, `PropertyChangedFn`, `GeometryProviderOps`, `SerializeHookOps`, `LifecycleOps`, `ComponentInterfaceRegistry`) linking pure-data components to reflection and `SceneSerializer` with zero virtuals. |
| `ECS/ComponentMask.hpp` / `ECS/ComponentTypeID.hpp` | Dynamically spilling bitmasks (unlimited component IDs) and DLL-safe FNV-1a type IDs. |
| `ECS/Archetype.hpp` / `ECS/Query.hpp` | 16 KB 64-byte-aligned SoA chunks and version-cached `ComponentQuery<...>` iterators. |
| `ECS/SystemScheduler.hpp` | Per-scene topological DAG system scheduler with `ReadMask`/`WriteMask` batching and parallel chunk dispatch. |
| `ECS/RenderWorld.hpp` | Double-buffered (`m_Frames[2]`) render packet extraction and pluggable `RenderExtractorRegistry`. |
| `DynamicSchemaComponent.hpp` | Unlimited flat-packed runtime component schemas (`DynamicSchemaCompiler`) for designer-authored `ComponentSchema` `.teasset` definitions with hot-reload migration. |
| `Scene.hpp` | Owns the active `EntityManager`, `SystemScheduler`, `RenderWorld`, fixed/variable update hooks, and play/stop lifecycle. |
| `SceneManager.hpp` | Manages active scene switching and loading. |
| `SceneSerializer.hpp` | Plain-text `.teasset` serializer and deserializer for scenes, entities, and entity-level `ScriptComponent`. |
| `WorldPartitionSubsystem.hpp` | Spatial partitioning helper for larger scenes. |
| `GameManager.hpp`, `MovementMode.hpp`, `2DPlayer.hpp`, `2DPlayerController.hpp` | Pure-data gameplay components corresponding to dual-view gameplay assets. |
| `PropertyDrawers.hpp` | Editor property drawing hooks for reflected scene fields. |

All 40 Scene component headers live under `Engine/Source/Runtime/Scene/Include/` (documented in [Component Reference](/reference/components/)).

### Runtime Tick Ownership

- `Scene::OnUpdateRuntime()` executes the `Logic` phase through `SystemScheduler` rather than calling `ComponentRegistry::TickComponents(..., false)`, preventing system-owned components (`AnimatedSprite`, `AudioListener`, `AudioSource2D`, `PlayerCamera`, `VisibilityNotifier`, `CharacterBody2D`, `RigidBody2D`, `StateTree`, `CanvasLayer`) from ticking twice per frame and preserving `StateTreeSystem`'s 10 Hz rate limit.
- `GameplayLogicSystem` ticks `PlayerCameraComponent`, `VisibilityNotifierComponent`, `ParallaxComponent`, and `TilemapComponent` (passing `&manager, id` so dirty tilemap colliders rebuild on the main thread).
- `ComponentRegistry::RegisterComponent()` prefers `Tick(dt, em, id)` over `Tick(em, id, dt)` and `Tick(dt)` so direct `TickComponents()` callers preserve entity context.
- `Scene::OnUpdateEditor()` still calls `ComponentRegistry::TickComponents(..., true)` for editor preview ticks (`bPreviewInEditor`).

### Sub-Scene Isolation

Entities instantiated by `SubSceneComponent` set `TransformComponent::bIsSubSceneInstance = true`. `SceneSerializer` skips entities carrying this flag when saving the parent scene so nested scenes stay single-sourced and clean in version control.

---

## Physics & Collision (`Engine/Source/Runtime/Physics/`)

TimeEngine wraps the **Velox** XPBD physics engine (`ThirdParty/Velox/`) behind `PhysicsWorld` (contiguous value storage keyed by `EntityID` + Velox handle map — zero raw component pointers) and pure-data collider components embedding POD `ColliderHeader`, so vendor physics headers (`vx*`) never leak into scene, gameplay, or editor layers.

```mermaid
flowchart LR
    Scene["Scene DAG (PrePhysics / Physics / PostPhysics)"] --> Pre["PhysicsSyncPreSystem"]
    Pre --> PW["PhysicsWorld\n(Velox XPBD Solver, Value Storage)"]
    PW --> Post["PhysicsSyncPostSystem\nCharacterBodySystem · AreaOverlapSystem · SweepLineSystem"]
    Post --> Comps["RigidBody2D · StaticBody2D\nCharacterBody2D · Area2D · Colliders"]
```

### Core Headers (`Engine/Source/Runtime/Physics/Include/`)

- **Simulation:** `PhysicsWorld.hpp`, `RigidBodyComponent.hpp`
- **Collision Types:** `CollisionTypes.hpp` (`CollisionShape`, POD `ColliderHeader`)
- **Collider Shapes:** `BoxColliderComponent.hpp`, `CircleColliderComponent.hpp`, `CapsuleColliderComponent.hpp`, `TriangleColliderComponent.hpp`, `PolygonColliderComponent.hpp`, `SpriteColliderComponent.hpp`

### Determinism Invariants

- Physics steps run with a fixed timestep independent of render frame duration.
- Collider contours authored in `SpriteAssetEditor` normalize into sprite space (`-1.0` to `1.0`) and bind through `SpriteColliderComponent`.
- Tilemap physics (`TilemapComponent::AutoColliders`) generates static collision bounds automatically for collidable layers.
