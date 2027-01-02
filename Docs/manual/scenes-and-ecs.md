# Scenes & ECS

TimeEngine represents every game world as a **`Scene`** powered by a data-oriented Entity-Component System (ECS) in `Engine/Source/Runtime/Scene/`.

![Scene Asset Editor](../../Resources/Media/EditorScreenshots/Scene.png)

## Entities and Components

- An **Entity** is a lightweight generational 64-bit identifier (`EntityID`, packing 32-bit slot index + 32-bit generation) managed by `EntityManager` (`Engine/Source/Runtime/Scene/Include/EntityManager.hpp`). Stale handles from destroyed entities are rejected in O(1) time.
- **Components** are **pure-data structs/classes** (zero base class, zero vtable) stored in cache-friendly **16 KB 64-byte-aligned SoA archetype chunks** (`Archetype`). Fields are reflected to the editor, serializer, and TScript via `TE_CLASS(Component, ...)` / `GENERATED_BODY(...)` and `TE_PROPERTY(...)`.
- Every entity in a scene has a `TagComponent` (display name) and a `TransformComponent` (position, rotation, scale, and intrusive hierarchy links `Parent`, `FirstChild`, `NextSibling`, `PrevSibling`).
- Behavior runs in explicit **DAG systems** scheduled per-scene via `SystemScheduler` (`Input`, `PrePhysics`, `Physics`, `PostPhysics`, `Logic`, `ExtractRender`, `Render`), iterating chunks with `ComponentQuery<...>`.

### Hierarchy and Transforms

Entities form parent-child trees via intrusive links (`TransformComponent::Parent`, `FirstChild`, `NextSibling`, `PrevSibling` — zero per-entity heap allocations):
- In **Scene Hierarchy**, drag one entity onto another to parent it; drag to the root to unparent.
- `TransformPropagationSystem` updates `WorldTransformComponent` top-down before physics (`PrePhysics`) and after physics (`PostPhysics`).
- `FolderComponent` provides editor-only grouping nodes in **Scene Hierarchy** without affecting gameplay transforms.

### Composing Reusable Scenes (`SubSceneComponent`)

Attach `SubSceneComponent` to embed another `.teasset` scene inside a parent scene:
- Set `ScenePath` to the nested scene `.teasset`.
- Enable `bAutoLoad` to instantiate automatically on scene load, and optionally `bLiveReload` to refresh instances when the source scene changes.
- Spawned sub-scene entities are flagged `TransformComponent::bIsSubSceneInstance = true` so saving the parent scene never duplicates nested entity data.

## Scene Serialization (`.teasset`)

Scenes are saved as plain-text `.teasset` files by `SceneSerializer` (`Engine/Source/Runtime/Scene/Include/SceneSerializer.hpp`) with a Line-1 header identifying the asset type as `Scene`. Because serialization is text-based and deterministic:
- Scenes diff cleanly in Git and work with `VCS` (`GitVCSProvider` / `LocalHistoryManager`).
- You can validate and inspect scene files headlessly using `TimeEngineCLI`:

```powershell
.\Scripts\Windows\TimeEngineCLI.bat scene list Samples/SampleShowcase/TScript/Assets/Scenes
.\Scripts\Windows\TimeEngineCLI.bat scene validate Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset
.\Scripts\Windows\TimeEngineCLI.bat scene inspect Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset --json
```

## Play-in-Editor (PIE) Lifecycle

When you click **Play** in **TimeEditor** (or pass `--play` / `--pie` on the command line):
1. TimeEngine snapshots the editor scene state so runtime changes do not corrupt authored scene data.
2. `PhysicsWorld` initializes bodies for all `RigidBody2DComponent`, `StaticBody2DComponent`, and `Area2DComponent` entities.
3. Attached `ScriptComponent` instances run `on_ready()`, followed by fixed-step simulation and per-frame `on_update(float dt)`.
4. Clicking **Stop** tears down the runtime world (`on_destroy()`) and restores the pre-play editor scene.

::: warning Edits During Play Mode
Changes made in **Properties** while Play mode is active affect the live simulation only and are discarded when you click **Stop**. Stop Play mode before making permanent edits and saving with `Ctrl+S`.
:::

## Designing for Determinism

Because deterministic simulation and time manipulation are core architectural goals in TimeEngine:
- Keep gameplay state inside reflected, serializable component properties or TScript variables (which `TScriptInterpreter::SnapshotSlots()` captures).
- Avoid non-deterministic wall-clock queries or unseeded random calls inside `on_update(float dt)` gameplay logic.
- Prefer fixed-timestep physics and `TimerComponent` intervals over frame-rate-dependent counters.

## Related Documentation

- [Component Reference](/reference/components/) — All 39 Scene components and 2 Network components.
- [Scene (ECS) & Physics Architecture](/architecture/runtime/scene-and-physics) — Internal storage, masks, and serializer architecture.
