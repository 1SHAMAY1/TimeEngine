# Core Low-Level Input Subsystem Architecture

The Core Input subsystem in TimeEngine provides low-level hardware device polling ([`Input`](../../../Include/Input/Input.hpp)), key duration tracking (`InputState`), scroll delta accumulation, and key-code translation (`ToImGuiKey`).

> [!NOTE]
> In short, think of the **Core Input Subsystem** as the engine's hardware sensor reader: `Input` queries GLFW directly to see if keys or mouse buttons are physically pressed down, tracks how long keys are held, and converts keycodes for UI system compatibility.

---

## High-Level Action Input Reference Link

- [High-Level Action Mapping & InputSystem Architecture](../../Input/ARCHITECTURE.md) — Documentation for high-level `InputSystem`, `InputMappingContext`, `InputRemapper`, and `InputComponent`.

---

## Core Functions & Usage Rules

### 1. `Input::Init(nativeWindow)`
- **When Used**: Called internally during window creation (`WindowsWindow::Init`) to bind the OS window handle (`GLFWwindow*`).

---

## 2. Immediate Hardware Polling

#### `Input::IsKeyPressed(key)` & `Input::IsMouseButtonPressed(button)`
- **When Used**: Call inside low-level tools, camera controllers, or editor layers for immediate frame-by-frame state checks.

```cpp
if (TE::Input::IsKeyPressed(TE::KeyCode::W)) {
    // Move viewport camera forward
}
```

#### `Input::GetMousePosition()` / `GetMouseX()` / `GetMouseY()`
- **When Used**: Fetch current OS cursor position in window coordinates for picking or UI dragging.

#### `Input::GetMouseScrollDelta()`
- **When Used**: Query mouse wheel scroll delta ($X, Y$). Automatically resets delta values after query.

---

## 3. Key Duration & Event Tracking

#### `Input::OnKeyPressed(...)` & `Input::OnKeyReleased(...)`
- **When Used**: Invoked by event handlers to record `PressedTime` and compute `DurationHeld` in seconds inside `InputState`.

#### `Input::Update(deltaTime)`
- **When Used**: Called every frame inside `Application::Run()` update loop to accumulate `DurationHeld` on active held keys.

---

## 4. Keycode Translation (`Input::ToImGuiKey(key)`)
- **When Used**: Converts TimeEngine `TE::KeyCode` enum values to third-party `ImGuiKey` values for `TimeGUI` text input and shortcut navigation.

---

## Related Architectural Documentation

- [Input Subsystem Architecture](../../Input/ARCHITECTURE.md) — High-level `InputSystem` and `InputComponent` action mapping.
- [Window Subsystem Architecture](../../Window/ARCHITECTURE.md) — GLFW window creation and native input callback setup.

---

## 5. Decentralized Input Routing (`InputRouter` & `IInputProcessor`)

TimeEngine routes input across **Editor UI**, **Client UI (`UIWidget`)**, **Gameplay (`InputSystem`)**, and **Editor Viewport** using a priority-ordered, decentralized chain of responsibility:

- **`IInputProcessor`** (`Include/IInputProcessor.hpp`): Pure abstract interface with `GetPriority()`, `IsEnabled()`, optional `GetInputPolicy()`, `OnEvent(Event&, const InputSurface&)`, and `OnTick(float, const InputSurface&)`.
  - Priority bands (`EInputPriority`): `System (1000)` > `EditorUI (800)` > `ClientUI (600)` > `Gameplay (400)` > `EditorViewport (200)`.
- **`InputRouter`** (`Include/InputRouter.hpp`): Subsystem-agnostic singleton that dispatches events in priority order until `Consumed`/`Captured`, folds enabled processor `InputPolicy` structs into the active effective policy, applies `CursorLockMode` and `ShowCursor` via `Input::SetCursorLockMode` / `Input::SetCursorVisible` while captured (only when changed, restoring `None` + visible on `ReleaseSurfaceCapture()`), tracks per-frame key/mouse consumption (`BeginFrame()`), and manages the active **`InputSurface`** (viewport bounds, hover/focus/capture state, and clamped `ScreenToLocal` coordinate translation).
- **Raw vs. Routed `Input` Queries**:
  - `Input::IsKeyPressed`, `Input::IsMouseButtonPressed`, and `Input::GetMousePosition` remain **raw hardware queries** for `ForgeUIAPI`, `ShortcutManager`, `UITileView`, `InputMappingContextAssetEditor`, and `EditorLayer`.
  - Gameplay and `InputSystem` use **routed queries**: `Input::IsGameplayKeyPressed`, `Input::IsGameplayMouseButtonPressed`, `Input::GetGameplayMouseButtonDown`, `Input::GetViewportMousePosition` (clamped viewport-local coords), and `Input::GetViewportMouseDelta` (zeroed when blocked or `IgnoreLookInput` is active).
- **Unified `InputSystem::EvaluateMapping`**:
  - Evaluates `Keyboard`, `MouseButton`, and `MouseAxis` bindings with `InputModifier` (`Deadzone`, `ScaleNegate`, `Multiplier`) using routed gameplay queries.
  - `PlayerControllerBase::GetActionValue` and `GameManager::EvaluateContextAction` delegate directly to `InputSystem::EvaluateMapping`.
- **Client UI (`ClientUINavigationProcessor`, `UIInputConfig` & `UIAsset`)**:
  - Lives in `Engine/Source/Runtime/UI/` at `EInputPriority::ClientUI`.
  - Reads `UIInputConfig` (`GameOnly`, `UIOnly`, `GameAndUI`, `CursorLockMode`, `ShowCursor`, `IgnoreMoveInput`, `IgnoreLookInput`) from the topmost active `UIWidget` / screen stack and emits the corresponding `InputPolicy`.
  - `UIAsset` (`.teasset`) exposes `m_InputConfig` as a reflected `TE_PROPERTY` (editable in `UIAssetEditor`) and forwards it to the root `UIWidget` in `UIAsset::InstantiateWidgetTree()` when `HasExplicitConfig` is true.
  - Handles focus navigation (`Tab`/`Shift+Tab`, Arrows, `Enter`/`Space`, `Escape` back-button) and reverse Z-order viewport-local click consumption.
- **Polymorphic Viewport Clients (`IViewportClient`)**:
  - `EditorViewportClient` (active in `Edit` & `Simulate`): enables editor grid, gizmos, overlays, camera pan/zoom/WASD, and selection.
  - `GameViewportClient` (active in PIE `Play`): disables editor grid/gizmos/overlays, captures input on viewport click (consuming the initial click), draws capture boundary + hint, clips `UIWidget::DrawViewportWidgets()` to `InputSurface`, and releases capture via `ShortcutManager` (`Editor.ReleaseViewportCapture`, default `Shift+F1`) or unconsumed `Escape`.
