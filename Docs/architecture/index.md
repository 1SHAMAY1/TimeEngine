# Engine Architecture Overview

TimeEngine is a cross-platform **C++20 Integrated Game Development Environment (IGDE)** designed around standalone engine types, a data-oriented Entity-Component System (ECS), multi-backend graphics (`RHI`), strict one-way UI isolation (`TimeGUI`), and dynamic `.teplugin` extensibility.

## Layer Map

```mermaid
flowchart TD
    Core["Core (Engine/Source/Runtime/Core)\nEngineTypes, Memory, Reflection, Events, Threading, Time, Plugin, Audio, CLI, Settings"]
    Runtime["Runtime (11 Additional Modules)\nMath · Network · Physics · RHI · Renderer2D · Scene · Scripting · Testing · UI · Video · Window"]
    Framework["Framework (5 Modules)\nApplication · Asset · Gameplay · Input · VCS"]
    Editor["TimeEditor (TimeEditor/Source)\nTimeEditor · AssetEditorHost · TimeEngineCLI"]
    Plugins["Plugins (Plugins/Shipping & Plugins/Experimental)\nDynamic .teplugin / .dll / .so / .dylib Modules"]

    Core --> Runtime
    Runtime --> Framework
    Framework --> Editor
    Framework --> Plugins
    Editor -. loads via shadow copy .-> Plugins
```

## Module Inventory

### Runtime Modules (`Engine/Source/Runtime/`, 12 Total)

| Module | Role | Architecture Doc |
| :--- | :--- | :--- |
| **`Core`** | Standalone engine types, allocators, reflection, event bus, thread pools, timers, plugin manager, `miniaudio` audio engine, CLI registry, settings, state machine, filesystem, and logging. | [Core](/architecture/runtime/core) |
| **`Math`** | `MathAPI` abstraction over custom math and GLM backing (`TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat`). | [RHI & Renderer2D](/architecture/runtime/rhi-and-renderer) |
| **`Network`** | UDP/loopback transports, `BitStream`, property replication, client prediction, `SpatialHashGrid`, and multiplayer PIE launcher. | [Scripting & Network](/architecture/runtime/scripting-and-network) |
| **`Physics`** | `PhysicsWorld` wrapping Velox XPBD, broadphase/narrowphase collision, and 7 collider components. | [Scene & Physics](/architecture/runtime/scene-and-physics) |
| **`RHI`** | Abstract graphics interfaces and 5 isolated backends (OpenGL 4.5+ DSA, DirectX 11, Vulkan 1.3, OpenGL ES 3.0, Metal). | [RHI & Renderer2D](/architecture/runtime/rhi-and-renderer) |
| **`Renderer2D`** | Batched 2D renderer, materials, post-process stack, nested viewports, render target pool, and cameras. | [RHI & Renderer2D](/architecture/runtime/rhi-and-renderer) |
| **`Scene`** | ECS (`EntityManager`, `ComponentRegistry`, `ComponentMask`), 39 component headers, `SceneSerializer`, `AnimationSubsystem`, and `WorldPartitionSubsystem`. | [Scene & Physics](/architecture/runtime/scene-and-physics) |
| **`Scripting`** | Zero-dependency TScript lexer, Pratt parser, AST, interpreter, reflection bridge, and `TScriptHeaderGen`. | [Scripting & Network](/architecture/runtime/scripting-and-network) |
| **`Testing`** | `HeadlessTestRunner`, `TestHarness`, `TestRegistry`, `ImageDiff`, and Rule Checker `Pass`/`Fail` fixtures. | [UI, Window, Video & Testing](/architecture/runtime/ui-window-video-testing) |
| **`UI`** | One-way `TimeGUI` facade over `UIEngine` / `UIAPI` with isolated `ForgeUI` (default) and `ImGui` backends. | [UI, Window, Video & Testing](/architecture/runtime/ui-window-video-testing) |
| **`Video`** | `VideoRecorder`, `VideoFrameRingBuffer`, `OpenH264MP4Backend`, and `ImageSequenceBackend`. | [UI, Window, Video & Testing](/architecture/runtime/ui-window-video-testing) |
| **`Window`** | `IWindow` OS abstraction (`WindowsWindow`, `LinuxWindow`, `MacWindow`) wrapping GLFW. | [UI, Window, Video & Testing](/architecture/runtime/ui-window-video-testing) |

### Framework Modules (`Engine/Source/Framework/`, 5 Total)

| Module | Role |
| :--- | :--- |
| **`Application`** | App loop, `LayerStack`, `Project`, `Editor` registries & panels, 32 built-in asset editors, `MCPToolRegistry`, and `Packaging` (Windows, Linux, macOS, Web packagers). |
| **`Asset`** | Pure-ECS `AssetWorld`, `AssetTypeRegistry`, `AssetSystems` (Load/Reload/Save/Streaming/GC), `AssetHandle`, `AssetRegistry`, `AssetManager`, `AssetFileWatcher`, and typed asset definitions (`DataAsset`, `TEDataTable`, `TEStringTable`, curves, UI, gameplay assets). |
| **`Gameplay`** | `TFunctionLibrary`, `SaveGame` / `SaveGameManager`, and shared gameplay utilities (`GameplayUtils.hpp`, `CurveUtils.hpp`, `MaterialUtils.hpp`). |
| **`Input`** | `InputSystem`, `InputAction`, `InputMappingContext`, `InputComponent`, `InputRemapper`, `InputRouter`, and `ShortcutManager`. |
| **`VCS`** | `IVCSProvider`, `VCSManager`, `GitVCSProvider`, and `LocalHistoryManager`. |

See [Framework & TimeEditor](/architecture/framework-and-editor) for full details.

## Frame Loop & Determinism

```mermaid
flowchart LR
    Input["1. OS & Input\n(IWindow -> EventDispatcher -> InputSystem)"]
    Fixed["2. Fixed Simulation\n(ECS, PhysicsWorld, TScript)"]
    Snapshot["3. State Snapshot\n(Deterministic Invariants / WIP Rewind)"]
    Render["4. Render Pass\n(Renderer2D -> PostProcessStack -> RHI)"]
    UI["5. Editor & Game UI\n(TimeGUI -> UIEngine/UIAPI -> Backend)"]

    Input --> Fixed --> Snapshot --> Render --> UI
```

::: info Status of Time Manipulation
TimeEngine enforces deterministic coding patterns today: serializable component state, fixed-step physics, `TScriptInterpreter::SnapshotVariables()` / `RestoreVariables(...)`, and pure-data ECS storage. Full runtime timeline scrubbing, continuous snapshot rings, and multi-branch replay remain active architectural goals under development.
:::

## ThirdParty Vendor Inventory (`ThirdParty/`, 17 Total)

Every external library is strictly confined to its engine wrapper or backend implementation:

| Library | Wrapper / Backend Location | Role |
| :--- | :--- | :--- |
| **ANGLE** | `Engine/Source/Runtime/RHI/` (OpenGLES) | OpenGL ES translation layer on desktop |
| **Customizable_Logger** | `Engine/Source/Runtime/Core/` | Structured engine/client logging backend |
| **ForgeUI** | `Engine/Source/Runtime/UI/` | Default isolated UI backend |
| **GLAD** | `Engine/Source/Runtime/RHI/` (OpenGL) | OpenGL 4.5+ function loader |
| **GLFW** | `Engine/Source/Runtime/Window/` | OS window creation and native input callbacks |
| **GLM** | `Engine/Source/Runtime/Math/` | Internal backing for `GLMMathAPI` |
| **IMGUI** | `Engine/Source/Runtime/UI/` | Optional isolated immediate-mode UI backend |
| **md4c** | `Engine/Source/Runtime/UI/` & `Application` | Markdown parser for `UIMarkdownViewer` / `MarkdownAssetEditor` |
| **miniaudio** | `Engine/Source/Runtime/Core/` (Audio) | Cross-platform audio mixing and spatial playback |
| **minimp4** | `Engine/Source/Runtime/Video/` | MP4 container muxer for `OpenH264MP4Backend` |
| **OpenGL-Registry** | `Engine/Source/Runtime/RHI/` (OpenGL) | OpenGL header specifications |
| **openh264** | `Engine/Source/Runtime/Video/` | H.264 video encoder for `OpenH264MP4Backend` |
| **Premake** | Root build system (`Premake5.lua`) | Project generation and Rule Checker host |
| **stb_image** | `Engine/Source/Framework/Asset/` & `RHI` | Image decoding (`.png`, `.jpg`, `.tga`, `.bmp`) |
| **Velox** | `Engine/Source/Runtime/Physics/` | XPBD 2D rigid body & collision solver |
| **volk** | `Engine/Source/Runtime/RHI/` (Vulkan) | Dynamic Vulkan function loader |
| **Vulkan** | `Engine/Source/Runtime/RHI/` (Vulkan) | Vulkan 1.3 SDK headers |
