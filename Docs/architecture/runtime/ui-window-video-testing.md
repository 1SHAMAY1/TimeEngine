# UI, Window, Video & Testing Architecture

## UI Subsystem (`Engine/Source/Runtime/UI/`)

TimeEngine enforces a **strict one-way UI architecture** validated by `VendorLeakageRule.lua` (`TE_VND08`, `TE_VND11`):

```mermaid
flowchart LR
    Client["Editor Panels, Asset Editors & Game UI"] --> TimeGUI["TimeGUI & TimeHUD Facades\n(TimeGUI.hpp · TimeHUD.hpp)"]
    TimeGUI --> Forge["Native ForgeUI + RHI Auto-Selected Backends\n(Engine/Source/Runtime/UI/Source/ForgeUI/)"]
```

- Client, editor, and plugin code **always** targets `TimeGUI` or `TimeHUD` and never includes `ForgeUI` headers.
- UI backend code inside `Engine/Source/Runtime/UI/Source/ForgeUI/` **never** includes or calls `TimeGUI`.
- Reusable widgets (`Engine/Source/Runtime/UI/Include/Widgets/`): `UICoreWidgets`, `UIContainers`, `UICodeEdit`, `UIMarkdownViewer` (via `md4c`), `UINodeGraph`, `GraphNodes`, `UISearchBar`, `UITextBox`, `UITileView`, `UIToggleSwitch`, `UITreeView`.
- Layout & MVVM helpers: `UIAnchor.hpp`, `UIDPIScaler.hpp`, `UIInputConfig.hpp`, `UIWidget.hpp`, `UIWidgetRegistry.hpp`, `TEViewModel.hpp`, `ClientUINavigationProcessor.hpp`, `TimeHUD.hpp`.
- `IForgeUIRenderBackend::CreateForCurrentRHI()` automatically selects the active graphics backend from `RendererAPI::GetAPI()` (DirectX 11 and OpenGL 4.5 active on Windows; Vulkan returns `CreateForgeUINullBackend()` while `FORGE_HAS_VULKAN=0`; OpenGL ES 3.0 UI overlay is currently blocked on upstream `ForgeBackend_OpenGL.cpp` calling `glDrawElementsBaseVertex` on ES 3.0 contexts).

---

## Window Subsystem (`Engine/Source/Runtime/Window/`)

`Engine/Source/Runtime/Window/Include/` abstracts OS windows and native event bridging behind `IWindow.hpp`:
- `WindowsWindow.hpp` — Windows implementation
- `LinuxWindow.hpp` — Linux implementation
- `MacWindow.hpp` — macOS implementation

Vendor `GLFW` headers remain isolated inside the Window implementation layer. Native keyboard, mouse, focus, and resize callbacks are translated into TimeEngine `Event` objects and dispatched down the `LayerStack`.

---

## Video Subsystem (`Engine/Source/Runtime/Video/`)

Added as the 12th runtime module, `Video` provides asynchronous offscreen viewport recording used by `--record <path.mp4>`:

| Component | Path | Responsibility |
| :--- | :--- | :--- |
| **`IVideoRecorderBackend`** | `Engine/Source/Runtime/Video/Include/IVideoRecorderBackend.hpp` | Abstract encoder backend interface. |
| **`VideoFrameRingBuffer`** | `Engine/Source/Runtime/Video/Include/VideoFrameRingBuffer.hpp` | Thread-safe ring buffer decoupling GPU readback from encoding. |
| **`VideoRecorder`** | `Engine/Source/Runtime/Video/Include/VideoRecorder.hpp` | Lifecycle controller (`VideoRecorderTypes.hpp`). |
| **`OpenH264MP4Backend`** | `Engine/Source/Runtime/Video/Source/Backends/OpenH264MP4Backend.hpp` | Encodes frames with `ThirdParty/openh264/` and muxes MP4 containers via `ThirdParty/minimp4/`. |
| **`ImageSequenceBackend`** | `Engine/Source/Runtime/Video/Source/Backends/ImageSequenceBackend.hpp` | Fallback frame-sequence image writer. |

---

## Testing Subsystem (`Engine/Source/Runtime/Testing/`)

| Header / Folder | Responsibility |
| :--- | :--- |
| `TestRegistry.hpp` | Macro/API registration for engine and plugin unit, integration, and stress tests. |
| `TestHarness.hpp` | Assertions and test execution context. |
| `HeadlessTestRunner.hpp` | Runs registered suites headlessly via `--headless --test`, `--headless --stress-test`, or `TimeEngineCLI test`. |
| `ImageDiff.hpp` | Pixel-level screenshot comparison utility for rendering regression checks. |
| `Fixtures/RuleChecker/{Pass,Fail}/` | Verified fixture corpus used by `premake5 check-rules-tests`. |
