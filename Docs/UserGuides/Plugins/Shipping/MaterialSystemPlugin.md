# MaterialSystemPlugin

> **Tier:** Shipping | **Status:** `Shipping` | **Assets:** `.tematerial`, `.tematinst` | **Path:** `Plugins/Shipping/MaterialSystemPlugin/`

Node-based material graph authoring, physical slab layering, shader compilation, material instances, and 2D lighting integration.

---

## For Designers

- **Master Materials (`MaterialAssetEditor`, `.tematerial`):** Dual-View node graph + code editor with live `MaterialPreviewViewport`.
  - **Inputs:** `ConstantFloat`, `ConstantColor`, `ScalarParameter`, `VectorParameter`, `Texture2DParameter`, `UVCoordinates`, `Panner`, `Time`
  - **Math:** `Add`, `Multiply`, `Lerp`, `Clamp`, `Step`, `Dot`, `Noise2D`
  - **Slabs:** `SurfaceSlab`, `CoatSlab`, `EmissiveSlab`, `DissolveSlab`, `UnlitSlab`
  - **Operators:** `HorizontalBlend`, `VerticalLayer`, `AddBlend` -> `MaterialOutputNode`
- **Material Instances (`MaterialInstanceEditor`, `.tematinst`):** Override parent `.tematerial` scalar, vector, and texture parameters without recompiling the shader graph.
- **Settings:** Configure defaults in **Project Settings -> Material System** (`MaterialSystemProjectSettings`).

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `MaterialAsset` & `MaterialAssetSerializer` | Base `.tematerial` asset and serialization |
| `MaterialInstanceAsset` | Lightweight parameter override `.tematinst` asset |
| `MaterialShaderCompiler` | Compiles node graphs into backend-compatible shader code |
| `MaterialNodeRegistry` | Registers custom `GraphNode` material nodes |
| `MaterialRuntime` & `MaterialUniformBlock` | Runtime binding and uniform buffer management |
| `MaterialLighting2DBridge` | Bridges material properties with `Lighting2DPlugin` |
| `MaterialMCPTools` | Registers material automation tools with `MCPPlugin` |

### Asset Formats
- `.tematerial` — Master node graph + compiled metadata (`MaterialAssetEditor`).
- `.tematinst` — Parent material reference + parameter overrides (`MaterialInstanceEditor`).
