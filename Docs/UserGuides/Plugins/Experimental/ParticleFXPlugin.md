# ParticleFXPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Asset:** `.teparticle` | **Path:** `Plugins/Experimental/ParticleFXPlugin/`

Modular 2D/3D particle system with Dual-View node graph authoring, stacked module inspector, and batched GPU/CPU simulation.

---

## For Designers

- **Asset Editor (`ParticleAssetEditor`, `.teparticle`):** Dual-View graph + script editor paired with `ParticleStackEditorPanel` (`IEditorPanel`).
- **Built-in Modules:**
  - **Spawn:** `BurstSpawnModule`, `ShapeLocationModule`, `InitialVelocityModule`, `InitialLifetimeModule`, `InitialSizeColorModule`
  - **Update:** `GravityForceModule`, `LinearDragModule`, `ColorOverLifeModule`, `SizeOverLifeModule`, `PhysicsCollisionModule`
  - **Graph Nodes:** `ParticleEmitterRootNode`, `ParticleSpawnRateNode`, `ParticleSpawnLocationNode`, `ParticleVelocityNode`, `ParticleColorOverLifeNode`, `ParticleSizeOverLifeNode`
- **Emitter Settings (`ParticleTypes.hpp`):** Emission shape (`EEmissionShape`), simulation space (`ESimulationSpace`), blend mode (`EParticleBlendMode`), alignment (`EParticleAlignment`).
- **Scene Setup:** Attach `ParticleEmitterComponent` to an entity and reference a `.teparticle` asset.

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `ParticleEmitterComponent` | ECS `TComponent` simulating and rendering emitters |
| `ParticleModule` (`SpawnModules.hpp`, `UpdateModules.hpp`) | Base interface for custom spawn/update behaviors |
| `ParticlePool`, `ParticleSpawner`, `ParticleUpdater`, `ParticleRenderer` | Core simulation pool and batched renderer |
| `ParticleGraphNodeRegistry` | Registers custom particle graph nodes |
| `ParticleSystemGameplayLib` | `TFunctionLibrary` for spawning/controlling VFX from gameplay code |
