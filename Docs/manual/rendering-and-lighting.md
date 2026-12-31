# Rendering & 2D Lighting

TimeEngine's 2D rendering pipeline is implemented in `Engine/Source/Runtime/Renderer2D/` on top of the multi-backend `RHI` layer (`Engine/Source/Runtime/RHI/`).

## Batched 2D Rendering (`Renderer2D`)

`Renderer2D` and `RenderBatcher` group quads, sprites, tilemap chunks, lines, and procedural shapes into minimal GPU draw calls per frame:

- **Static Sprites:** Use `SpriteComponent` with a Texture `.teasset`, optional `MaterialHandle`, RGBA `Color` tint, `Size`, `UVRect`, and `FlipX`/`FlipY`.
- **Animations:**
  - `AnimatedSpriteComponent` plays frame clips from a `SpriteSheet` `.teasset` (`Loop`, `PingPong`, `PlaybackSpeed`).
  - `FlipBookComponent` plays authored `FlipBookAnimation` `.teasset` sequences.
  - `AnimationStateMachine2DComponent` drives transitions between clips using an `AnimationStateMachine` `.teasset`.
- **Tilemaps:** `TilemapComponent` renders multi-layer chunked tile grids (`GridWidth`, `GridHeight`, `TileSize`, `TileSetHandle`, `AutoColliders`, per-tile flip/rotation, and autotiling).
- **Procedural Primitives & Lines:** `BoxComponent`, `CircleComponent`, `TriangleComponent`, and `Line2DComponent` render solid or outlined shapes without external textures.
- **Parallax Backgrounds:** `ParallaxComponent` offsets layers relative to the active camera with `ScrollFactor`, `AutoScrollSpeed`, and optional `bInfiniteRepeatX` / `bInfiniteRepeatY`.

## Materials & Post-Processing

TimeEngine's material system is built directly into core (`Engine/Source/Runtime/Renderer2D/Include/Material*.hpp` and `MaterialAssetEditor.cpp`) with four asset types:

| Asset Type | Purpose |
| :--- | :--- |
| **Material** | Base shader/material definition with blend mode, parameters, and rendering stage. |
| **MaterialModule** | Reusable shader/material building block composed into base materials. |
| **MaterialInstance** | Lightweight parameter override referencing a parent Material without duplicating shader logic. |
| **MaterialParamCollection** | Global shared parameter set (e.g., time-of-day tint, wind vector) readable by multiple materials at once. |

`PostProcessStack` (`Engine/Source/Runtime/Renderer2D/Include/PostProcessStack.hpp`) applies full-screen post-process materials (such as the `PP_*` presets under `Samples/SampleShowcase/TScript/Assets/Materials/PostProcess/`) after the main 2D scene pass.

![2D Lighting and Post-Process Showcase](../../Resources/Media/Screenshots/Showcase_2D_Lighting_PostProcess.png)

## 2D Lighting

Combine `LightComponent` and `AmbientLightComponent` to illuminate 2D scenes:

- **`LightComponent`** (`Engine/Source/Runtime/Scene/Include/LightComponent.hpp`): Configures `Intensity`, `Color`, `Radius`, `InnerAngle`/`OuterAngle` (spot lights), `Direction`, `LineOffset`/`Width`, and `FalloffExponent`.
- **`AmbientLightComponent`** (`Engine/Source/Runtime/Scene/Include/AmbientLightComponent.hpp`): Configures a vertical 3-stop gradient (`SkyColor`, `HorizonColor`, `GroundColor`), `Intensity`, `HorizonHeight`, and `HorizonSpread`.
- For advanced 2D lighting pipeline settings and project-level defaults, enable [`Lighting2DPlugin`](/plugins/shipping/lighting-2d).

![Basic 2D Lighting Showcase](../../Resources/Media/Screenshots/Showcase_2D_BasicLighting.png)

## Cameras

- **`PlayerCameraComponent`** (`Engine/Source/Runtime/Scene/Include/PlayerCameraComponent.hpp`) attaches directly to an entity and supports:
  - Orthographic (`OrthographicSize`) or perspective (`bPerspective`, `FOV`, `NearClip`, `FarClip`) projection
  - Smooth target tracking (`bFollowOwner`, `SmoothSpeed`, `FollowOffset`)
  - Deadzone clamping (`bUseDeadzone`, `DeadzoneSize`)
  - Pixel-art snapping (`bPixelPerfect`, `PixelsPerUnit`)
- Low-level camera classes (`Camera`, `OrthographicCamera`, `PerspectiveCamera`, `CameraController`) live in `Engine/Source/Runtime/Renderer2D/Include/`.

## Graphics Backends

The active RHI backend can be selected at build time (`--graphics-api=...`) or overridden at runtime (`--api opengl|opengles|vulkan|dx11|metal`). See [RHI & Renderer2D Architecture](/architecture/runtime/rhi-and-renderer) for backend details.
