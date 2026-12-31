# UI & HUD

TimeEngine separates **gameplay UI** (pure-ECS `HUD*` components authored in `UIAsset` `.teasset` files and executed by `UISystemPipeline` on top of `TimeHUD`) from **editor chrome** (`TimeGUI` -> native `ForgeUI` RHI backends).

![UI and HUD Showcase](../../Resources/Media/Screenshots/Showcase_2D_UI_HUD.png)

## Authoring UI Assets (`UIAssetEditor`)

Create a `UIAsset` (`.teasset`) in the **Content Browser** and double-click it to open the dual-view **`UIAssetEditor`** (`Engine/Source/Framework/Application/Source/Editor/Panels/UIAssetEditor.cpp`). `UIAsset` (`Engine/Source/Framework/Asset/Include/UIAsset.hpp`) stores widget trees purely as ECS component containers (`m_Components`):
- **ECS Hierarchy** manages nested widget entities, visibility eye toggles, and inline add-child actions.
- **Properties** edits anchors, offsets, sizes, padding, 9-slice margins, brush draw modes, colors (inline `TEColor` swatch with `#RRGGBBAA` hex expanding RGBA sliders), `Asset:*` pickers, and data bindings.
- **UI Preview** renders live layouts across aspect presets (`1080p`, `720p`, `9:16`, `4K`).
- **ViewModel Bindings & Script View** connect `ViewModelAsset` stores and `HUDScriptComponent` callbacks (`on_button_click(action)`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/OpenGL/TScript/UIAsset.png" alt="UIAsset Editor Code View" />
    <p><strong>UI Asset Editor (Code View)</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/OpenGL/Graph/UIAsset_Graph.png" alt="UIAsset Editor Node Graph View" />
    <p><strong>UI Asset Editor (Graph View)</strong> — ECS Hierarchy, node graph, live UI preview, ViewModel bindings, and Class Defaults.</p>
  </div>
</div>

## Pure-ECS Gameplay UI Components

Header: `Engine/Source/Runtime/Scene/Include/UI/UIComponents.hpp`

All 16 gameplay UI components are deterministic, snapshot-safe POD types with zero `TimeGUI` dependency:

- **Layout & Root:**
  - `HUDCanvasComponent` — layer order, `EUIScaleMode` (`PixelPerfect`, `ScaleWithViewport`, `FixedReference`), `EUIDPIScaleRule`, `ReferenceSize` (`1280x720`), `Visible`, `Active`, `InputEnabled`, `IsModal`, `AutoHandleBackButton`, `UIInputConfig`, `UseRetainedCache`, and runtime `ScreenStack`.
  - `HUDRectComponent` — `AnchorMin`, `AnchorMax`, `Offset`, `Size` (`160x36`), `Pivot`, `Padding`, `ZOrder`, `Visible`, `ClipChildren`, `SizeToContent`, and resolved `ScreenRect`.
  - `HUDLayoutGroupComponent` — `EUILayoutMode` (`Free`, `Horizontal`, `Vertical`, `Grid`, `Overlay`), `Spacing`, `ContentPadding`, `GridColumns`, `HAlign`, and `VAlign`.
- **Visuals & Interactive Controls:**
  - `HUDTextComponent` — `Text`, `FontPath` (`Asset:FontAsset`), `FontSize`, `Color`, `ShadowColor`, `ShadowOffset`, `HAlign`, `VAlign`.
  - `HUDImageComponent` — `AssetPath` (`Asset:Texture`), `MaterialPath` (`Asset:Material`), `EUIBrushDrawAs` (`RoundedBox`, `Image`, `Box9Slice`, `Border9Slice`), `Tint`, `BorderColor`, `BorderWidth`, `NineSliceBordersPx`, `TextureSize`, `UVMin`/`UVMax`, `Rounding`.
  - `HUDGaugeComponent` — `Value`/`Min`/`Max`, `EUIGaugeKind` (`LinearBar`, `RadialArc`, `Ring`), `StartAngleRad`, `Clockwise`, `InnerRadiusFrac`, `FillColor`, `TrackColor`, `CornerRadius`, `MaterialPath`, `TrackTexturePath`, `FillTexturePath`.
  - `HUDButtonComponent` — `Label`, `OnClickAction`, `Enabled`, `ToggleMode`, `Checked`, style colors, `Rounding`, `FontPath`/`FontSize`, per-state skin paths (`Normal`, `Hover`, `Pressed`, `Disabled`), `MaterialPath`, `SkinSliceBordersPx`, and runtime `EUIButtonVisualState` / `WasClicked`.
- **Composition & Scripting:**
  - `HUDSubWidgetComponent` — embeds a reusable `UIAsset` (`SubWidgetAssetPath`) with semicolon-separated `Key=Value` `InstanceOverrides` applied to the spawned child `HUDDataStoreComponent`. Nested `HUDCanvasComponent` roots are stripped on spawn so the outermost visible/active canvas drives scaling.
  - `HUDScriptComponent` — attaches inline `ScriptSource` or a `TScript` asset (`ScriptAssetPath`), coexisting with `HUDDataStoreComponent`.
- **Animation, Navigation & Accessibility:**
  - `HUDAnimComponent` — GPU-accelerated property animation (`AnimId`, `TargetField`, `Curve`, `StartValue`, `TargetValue`, `DurationOrSpeed`, `Playing`).
  - `HUDNavComponent` — focusable tab order, directional links, and focus ring visibility.
  - `HUDSlotComponent` — opt-in retained `TimeHUDScene` primitive slot caching.
  - `HUDSemanticsComponent` — accessibility role (`TimeHUDSemanticRole`) and label.
- **Data Stores & Binding:**
  - `HUDDataStoreComponent` — flat non-virtual SoA store (`KeyHashes`, `Keys`, `Values`, `TEInlineBitset` `DirtyMask`, `Version`) backing `ViewModelAsset` (`.teasset`) and `UIAsset` local variables.
  - `HUDBindingComponent` — cached reflection or data-store binding (`SourceComponent`, `StoreName`, `SourceField`, `TargetProperty`, `EUIBindingOp`, `FormatPattern`, `ParamA`, `ParamB`, `TwoWay`).
  - `HUDBindingListComponent` — container for multiple `HUDBindingComponent` entries on a single entity.

### Legacy / World-Space Wrappers

- **`CanvasLayerComponent`** (`Engine/Source/Runtime/Scene/Include/CanvasLayerComponent.hpp`) — sorted overlay layer (`LayerOrder`, `Visible`, `InputEnabled`).
- **`UIWidgetComponent`** (`Engine/Source/Runtime/Scene/Include/UIWidgetComponent.hpp`) — attaches a `UIAssetPath` in screen or world space (`Space`, `DrawSize`, `Pivot`, `Visible`, `Interactable`).

## Pure-ECS UI Pipeline & Systems

Header: `Engine/Source/Runtime/Scene/Include/UI/UISystems.hpp`

`UISystemPipeline` orchestrates six systems identically in Editor PIE and standalone runtime:
1. **`UIBindingSystem`** — evaluates cached `HUDBindingComponent` entries and pushes dirty `HUDDataStoreComponent` slots to `TimeHUDLayout`.
2. **`UILayoutSystem`** — resolves per-canvas DPI scaling (walking to the outermost visible/active `HUDCanvasComponent`), topological depth sorting, `HUDLayoutGroupComponent` flow, and `SizeToContent`.
3. **`UIAnimSystem`** — updates active `HUDAnimComponent` entries against `TimeHUDAnim`.
4. **`UINavSystem`** — manages directional focus navigation and the pure-ECS modal `ScreenStack` (`PushScreen`, `PopScreen`, `GetActiveScreen`, `GetScreenStackDepth`, `ClearScreenStack`) with `UIInputConfig` push/pop.
5. **`HUDScriptSystem`** — ticks `HUDScriptComponent` instances and dispatches button click actions.
6. **`UIRenderSystem`** — emits textures, 9-slice brushes (`Border9Slice` skips center), `MD_UI` material quads, gauges, buttons, fonts (including `FontAsset` `.teasset` resolution), and recursive `ClipChildren` rects.

## UI Materials & Thread-Safe Rendering

Header: `Engine/Source/Runtime/Scene/Include/UI/UIMaterialRenderer.hpp`

Because UI evaluation can run on `WidgetThread` while GPU work must execute strictly on `RenderThread`:
- `UIMaterialRenderer::Render(...)` only performs a mutex-guarded cache lookup and enqueues missing, resized, or animated `MD_UI` offscreen requests (zero GPU calls).
- `UISystemPipeline::FlushRenderThreadWork(viewportW, viewportH)` runs on `RenderThread` in `Engine/Source/Framework/Application/Source/Application.cpp` after `AppWorld::Get().RenderScreens()` and before `TimeGUI::RenderDrawData(...)`. It drains retired GPU objects, queued texture/font uploads, offscreen `Framebuffer` material draws (`UIMaterialRenderer::FlushPendingRenders()`), and deferred `TimeHUDScene` GPU sync, requesting a UI redraw whenever new assets become ready.
- In headless runs with no GPU device (`RendererContext::GetNativeWindow() == nullptr`), `UIMaterialRenderer` falls back cleanly to `BaseColor` tint.
- `Engine/Source/Runtime/UI/Source/ForgeUI/ForgeTimeHUD_CacheFont.cpp` caches font atlases behind a mutex keyed by `(Path, quantized PixelHeight)` and renders non-MSDF STB RGBA8 alpha fonts via `AddTexturedQuad` so custom `.ttf`/`.otf` glyphs render sharply across DX11 and Vulkan.
- `Engine/Source/Runtime/UI/Source/ForgeUI/ForgeTimeGUI_Core.cpp` clears `ForgeUI` `hotId` at `BeginFrame` so hovering or clicking editor toolbar buttons does not leave `WantCaptureMouse()` stuck and block viewport input capture.

## Data Binding (`ViewModelAsset`)

Create a **ViewModel** `.teasset` (`Engine/Source/Framework/Asset/Include/ViewModelAsset.hpp`) to define observable property schemas decoupled from gameplay classes. At runtime, ViewModel fields live inside flat `HUDDataStoreComponent` instances updated via dirty masks and version skipping rather than heap-allocated OOP view-model objects.

## Starter Assets & `SampleShowcase` UI Pack

- **`SampleShowcase` UI Asset Pack (`Samples/SampleShowcase/TScript/Assets/UI/`):** **70 `.teasset` files** organized into `_Shared/` (`25`: 8 self-contained font families / 32 files total, 5 `ViewModelAsset` files, 4 themes linked to `Materials/UI/`), `Widgets/` (`14` composable `W_*.teasset` sub-widgets without nested `HUDCanvasComponent`), `HUD/` (`5`), `Menus/` (`6`), `Inventory/` (`4`), `Combat/` (`4`), `Dialogue/` (`4`), `Overlays/` (`5`), and `Demos/` (`3`: `UI_Demo_ControlsBoard`, `UI_Demo_MaterialThemesBoard`, `UI_Showcase_Shell`).
- **UI Texture Pack (`Samples/SampleShowcase/TScript/Assets/Textures/UI/`):** **34 PNG + `.teasset` pairs** covering frames, 3-state buttons, sliders/toggles/checkboxes, gauges, and icons.
- **Interactive Showcase Scene:** `Samples/SampleShowcase/TScript/Assets/Scenes/UIShowcase.teasset` hosts a single `UI_Showcase_Shell` entity whose TScript drives tab navigation via `UI.PushScreen(...)` (with in-place deduplication/promotion and host parenting under `UI_Showcase_Shell`), `UI.PopScreen()` (bound to the configurable `UI_Back` `InputMappingContext` action, defaulting to `Esc`), `UI.SwitchScreen(...)`, and `UI.SetWidgetVisible(...)`.

## UI Backend (Native `ForgeUI`)

TimeEngine uses **ForgeUI** natively under `Engine/Source/Runtime/UI/Source/ForgeUI/`:
- **`TimeGUI`** (`Engine/Source/Runtime/UI/Include/TimeGUI.hpp`) — vendor-free immediate-mode & Flexbox editor/tooling UI facade with High-DPI scaling and auto-selected RHI rendering backends.
- **`TimeHUD`** (`Engine/Source/Runtime/UI/Include/TimeHUD.hpp`) — vendor-free retained D-GUI gameplay HUD facade (`TimeHUDScene` + `TimeHUDLayout`) with `.forgehud.ini` hot-reload and GPU-animated rendering.

Game and editor code always targets `TimeGUI`, `TimeHUD`, or pure-ECS `HUD*` components and never includes vendor headers directly.

## Verification Suite

Unit tests live in `Engine/Source/Runtime/Testing/Source/Unit/UISystemTests.cpp` (`UISystemSuite`, 14 test cases) covering anchor/layout math, modal `ScreenStack` + `UIInputConfig`, pure-ECS `UIAsset` round-trips, `HUDSubWidgetComponent` overrides and cycle guards, `TScript` + `ViewModel` coexistence, topological depth/group layout, `HUDDataStoreComponent` dirty masks, cached reflected bindings, multi-store push, starter assets, `SampleShowcase` pack load/spawn, and deferred `RenderThread` safety in `UIMaterialRenderer`.

## Related Documentation

- [UI Asset Editor Reference](/reference/asset-editors/visual-2d#ui-asset)
- [Gameplay, Audio, UI, Scene & Network Components](/reference/components/gameplay-audio-ui-scene)
- [UI, Window, Video & Testing Architecture](/architecture/runtime/ui-window-video-testing)
