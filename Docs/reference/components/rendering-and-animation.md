# Rendering & Animation Components

All headers below reside in `Engine/Source/Runtime/Scene/Include/`.

## `TransformComponent`

Header: `Engine/Source/Runtime/Scene/Include/TransformComponent.hpp`

Stores an entity's local translation, rotation, scale, and optional hierarchy link (`EntityID Parent = 0`). Entities spawned by a `SubSceneComponent` set `bIsSubSceneInstance = true` so parent scenes never serialize nested instances redundantly.

## `SpriteComponent`

Header: `Engine/Source/Runtime/Scene/Include/SpriteComponent.hpp`

Renders a single 2D textured quad or solid color tint via `Renderer2D`.

| Property | Type | Default | Notes |
| :--- | :--- | :--- | :--- |
| `TexturePath` | `TEString` | `""` | Path to a Texture `.teasset`. |
| `TextureHandle` | `AssetHandle` | `0` | Resolved handle to the texture asset. |
| `MaterialHandle` | `AssetHandle` | `0` | Optional Material `.teasset` override (`0` uses default sprite shader). |
| `Color` | `TEColor` | `TEColor::White()` | RGBA tint multiplied with texture samples. |
| `Size` | `TEVector2` | `(1.0, 1.0)` | Quad dimensions in world units. |
| `UVRect` | `TEVector4` | `(0, 0, 1, 1)` | Sub-rectangle UV crop `(u0, v0, u1, v1)`. |
| `FlipX` / `FlipY` | `bool` | `false` | Horizontal / vertical mirror toggles. |

## `AnimatedSpriteComponent`

Header: `Engine/Source/Runtime/Scene/Include/AnimatedSpriteComponent.hpp`

Plays frame-based `AnimationClip` sequences (`Name`, `AtlasHandle`, `FrameDuration`, `Loop`, `PingPong`) backed by a `SpriteSheet` `.teasset`.

| Property | Type | Default |
| :--- | :--- | :--- |
| `CurrentClipName` | `TEString` | `"Idle"` |
| `SpriteSheetPath` | `TEString` | `""` |
| `SpriteSheetHandle` | `AssetHandle` | `0` |
| `Color` | `TEColor` | `TEColor::White()` |
| `PlaybackSpeed` | `float` | `1.0f` |
| `AutoPlay` | `bool` | `true` |
| `FlipX` / `FlipY` | `bool` | `false` |

Runtime queries: `IsPlaying()`, `GetCurrentFrameIndex()`, `GetCurrentUVRect()`.

## `FlipBookComponent`

Header: `Engine/Source/Runtime/Scene/Include/FlipBookComponent.hpp`

Plays an authored `FlipBookAnimation` `.teasset` sequence.

| Property | Type | Default |
| :--- | :--- | :--- |
| `AnimationAssetPath` | `TEString` | `""` |
| `PlaybackRate` | `float` | `1.0f` |
| `AutoPlay` | `bool` | `true` |
| `FlipX` / `FlipY` | `bool` | `false` |

Runtime queries: `IsPlaying()`, `GetCurrentTime()`.

## `AnimationStateMachine2DComponent`

Header: `Engine/Source/Runtime/Scene/Include/AnimationStateMachine2DComponent.hpp`

Evaluates state transitions and active animation frames from an `AnimationStateMachine` `.teasset`.

| Property | Type | Default |
| :--- | :--- | :--- |
| `StateMachineAssetPath` | `TEString` | `""` |
| `CurrentState` | `TEString` | `"Idle"` |
| `PlaybackSpeed` | `float` | `1.0f` |
| `AutoPlay` | `bool` | `true` |

## `TilemapComponent`

Header: `Engine/Source/Runtime/Scene/Include/TilemapComponent.hpp`

Multi-layer chunked 2D tile grid supporting per-tile flip (`FlipH`, `FlipV`), 90-degree rotations (`RotationSteps`), autotiling (`PaintAutotile` / `EraseAutotile`), and automatic physics collider generation.

| Property | Type | Default |
| :--- | :--- | :--- |
| `GridWidth` / `GridHeight` | `int` | `32` |
| `TileSize` | `TEVector2` | `(32.0, 32.0)` |
| `AutoColliders` | `bool` | `true` |
| `TileSetHandle` | `AssetHandle` | `0` |
| `MaterialHandle` | `AssetHandle` | `0` |

Layers (`TilemapLayer`) store `Name`, `ZIndex`, `Opacity`, `bIsVisible`, and `bIsCollidable`.

## Procedural Shapes & Lines

### `ProceduralSpriteComponent` (Base)
Header: `Engine/Source/Runtime/Scene/Include/ProceduralSpriteComponent.hpp`
- `BaseColor` (`TEColor`, default `White`), `bIsVisible` (`bool`, default `true`).

### `BoxComponent`
Header: `Engine/Source/Runtime/Scene/Include/BoxComponent.hpp` (inherits `ProceduralSpriteComponent`)
- `Size` (`TEVector2`, default `(1.0, 1.0)`), `BaseColor`, `bIsVisible`.

### `CircleComponent`
Header: `Engine/Source/Runtime/Scene/Include/CircleComponent.hpp` (inherits `ProceduralSpriteComponent`)
- `Radius` (`float`, default `0.5f`), `BaseColor`, `bIsVisible`, `bOutlineOnly` (`false`), `OutlineThickness` (`0.04f`).

### `TriangleComponent`
Header: `Engine/Source/Runtime/Scene/Include/TriangleComponent.hpp` (inherits `ProceduralSpriteComponent`)
- `Point1` (`(-0.5, -0.5)`), `Point2` (`(0.5, -0.5)`), `Point3` (`(0.0, 0.5)`), `BaseColor`, `bIsVisible`.

### `Line2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/Line2DComponent.hpp`
- `Width` (`float`, default `0.05f`), `Color` (`TEColor`, default `White`), `Closed` (`bool`, default `false`), `Visible` (`bool`, default `true`).

## `ParallaxComponent`

Header: `Engine/Source/Runtime/Scene/Include/ParallaxComponent.hpp`

Offsets background or foreground layers relative to camera translation (`CalculateLayerPosition(cameraPos)`).

| Property | Type | Default |
| :--- | :--- | :--- |
| `ScrollFactor` | `TEVector2` | `(0.5, 0.5)` |
| `AutoScrollSpeed` | `TEVector2` | `(0.0, 0.0)` |
| `bInfiniteRepeatX` / `bInfiniteRepeatY` | `bool` | `false` |
| `RepeatBounds` | `TEVector2` | `(100.0, 100.0)` |

## Lighting Components

### `LightComponent`
Header: `Engine/Source/Runtime/Scene/Include/LightComponent.hpp`

| Property | Type | Default |
| :--- | :--- | :--- |
| `Intensity` | `float` | `1.0f` |
| `Color` | `TEColor` | `TEColor::White()` |
| `Radius` | `float` | `5.0f` |
| `InnerAngle` / `OuterAngle` | `float` | `15.0f` / `30.0f` |
| `Direction` | `TEVector2` | `(0.0, -1.0)` |
| `LineOffset` | `TEVector2` | `(0.0, 2.0)` |
| `Width` | `float` | `0.5f` |
| `FalloffExponent` | `float` | `2.0f` |

### `AmbientLightComponent`
Header: `Engine/Source/Runtime/Scene/Include/AmbientLightComponent.hpp`

Vertical 3-stop sky/horizon/ground ambient fill:

| Property | Type | Default |
| :--- | :--- | :--- |
| `SkyColor` | `TEColor` | `(0.05, 0.05, 0.07, 1.0)` |
| `HorizonColor` | `TEColor` | `(0.12, 0.12, 0.15, 1.0)` |
| `GroundColor` | `TEColor` | `(0.04, 0.03, 0.02, 1.0)` |
| `Intensity` | `float` | `1.0f` |
| `HorizonHeight` | `float` | `0.5f` |
| `HorizonSpread` | `float` | `0.2f` |
