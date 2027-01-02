# Gameplay, Audio, UI, Scene & Network Components

Unless noted otherwise, headers reside in `Engine/Source/Runtime/Scene/Include/`.

## Gameplay & AI

### `ScriptComponent`
Header: `Engine/Source/Runtime/Scene/Include/ECS/ScriptComponent.hpp`

Attaches a TScript `.teasset` behavior (`// AssetType: TScript`) to an entity. `TScriptInterpreter` binds the entity and exposes registered `TE_PROPERTY` fields in **Properties** automatically.

### `StateTreeComponent`
Header: `Engine/Source/Runtime/Scene/Include/StateTreeComponent.hpp`
- `StateTreeAssetHandle` (`AssetHandle`, default `0`) — references a `StateTreeAsset` `.teasset`.
- `TargetPosition` (`TEVector2`, default `(0, 0)`) — target coordinate consumed by state tree tasks.

### `TimerComponent`
Header: `Engine/Source/Runtime/Scene/Include/TimerComponent.hpp`

Manages named `TimerEntry` schedules (`Name`, `Interval`, `Remaining`, `bRepeat`, `bActive`) that dispatch `on_timer(string name)` to attached TScript components. Query active timers via `HasTimer(name)`.

### `PlayerStartComponent`
Header: `Engine/Source/Runtime/Scene/Include/PlayerStartComponent.hpp`
- `PlayerIndex` (`int`, default `0`)
- `bIsEnabled` (`bool`, default `true`)

Marks spawn coordinates in a scene for the active `GameManager` / `PlayerController`.

### `PlayerCameraComponent`
Header: `Engine/Source/Runtime/Scene/Include/PlayerCameraComponent.hpp`

| Property | Type | Default |
| :--- | :--- | :--- |
| `bFollowOwner` | `bool` | `true` |
| `SmoothSpeed` | `float` | `8.0f` |
| `FollowOffset` | `TEVector2` | `(0.0, 0.0)` |
| `OrthographicSize` | `float` | `5.0f` |
| `bPerspective` | `bool` | `false` |
| `FOV` | `float` | `60.0f` |
| `NearClip` / `FarClip` | `float` | `0.1f` / `1000.0f` |
| `bUseDeadzone` | `bool` | `false` |
| `DeadzoneSize` | `TEVector2` | `(2.0, 2.0)` |
| `bPixelPerfect` | `bool` | `false` |
| `PixelsPerUnit` | `float` | `16.0f` |

### `VisibilityNotifierComponent`
Header: `Engine/Source/Runtime/Scene/Include/VisibilityNotifierComponent.hpp`
- `BoundsSize` (`TEVector2`, default `(32.0, 32.0)`)
- Runtime query: `IsOnScreen()`

## Audio

### `AudioListenerComponent`
Header: `Engine/Source/Runtime/Scene/Include/AudioListenerComponent.hpp`
- `Active` (`bool`, default `true`)

### `AudioSource2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/AudioSource2DComponent.hpp`
- `ClipPath` (`TEString`, `""`), `BusName` (`TEString`, `"SFX"`), `Volume` (`1.0f`), `Pitch` (`1.0f`), `Pan` (`0.0f`), `Loop` (`false`), `PlayOnStart` (`false`), `Spatial` (`true`), `MinDistance` (`1.0f`), `MaxDistance` (`50.0f`), `RollOff` (`1.0f`).
- Runtime query: `IsPlaying()`.

## UI & HUD

### `CanvasLayerComponent`
Header: `Engine/Source/Runtime/Scene/Include/CanvasLayerComponent.hpp`
- `LayerOrder` (`int`, `0`), `Visible` (`bool`, `true`), `InputEnabled` (`bool`, `true`).

### `UIComponents` (Pure-ECS Gameplay UI)
Header: `Engine/Source/Runtime/Scene/Include/UI/UIComponents.hpp`

Sixteen deterministic, snapshot-safe POD components driven by `UISystemPipeline` (`Engine/Source/Runtime/Scene/Include/UI/UISystems.hpp`):
- **Layout & Root:** `HUDCanvasComponent` (`LayerOrder`, `ScaleMode`, `ScaleRule`, `ReferenceSize`, `Visible`, `Active`, `InputEnabled`, `IsModal`, `AutoHandleBackButton`, `InputConfig`, `UseRetainedCache`, `ScreenStack`), `HUDRectComponent` (`AnchorMin`/`AnchorMax`, `Offset`, `Size`, `Pivot`, `Padding`, `ZOrder`, `Visible`, `ClipChildren`, `SizeToContent`, `ScreenRect`), `HUDLayoutGroupComponent` (`Mode`: `Free`/`Horizontal`/`Vertical`/`Grid`/`Overlay`, `Spacing`, `ContentPadding`, `GridColumns`, `HAlign`, `VAlign`).
- **Visuals & Controls:** `HUDTextComponent` (`Text`, `FontPath`, `FontSize`, `Color`, `ShadowColor`/`ShadowOffset`, `HAlign`, `VAlign`), `HUDImageComponent` (`AssetPath`, `MaterialPath`, `DrawAs`: `RoundedBox`/`Image`/`Box9Slice`/`Border9Slice`, `Tint`, `BorderColor`, `BorderWidth`, `NineSliceBordersPx`, `TextureSize`, `UVMin`/`UVMax`, `Rounding`), `HUDGaugeComponent` (`Value`/`Min`/`Max`, `Kind`: `LinearBar`/`RadialArc`/`Ring`, `StartAngleRad`, `Clockwise`, `InnerRadiusFrac`, `FillColor`, `TrackColor`, `CornerRadius`, `MaterialPath`, `TrackTexturePath`, `FillTexturePath`), `HUDButtonComponent` (`Label`, `OnClickAction`, `Enabled`, `ToggleMode`, `Checked`, style colors, `Rounding`, `FontPath`/`FontSize`, normal/hover/pressed/disabled skin paths, `MaterialPath`, `SkinSliceBordersPx`, `State`, `WasClicked`).
- **Composition & Scripting:** `HUDSubWidgetComponent` (`SubWidgetAssetPath`, `InstanceOverrides` semicolon-separated `Key=Value` pairs), `HUDScriptComponent` (`ScriptSource`, `ScriptAssetPath`, `Enabled`).
- **Animation, Navigation & Accessibility:** `HUDAnimComponent` (`AnimId`, `TargetField`, `Curve`, `StartValue`, `TargetValue`, `DurationOrSpeed`, `Playing`), `HUDNavComponent` (`Focusable`, `TabIndex`, `ShowFocusRing`, directional entity links, `Focused`), `HUDSlotComponent` (`UseGpuScene`, `SceneSlot`), `HUDSemanticsComponent` (`Role`, `Label`).
- **Data Stores & Binding:** `HUDDataStoreComponent` (flat SoA `KeyHashes`/`Keys`/`Values`/`DirtyMask`/`Version`), `HUDBindingComponent` (`SourceComponent`, `StoreName`, `SourceField`, `TargetProperty`, `Op`, `FormatPattern`, `ParamA`, `ParamB`, `TwoWay`), `HUDBindingListComponent` (`TEArray<HUDBindingComponent>`).

### `UIWidgetComponent`
Header: `Engine/Source/Runtime/Scene/Include/UIWidgetComponent.hpp`
- `Space` (`EWidgetSpace::Screen` / world space), `DrawSize` (`(200, 100)`), `Pivot` (`(0.5, 0.5)`), `Visible` (`true`), `Interactable` (`true`), `UIAssetPath` (`""`).
- Loads authored canvases via `LoadFromUIAsset(path)`.

## Scene Organization & Extensibility

### `TagComponent`
Header: `Engine/Source/Runtime/Scene/Include/TagComponent.hpp`
- `Tag` (`TEString`) — human-readable entity name shown in **Scene Hierarchy**.

### `FolderComponent`
Header: `Engine/Source/Runtime/Scene/Include/FolderComponent.hpp`
- `IsOpen` (`bool`, `true`) — editor hierarchy grouping node.

### `StickyNoteComponent`
Header: `Engine/Source/Runtime/Scene/Include/StickyNoteComponent.hpp`
- `Title` (`"Sticky Note"`), `Content`, `ColorTheme` (`EStickyNoteColor`), `CustomColor`, `Size` (`(220, 130)`), `IsPinned` (`false`), `IsCollapsed` (`false`).

### `SubSceneComponent`
Header: `Engine/Source/Runtime/Scene/Include/SubSceneComponent.hpp`
- `ScenePath` (`""`), `bAutoLoad` (`true`), `bLiveReload` (`false`).
- Methods: `Instantiate()`, `Reload()`, `IsInstantiated()`.

### `DynamicSchemaComponent`
Header: `Engine/Source/Runtime/Scene/Include/DynamicSchemaComponent.hpp`

Provides data-driven schema components (`DynamicComponentSchema`, `DynamicPropSchema`, `EDynamicPropType`) registered at runtime from text definitions via `DynamicSchemaRegistry::RegisterSchemaFromFile(...)` or `RegisterSchemaFromString(...)` without recompiling core headers.

## Network Replication Components (`Engine/Source/Runtime/Network/Include/`)

### `NetworkObjectComponent`
Header: `Engine/Source/Runtime/Network/Include/NetworkObjectComponent.hpp`

Tracks multiplayer ownership, relevancy, and dirty property replication via `TEInlineBitset` and `NetworkRegistry`:
- Fields: `NetworkId` (`NetId`), `OwnerClientId` (`ClientId`), `Role` (`ENetworkRole`: `None`, `Authority`, `AutonomousProxy`, `SimulatedProxy`), `DirtyMask`, `WorldPosition`, `RelevancyCellRadius` (`1`), `AlwaysRelevant` (`false`), `NetPriority` (`1`).
- Helpers: `HasAuthority()`, `IsLocalPlayer()`, `IsServer()`, `MarkPropertyDirty(slot)`, `ClearDirty()`, `SerializeFiltered(writer, clientId, isInitialBaseline)`.

### `NetworkTransformComponent`
Header: `Engine/Source/Runtime/Network/Include/NetworkTransformComponent.hpp`

Quantizes and interpolates 2D/3D entity transforms across network ticks (`TransformSnapshot` ring buffer capped at 16 snapshots):
- Fields: `Position2D`, `RotationAngle`, `Velocity2D`, `Is3DMode` (`false`), `Position3D`, `SnapshotBuffer`, `InterpolationBackTime` (`0.1f`).
- Methods: `UpdateInterpolation(dt)`, `Serialize(writer)`, `Deserialize(reader, currentTick)`.
