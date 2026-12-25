# Layers & LayerStack Architecture

The Layers subsystem in TimeEngine handles modular execution stacks ([`LayerStack`](../../../Include/Layers/LayerStack.hpp)), application update dispatching, GUI rendering passes, and event propagation pipelines ([`Layer`](../../../Include/Layers/Layer.hpp)).

> [!NOTE]
> In short, think of the **Layers Subsystem** as a stack of transparent animation sheets: regular game layers (like 2D Scene, Camera, or Game World) sit at the bottom, while overlay layers (like `TimeGUILayer`, Editor Panels, Profiler, and Settings Dialogs) sit on top. Every frame, the engine updates and draws layers from back to front, but passes user events from top to bottom so overlays can consume inputs first.

---

## Layer Pipeline & Data Flow

```mermaid
flowchart TD
    OSEvent["OS Hardware Event"] -->|Propagated Top-to-Bottom| Overlays["Overlays (TimeGUILayer, Profiler)"]
    Overlays -->|Can mark event as Handled| Handled["Event Handled / Consumed"]
    Overlays --> ApplicationLayers["Application Layers (EditorLayer, GameLayer)"]
    ApplicationLayers -->|Rendered Bottom-to-Top| FinalFrame["Final Viewport Frame Screen"]
```

---

## Core Classes & Subsystem Roles

1. **[`TE::Layer`](../../../Include/Layers/Layer.hpp)**: Base class defining life cycle hooks:
   - `OnAttach()`: Called when layer is pushed to `LayerStack`.
   - `OnDetach()`: Called when layer is popped or removed.
   - `OnUpdate()`: Frame logic and rendering pass.
   - `OnTimeGUIRender()`: Immediate-mode GUI rendering pass.
   - `OnEvent(event)`: Input event handler.
2. **[`TE::LayerStack`](../../../Include/Layers/LayerStack.hpp)**: Vector container dividing normal layers (`0` to `m_LayerInsertIndex`) from overlays (`m_LayerInsertIndex` to end).

---

## Key Functions & Usage Guidelines

### 1. `LayerStack::PushLayer(layer)` vs `LayerStack::PushOverlay(overlay)`
- **`PushLayer(layer)`**: Pushes a standard application layer (e.g. `EditorLayer`, `CameraLayer`). Inserted in the lower half of the stack before overlays.
- **`PushOverlay(overlay)`**: Pushes a high-priority overlay layer (e.g. `TimeGUILayer`, `ProfilingLayer`, `EngineSettingsLayer`). Inserted at the top of the stack so it receives events first and draws over game content.

```cpp
// Pushing standard layer vs top-level overlay
m_LayerStack.PushLayer(new EditorLayer());
m_LayerStack.PushOverlay(new TimeGUILayer());
```

---

### 2. Deferred Layer Removal (`MarkLayerForRemoval` & `ProcessDeferredRemovals`)
- **When Used**: Called when closing modal overlay layers (like `EngineSettingsLayer` or `ProjectHubLayer`).
- **Why Deferred**: Prevents iterator invalidation and crashes if a layer requests its own removal while `LayerStack` is iterating through `OnUpdate()` or `OnEvent()`.

```cpp
// Mark layer for safe removal at end of frame
m_LayerStack.MarkLayerForRemoval(this);
```

---

### 3. Layer Hooks

#### `Layer::OnEvent(event)`
- **When Used**: Called during top-to-bottom event dispatching in `Application::OnEvent()`.
- **Rule**: If an overlay consumes an event (e.g. clicking a GUI button on `TimeGUILayer`), set `event.Handled = true` to stop the event from falling through to game viewport layers below.

```cpp
void EditorLayer::OnEvent(TE::Event &e) {
    m_Camera.OnEvent(e);
    if (e.Handled) return; // Stopped if consumed
}
```

---

## Active Engine Layers

- **`EditorLayer`**: Main 2D editor workspace layer.
- **`TimeGUILayer`**: Core ImGui context layer.
- **`LogoLayer`**: Engine startup splash / welcome intro layer.
- **`ProjectHubLayer`**: Startup project browser dialog.
- **`ProfilingLayer`**: Interactive UE5/Godot-style performance profiler panel reading live `ProfileFrameSnapshot` ring buffers from `Runtime/Core::Instrumentor` (toolbar with Record/Stop/Dump/Pause/Jump-to-Spike, clickable 300-frame scrubber with 16.67ms/8.33ms budget lines, multi-thread Flame Graph, Call Tree & Hotspots, Overview with P95/P99/1% Low, Rendering, real OS + `TE_PROFILE_MEMORY` Memory tab, and Subsystems tab).
- **`EngineSettingsLayer`**: Engine configuration and graphics backend options.

---

## Launch Modes & Play-in-Editor Camera

- **Headless vs NullRHI**:
  - `--headless`: Runs with a hidden window for offscreen rendering (used for CLI screenshots and MP4 recording).
  - `-nullrhi`: Skips window and swapchain creation and exits early (used for non-rendering tests).
- **Auto Play-in-Editor (`--play` / `--pie`)**: When `Application::IsAutoPlayRequested()` is true, `EditorLayer::OnAttach()` calls `OnScenePlay()` automatically once the startup scene finishes loading.
- **Play-Mode Camera (`EditorLayer.cpp`)**: In `SceneState::Play`, `EditorLayer` renders using the first entity with a `PlayerCameraComponent` (`OrthographicSize` controls framing; `Z` position does not zoom orthographic views). The legacy hardcoded `"Camera"` tag fallback (`orthoSize = 5.0f`) has been removed.

---

## Related Architectural Documentation

- [Editor Architecture](../../Editor/ARCHITECTURE.md) — Documentation for `EditorLayer` and editor modes.
- [Window Architecture](../../Window/ARCHITECTURE.md) — Documentation for OS window creation and event callback dispatch.
- [Utils & TimeGUI Architecture](../../Utils/ARCHITECTURE.md) — Documentation for `TimeGUI` rendering primitives.
