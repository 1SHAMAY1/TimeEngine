# TimeEngine Master Architecture & Subsystem Directory

This document serves as the high-level master architectural index for **TimeEngine**, detailing the engine runtime directory structure, plain-English summaries of all **11 Runtime** and **5 Framework** subsystems, and direct navigation links to subsystem architectural docs.

> [!NOTE]
> In short, **TimeEngine** is a 2D/3D game engine and editor built in modern C++ (C++20 / C++Latest). It uses standalone engine types (no raw `std::` containers in engine code), a modular Entity-Component-System (ECS) scene graph, multi-backend graphics abstraction (OpenGL 4.5 DSA, DirectX 11, Vulkan 1.3, OpenGL ES 3.0, Metal), immediate-mode `TimeGUI` rendering, action-mapped input, deterministic physics/networking, built-in version control (`VCS`), headless testing (`Testing`), and dynamic OS shared-library plugins (`.teplugin` / `.dll` / `.so`).

---

## 🏛️ Top-Level Engine Structure

```
TimeEngine/
├── Engine/Source/
│   ├── Runtime/                  # 11 core runtime subsystems
│   │   ├── Core/                 # Standalone types, memory, events, time, logging, plugin manager
│   │   ├── Math/                 # Math types and utilities (TEVector, TEMatrix4, TEQuat)
│   │   ├── Network/              # Multiplayer transport, replication, prediction, PIE launcher
│   │   ├── Physics/              # Rigid body dynamics (PhysicsWorld / Velox XPBD) & collision
│   │   ├── RHI/                  # Multi-API graphics backends (OpenGL, DX11, Vulkan, OpenGLES, Metal)
│   │   ├── Renderer2D/           # Batched 2D renderer & camera subsystem
│   │   ├── Scene/                # ECS scene graph & .teasset serialization
│   │   ├── Scripting/            # Embedded TScript language runtime
│   │   ├── Testing/              # Headless test runner, ECS tests, image diff, rule-checker fixtures
│   │   ├── UI/                   # UIEngine / UIAPI abstraction & TimeGUI wrapper
│   │   └── Window/               # OS native window creation & swap chain
│   └── Framework/                # 5 higher-level engine framework subsystems
│       ├── Application/          # Layers, Project config, and 27 core asset/editor panels
│       ├── Asset/                # AssetHandle, AssetRegistry, loading/reimport (.teasset)
│       ├── Gameplay/             # TObject, TComponent, hierarchy, gameplay utilities
│       ├── Input/                # Action mapping contexts & InputComponent
│       └── VCS/                  # Version control abstraction, Git provider & local history
└── Plugins/
    ├── Shipping/                 # 4 production-ready plugins (SpriteEditor, DialogueRunner, MCP, Lighting2D)
    └── Experimental/             # 18 experimental plugins (8 active, 10 stubs/prototypes)
```

> **Note on `MaterialSystemPlugin`:** The Material System moved into the core engine (`Engine/Source/Framework/Application/Source/Editor/MaterialAssetEditor.cpp`) with unified `.teasset` defaults (commit `be605362`).

---

## 🔎 Plain-English Subsystem Breakdown (Highlighting `Core`, `Network`, `VCS`, `Testing`)

### Runtime Subsystems (11)
| Subsystem | What it does in plain English | Real Folders / Key Headers | Connects to |
|---|---|---|---|
| **Core** | The engine's toolbox: standalone containers/strings/smart pointers, event bus, timers, thread pools, logging, and dynamic plugin loading. | `Include/`, `Source/`, `Events/`, `Time/`, `Plugin/` | Everything depends on `Core` |
| **Math** | Vectors, matrices, quaternions, and math helpers used for transforms, cameras, physics, and UI layout. | `Include/`, `Source/` | `Scene`, `Physics`, `Renderer2D`, `UI` |
| **Network** | Handles multiplayer communication: UDP/loopback transports, bit-level serialization, property replication, client-side prediction, spatial interest culling, and multi-instance PIE launching. | `BitStream.hpp`, `ITransport.hpp`, `UdpTransport.hpp`, `LoopbackTransport.hpp`, `NetworkManager.hpp`, `NetworkRegistry.hpp`, `NetworkObjectComponent.hpp`, `NetworkTransformComponent.hpp`, `PredictionSubsystem.hpp`, `SpatialHashGrid.hpp`, `TEReplicatedProperty.hpp`, `TEFastArraySerializer.hpp`, `MultiplayerPIELauncher.hpp` | `Scene` components, `Core`, `Application` |
| **Physics** | Simulates gravity, rigid bodies, collisions, joints, and soft bodies (`PhysicsWorld` / Velox XPBD). | `Include/`, `Source/`, `Collision/` | `Scene`, `Core`, `Math` |
| **Renderer2D** | Draws 2D sprites, shapes, tilemaps, text, and cameras in efficient GPU batches. | `Include/`, `Source/`, `Camera/` | `RHI`, `Scene`, `Asset` |
| **RHI** | Translates engine draw calls to the active graphics API (OpenGL, DX11, Vulkan, OpenGLES, Metal) while isolating vendor headers. | `Include/`, `Source/Backends/` | `Renderer2D`, `UI`, `Window` |
| **Scene** | Holds the ECS world (`EntityManager`), 37+ component headers, `.teasset` serialization, and runtime play/rewind simulation. | `Include/`, `Source/` | `Physics`, `Renderer2D`, `Scripting`, `Network`, `Asset` |
| **Scripting** | Runs the embedded zero-dependency **TScript** language (lexer, parser, AST, interpreter, reflection bridge). | `Include/`, `Source/` | `Scene`, `Gameplay`, `Application` |
| **Testing** | Automated quality checks: runs headless tests, ECS unit tests, pixel image diffs, and stores Pass/Fail fixtures for the Premake rule checker (STL ban, memory safety, vendor isolation, include order). | `HeadlessTestRunner.hpp`, `TestHarness.hpp`, `TestRegistry.hpp`, `ImageDiff.hpp`, `ECSTests.cpp`, `Fixtures/RuleChecker/{Pass,Fail}/` | `Core`, `Scene`, CI / `RunTests.bat` |
| **UI** | Abstracts immediate-mode UI (`UIEngine`, `UIAPI`) with isolated `ImGuiUIAPI` / `ForgeUIAPI` backends so client code only talks to `TimeGUI`. | `Include/`, `Source/` | `Application`, `RHI`, `Window` |
| **Window** | Creates OS windows, receives native keyboard/mouse/resize events, and manages VSync and swap chain buffers. | `Include/`, `Source/` | `Core` events, `RHI`, `Input`, `Application` |

### Framework Subsystems (5)
| Subsystem | What it does in plain English | Real Folders / Key Headers | Connects to |
|---|---|---|---|
| **Application** | Runs the editor & app loop: `LayerStack`, `.teproj` project config, workspace panels, and all 27 core Asset Editors. | `Include/`, `Source/Layers/`, `Source/Project/`, `Source/Editor/` | All Runtime & Framework layers |
| **Asset** | Tracks assets by 64-bit `AssetHandle`, resolves paths via `AssetRegistry`, and handles importing/reimporting (unified default `.teasset`). | `Include/`, `Source/` | `Application`, `Renderer2D`, `Scene` |
| **Gameplay** | Provides the reflected base object (`TObject`), spatial components (`TComponent`), object hierarchy, picking, and pooling. | `Include/`, `Source/` | `Scene`, `Scripting`, `Application` |
| **Input** | Turns raw keyboard/mouse/gamepad presses into named game actions with prioritized `InputMappingContext`s. | `Include/`, `Source/` | `Window`, `Gameplay`, `Scene` |
| **VCS** | Built-in version control and safety net: defines a provider interface (`IVCSProvider`), ships a Git provider (`GitVCSProvider`), and maintains automatic local file history snapshots (`LocalHistoryManager`). | `IVCSProvider.hpp`, `VCSManager.hpp`, `GitVCSProvider.hpp`, `VCSTypes.hpp`, `LocalHistoryManager.hpp`, `LocalHistoryTypes.hpp` | `Application` (Editor UI & Asset saving), `Core` |

---

## 🗺️ Master Subsystem Architecture Index

Each link below opens a detailed, dedicated architectural reference document:

### 1. Engine Core & Framework Subsystems
* 🎬 **[Scene & ECS Architecture](Source/Runtime/Scene/Source/ARCHITECTURE.md)** — Entity lifespan (`EntityManager`), components, `.teasset` serialization, and runtime playback.
* ⚛️ **[2D Physics Architecture](Source/Runtime/Physics/Source/ARCHITECTURE.md)** — Rigid body dynamics (`PhysicsWorld` / Velox XPBD), joints, and soft bodies.
* 💥 **[2D Collision Architecture](Source/Runtime/Physics/Source/Collision/ARCHITECTURE.md)** — Broadphase spatial pair filtering and narrowphase collision checks.
* 📦 **[Asset Subsystem Architecture](Source/Framework/Asset/Source/ARCHITECTURE.md)** — 64-bit `AssetHandle` mappings, path registry (`AssetRegistry`), prototype metadata, and image I/O.
* 🎮 **[GameFramework Architecture](Source/Framework/Gameplay/Source/ARCHITECTURE.md)** — Reflected base object (`TObject`), spatial component (`TComponent`), hierarchy, picking, and object pooling.
* ⚡ **[Events Subsystem Architecture](Source/Runtime/Core/Source/Events/ARCHITECTURE.md)** — Blocking event classes (`ApplicationEvent`, `KeyEvent`, `MouseEvent`) and type-safe `EventDispatcher`.
* 🥞 **[Layers Subsystem Architecture](Source/Framework/Application/Source/Layers/ARCHITECTURE.md)** — Modular execution stack (`LayerStack`), regular game layers vs top-priority GUI overlays.
* ⏱️ **[Core Time Architecture](Source/Runtime/Core/Source/Time/ARCHITECTURE.md)** — Frame delta calculation, fixed metronome tickers (`Ticker`), and static delayed timers (`Timer`).
* 📁 **[Project Subsystem Architecture](Source/Framework/Application/Source/Project/ARCHITECTURE.md)** — Active workspace config (`ProjectConfig`), root directory resolution, and `.teproj` serialization.
* 🔌 **[Plugin Manager Architecture](Source/Runtime/Core/Source/Plugin/ARCHITECTURE.md)** — Dynamic OS library loader (`LoadLibraryW` / `dlopen`), `.teplugin` descriptor parser, and symbol factories.
* 📜 **[TScript Scripting Subsystem Architecture](Source/Runtime/Scripting/Source/ARCHITECTURE.md)** — Embedded zero-dependency scripting language (Lexer, Parser, AST, Interpreter, reflection bridge).

### 2. Graphics & Rendering Subsystems
* 🎨 **[RHI & Renderer Backends Architecture](Source/Runtime/RHI/Source/Backends/ARCHITECTURE.md)** — Multi-API RHI abstraction and 2D batching pipeline (`Renderer2D`, `RenderBatcher`).
  * 🔷 **[DirectX 11 Backend Architecture](Source/Runtime/RHI/Source/Backends/DirectX11/ARCHITECTURE.md)** — Direct3D 11 hardware backend (`DX11Context`, HLSL shaders).
  * 📱 **[OpenGL ES Backend Architecture](Source/Runtime/RHI/Source/Backends/OpenGLES/ARCHITECTURE.md)** — Embedded & mobile OpenGL ES 3.0 hardware backend.
  * 🌋 **[Vulkan Backend Architecture](Source/Runtime/RHI/Source/Backends/Vulkan/ARCHITECTURE.md)** — Explicit Vulkan 1.3 low-overhead hardware backend (`volk`, SPIR-V).
  * 🎨 **[Material Editor User Guide](../../UserGuides/AssetEditors/Visual2D/MaterialEditor.md)** — Core `MaterialAssetEditor` (`.teasset` default; previously under `MaterialSystemPlugin`).

### 3. Engine Tools, Viewport & Windowing
* 🛠️ **[Editor Subsystem Architecture](Source/Framework/Application/Source/Editor/ARCHITECTURE.md)** — Visual editor workspace modes (`EditorModeRegistry`), specialized asset inspectors (`AssetEditorRegistry`), and toolbars.
* 🎯 **[High-Level Input Architecture](Source/Framework/Input/Source/ARCHITECTURE.md)** — Action mapping contexts (`InputSystem`, `InputAction`, `InputMappingContext`), priority contexts, and `InputComponent`.
* 📷 **[Camera Subsystem Architecture](Source/Runtime/Renderer2D/Source/Camera/ARCHITECTURE.md)** — 2D/3D camera matrix calculation (`Camera`), `OrthographicCamera`, `PerspectiveCamera`, and `PlayerCameraComponent`.
* 🖥️ **[Window Subsystem Architecture](Source/Runtime/Window/Source/ARCHITECTURE.md)** — Native window abstraction (`IWindow`, `WindowsWindow`), GLFW callbacks, VSync, and swap chain buffers.
* 🖼️ **[UI Engine & UIAPI Subsystem Architecture](Source/Runtime/UI/Source/ARCHITECTURE.md)** — Multi-backend UI abstraction (`UIEngine`, `UIAPI`), `ForgeUIAPI`, `ImGuiUIAPI`, and thread-safe context binding.

### 4. Engine Plugins
* 📖 **[All Plugins User Guide](../../UserGuide.md#plugins-22-total)** — Full reference for all 4 `Shipping/` and 18 `Experimental/` plugins.
  * 🤖 **[MCP Plugin Architecture](../Plugins/Shipping/MCPPlugin/ARCHITECTURE.md)** — Model Context Protocol HTTP/SSE server plugin for remote AI engine automation.
