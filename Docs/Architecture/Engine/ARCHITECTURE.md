# TimeEngine Master Architecture & Subsystem Directory

This document serves as the high-level master architectural index for **TimeEngine**, detailing the engine runtime directory structure, core execution pipeline, and providing direct navigation links to all subsystem architectural documentation across the codebase.

> [!NOTE]
> In short, **TimeEngine** is a high-performance 2D/3D game engine and editor built in C++17. It features a multi-threaded architecture (6 dedicated worker thread pools), modular Entity-Component-System (ECS) scene graph, multi-backend graphics API abstraction (OpenGL 4.5 DSA, DirectX 11, Vulkan 1.3, OpenGL ES 3.0), immediate-mode `TimeGUI` rendering, action-mapped input system, physics/collisions, and dynamic OS shared-library plugin support (`.teplugin` / `.dll`).

---

## 🏛️ Top-Level Engine Structure

```
TimeEngine/
├── Engine/
│   ├── Include/                  # Vendor-insulated public header files & interfaces
│   ├── Plugins/                  # Engine dynamic plugins (MCPPlugin remote AI receiver)
│   ├── src/                      # Engine C++ source code & subsystem implementations
│   │   ├── Camera/               # 2D/3D projection camera math & controllers
│   │   ├── Core/                 # Engine main loop, thread pools, ECS, physics, asset manager
│   │   ├── Editor/               # Visual editor workspace modes & asset tab inspectors
│   │   ├── Input/                # High-level action mapping context system
│   │   ├── Renderer/             # Multi-API renderer backends (OpenGL, DX11, Vulkan, OpenGLES)
│   │   ├── Utils/                # Engine toolbox (MathUtils, TimeGUI, Win32/POSIX OS platform)
│   │   └── Window/               # OS native window creation (GLFW/Win32) & swap chain
```

---

## 🗺️ Master Subsystem Architecture Index

Each link below opens a detailed, dedicated architectural reference document:

### 1. Engine Core & Framework Subsystems
* 🎬 **[Scene & ECS Architecture](Source/Runtime/Scene/Source/ARCHITECTURE.md)** — Entity lifespan (`EntityManager`), components, `.tescene` serialization, and runtime playback.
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
  * 🎨 **[Material System Architecture](../Plugins/Shipping/MaterialSystemPlugin/ARCHITECTURE.md)** — Node-based material pass stack, uniform caching, and `.tematerial` serialization.

### 3. Engine Tools, Viewport & Windowing
* 🛠️ **[Editor Subsystem Architecture](Source/Framework/Application/Source/Editor/ARCHITECTURE.md)** — Visual editor workspace modes (`EditorModeRegistry`), specialized asset inspectors (`AssetEditorRegistry`), and toolbars.
* 🎯 **[High-Level Input Architecture](Source/Framework/Input/Source/ARCHITECTURE.md)** — Action mapping contexts (`InputSystem`, `InputAction`, `InputMappingContext`), priority contexts, and `InputComponent`.
* 📷 **[Camera Subsystem Architecture](Source/Runtime/Renderer2D/Source/Camera/ARCHITECTURE.md)** — 2D/3D camera matrix calculation (`Camera`), `OrthographicCamera`, `PerspectiveCamera`, and `PlayerCameraComponent`.
* 🖥️ **[Window Subsystem Architecture](Source/Runtime/Window/Source/ARCHITECTURE.md)** — Native window abstraction (`IWindow`, `WindowsWindow`), GLFW callbacks, VSync, and swap chain buffers.
* 🖼️ **[UI Engine & UIAPI Subsystem Architecture](Source/Runtime/UI/Source/ARCHITECTURE.md)** — Multi-backend UI abstraction (`UIEngine`, `UIAPI`), `ForgeUIAPI`, `ImGuiUIAPI`, and thread-safe context binding.

### 4. Engine Plugins
* 📖 **[All Plugins User Guide](../../UserGuide.md#plugins-23-total)** — Full reference for all 5 `Shipping/` and 18 `Experimental/` plugins.
  * 🤖 **[MCP Plugin Architecture](../Plugins/Shipping/MCPPlugin/ARCHITECTURE.md)** — Model Context Protocol HTTP/SSE server plugin listening on port `3000` for remote AI engine automation.

