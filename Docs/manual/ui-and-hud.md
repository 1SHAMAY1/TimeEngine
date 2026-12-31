# UI & HUD

TimeEngine separates **in-game UI** (authored with `UIAsset` or `.forgehud.ini` and rendered via `CanvasLayerComponent` / `TimeHUD` / `UIComponent` / `UIWidgetComponent`) from **editor chrome** (`TimeGUI` -> native `ForgeUI` RHI backends).

![UI and HUD Showcase](../../Resources/Media/Screenshots/Showcase_2D_UI_HUD.png)

## Authoring UI Assets (`UIAssetEditor`)

Create a `UIAsset` (`.teasset`) in the **Content Browser** and double-click it to open the dual-view **`UIAssetEditor`** (`Engine/Source/Framework/Application/Include/Editor/Panels/UIAssetEditor.hpp`):
- **Asset Component Hierarchy** manages the nested widget tree inside the canvas.
- **Properties** edits anchors, offsets, sizes, padding, 9-slice margins, rounding, tint colors, and data bindings.
- **Visual Preview** renders the live layout at target aspect ratios.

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

## Scene UI Components

### `CanvasLayerComponent`

Header: `Engine/Source/Runtime/Scene/Include/CanvasLayerComponent.hpp`

Defines a sorted overlay layer for HUDs, pause menus, or tooltips:
- `LayerOrder` (`int`, default `0`) — higher values render on top.
- `Visible` (`bool`, default `true`)
- `InputEnabled` (`bool`, default `true`)

### `UIComponent`, `UICanvasComponent` & `UIImageComponent`

Header: `Engine/Source/Runtime/Scene/Include/UI/UIComponent.hpp`

Base layout and rendering primitives for screen-space UI elements:
- **Layout:** `Anchors` (`TEVector4`), `Position` (`TEVector2`), `Size` (`TEVector2`, default `200x48`), `Pivot` (`TEVector2`), `Padding` (`TEVector4`), `ZOrder` (`int`).
- **Appearance:** `Visible`, `Interactable`, `TintColor` (`TEVector4`), `TexturePath` (`TEString`), `NineSliceMargins` (`TEVector4`, default `8,8,8,8`), `Rounding` (`float`, default `4.0f`).
- **`UICanvasComponent`** adds `ReferenceResolution` (`1920x1080`), `ScaleRule` (`EUIDPIScaleRule::ShortestSide` by default), and `ClipToBounds` (`true`).
- **`UIImageComponent`** adds `PreserveAspect` (`false`).

### `UIWidgetComponent`

Header: `Engine/Source/Runtime/Scene/Include/UIWidgetComponent.hpp`

Instantiates a reusable `UIAsset` either in screen space or anchored to a world-space entity (such as floating health bars or interaction prompts):
- `Space` (`EWidgetSpace::Screen` or world space)
- `DrawSize` (`TEVector2`, default `200x100`)
- `Pivot` (`TEVector2`, default `0.5, 0.5`)
- `Visible` / `Interactable`
- `UIAssetPath` (`TEString`) — loaded via `LoadFromUIAsset(path)`

## Data Binding (`ViewModel`)

Create a **ViewModel** `.teasset` (`Engine/Source/Framework/Asset/Include/ViewModelAsset.hpp` and `Engine/Source/Runtime/UI/Include/TEViewModel.hpp`) to decouple HUD widgets from gameplay classes. Bind UI text, progress bars, and visibility to ViewModel fields so updating a value in C++ or TScript refreshes bound widgets without manual UI polling.

## UI Backend (Native `ForgeUI`)

TimeEngine uses **ForgeUI** natively under `Engine/Source/Runtime/UI/Source/ForgeUI/`:
- **`TimeGUI`** (`Engine/Source/Runtime/UI/Include/TimeGUI.hpp`) — vendor-free immediate-mode & Flexbox editor/tooling UI facade with automatic High-DPI scaling and RHI auto-selected rendering backends.
- **`TimeHUD`** (`Engine/Source/Runtime/UI/Include/TimeHUD.hpp`) — vendor-free retained D-GUI gameplay HUD facade (`TimeHUDScene` + `TimeHUDLayout`) with `.forgehud.ini` hot-reload, `TEViewModel` binding, and single-draw-call GPU-animated rendering.

Game and editor code always targets `TimeGUI` or `TimeHUD` and never includes vendor headers directly.

## Related Documentation

- [UI Asset Editor Reference](/reference/asset-editors/visual-2d#ui-asset)
- [UI, Window, Video & Testing Architecture](/architecture/runtime/ui-window-video-testing)
