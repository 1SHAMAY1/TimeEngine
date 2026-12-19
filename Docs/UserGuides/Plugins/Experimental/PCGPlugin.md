# PCGPlugin

> **Tier:** Experimental | **Status:** `Experimental - Active` | **Asset:** `.tepcg` | **Path:** `Plugins/Experimental/PCGPlugin/`

Procedural Content Generation (PCG) node graph system for deterministic 2D/3D level, terrain, dungeon, and point-cloud generation.

---

## For Designers

- **Asset Editor (`PCGAssetEditor`, `.tepcg`):** Dual-View graph + script editor with live parameter variables (`EPCGVarType`).
- **Node Categories:**
  - **Generators:** `GridGenerator`, `RandomScatter`, `PoissonDisk`, `SplinePath`
  - **Noise & Terrain:** `PerlinNoise`, `SimplexNoise`, `WorleyNoise`, `ElevationSlope`
  - **Structural / Dungeons:** `WilsonMaze`, `CellularAutomata`, `BSPRoom`, `DrunkardWalk`, `WaveFunctionCollapse`
  - **Spatial / ECS Processors:** `VoronoiPartition`, `DelaunayTriangulation`, `PhysicsPointRelaxer`, `RaycastProjection`, `BoundsExclusion`, `ComponentAttributeInjector`
  - **Spawners:** `EntitySpawner`, `TilemapSpawner`, `PrototypeAssembler`
- **Scene Setup:** Add `PCGVolumeComponent` to a scene entity, assign a `.tepcg` asset, and execute generation inside its volume bounds.

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `PCGGraphAsset` & `PCGGraphSerializer` | `.tepcg` asset & YAML/text serialization |
| `PCGGraph`, `PCGNode`, `PCGNodeRegistry` | Graph execution engine & custom node registration |
| `PCGPointData`, `PCGPoint`, `PCGContext` | Point-cloud attribute buffers (`PCGAttributeType`) and scene execution context |
| `PCGVolumeComponent` | ECS `TComponent` driving in-scene generation |
