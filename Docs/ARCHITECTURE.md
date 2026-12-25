# TimeEngine Architecture & Build System Overview

Welcome to the big-picture guide to how **TimeEngine** is organized and built.

> **In Plain English:** TimeEngine is a custom C++20/C++Latest 2D/3D game engine and visual editor. It is designed around **deterministic simulation** with built-in **time manipulation** (rewind, slow-motion, and state branching), a multi-backend renderer (OpenGL 4.5 DSA, DirectX 11, Vulkan 1.3, OpenGL ES 3.0, and Metal), an Entity-Component-System (ECS), and a one-way UI wrapper (`TimeGUI`) so the engine never depends directly on vendor UI libraries.

---

## 1. Big-Picture Layer Map

TimeEngine is split into clear layers so changes in a lower layer stay clean and higher layers stay easy to swap or extend:

```mermaid
flowchart TD
    Core["Core Layer\n(Engine/Source/Runtime/Core)\nTypes, Memory, Threading, Events, PluginManager, Time"]
    Runtime["Runtime Layer\n(Engine/Source/Runtime/*)\nMath, Network, Physics, Renderer2D, RHI, Scene/ECS, Scripting, Testing, UI, Window"]
    Framework["Framework Layer\n(Engine/Source/Framework/*)\nApplication & Editor, Asset, Gameplay, Input, VCS"]
    Editor["TimeEditor Application\n(TimeEditor/Source)\nCLI, Crash, IPC, AssetEditorHost, Main Workspace"]
    Plugins["Plugins\n(Plugins/Shipping & Plugins/Experimental)\nDynamic .teplugin / .dll / .so Modules"]

    Core --> Runtime
    Runtime --> Framework
    Framework --> Editor
    Framework --> Plugins
    Editor -. loads at runtime .-> Plugins
```

- **Core** provides the standalone engine types (`TEString`, `TEArray`, `TERef`, `TEScope`), threading pools, event dispatch, time/ticker utilities, and the dynamic plugin loader.
- **Runtime** implements the hardware-facing and simulation systems (`Math`, `Network`, `Physics`, `Renderer2D`, `RHI`, `Scene`, `Scripting`, `Testing`, `UI`, and `Window`).
- **Framework** builds game-ready workflows on top of Runtime: `Application` (including core `Editor` panels and 27 asset editors), `Asset` loading/saving, `Gameplay` classes, action-mapped `Input`, and `VCS` integration.
- **TimeEditor** is the desktop visual editor application you launch to build games, inspect scenes, and host standalone asset editors (`AssetEditorHost`).
- **Plugins** extend both the engine and editor dynamically via `.teplugin` descriptors partitioned into `Shipping/` (4 folders: `DialogueRunnerPlugin`, `Lighting2DPlugin`, `MCPPlugin`, `SpriteEditorPlugin`) and `Experimental/` (18 folders). `MaterialSystemPlugin` has been moved into core (`MaterialAssetEditor.cpp`).

---

## 2. Frame Loop & Deterministic Time-Reversal Flow

Every frame runs in a predictable order so gameplay can be recorded, rewound, slowed down, or branched cleanly:

```mermaid
flowchart LR
    Input["1. Gather Input\n(InputSystem & Events)"]
    Fixed["2. Fixed Simulation Step\n(ECS, Physics, TScript)"]
    Snapshot["3. Time Snapshot / History\n(Record or Rewind State)"]
    Render["4. Render Frame\n(Renderer2D -> RHI Backend)"]
    UI["5. Editor & Game UI\n(TimeGUI -> UIAPI -> Backend)"]

    Input --> Fixed --> Snapshot --> Render --> UI
```

- **Forward Play:** Physics, scripts, and ECS systems advance using fixed-step delta time and save deterministic state snapshots.
- **Rewind / Slow-Motion:** TimeEngine steps backward through recorded snapshots or scales the simulation delta without altering the underlying rendering or UI pipeline.
- **State Branching:** Resuming from an earlier snapshot starts a fresh timeline from that exact deterministic state.

---

## 3. Modular Subsystem Architecture Guides

- **[TimeEngine User Guide](UserGuide.md)** — Master index for all 27 core Asset Editors (unified `.teasset` default extension), 22 Plugins (4 Shipping, 18 Experimental), and Core Editor tools.
- **[C++, TScript & Hybrid Workflow Guide](UserGuides/CppAndHybridWorkflow.md)** — Cross-platform `<ProjectDir>/Source/` game modules (`--project=<path>`), `<ProjectDir>/Artifacts/` layout, bidirectional C++ ↔ TScript reflection (`TScriptHeaderGen` + `TEHT`), and shadow-copy hot-reload.
- **[Engine Modular Architecture](Architecture/Engine/ARCHITECTURE.md)** — Runtime subsystems (`Core`, `Math`, `Network`, `Physics`, `Renderer2D`, `RHI`, `Scene`, `Scripting`, `Testing`, `UI`, `Window`) and framework layers (`Application`, `Asset`, `Gameplay`, `Input`, `VCS`).
  - **[Project Subsystem Architecture](Architecture/Engine/Source/Framework/Application/Source/Project/ARCHITECTURE.md)** — Active workspace configuration (`ProjectConfig`), root directory resolution, and `.teproj` serialization.
  - **[Events Subsystem Architecture](Architecture/Engine/Source/Runtime/Core/Source/Events/ARCHITECTURE.md)** — Blocking event classes (`ApplicationEvent`, `KeyEvent`, `MouseEvent`) and type-safe `EventDispatcher`.
  - **[Multi-Threading & Task System Architecture](Architecture/Engine/Source/Runtime/Core/Include/Threading/ARCHITECTURE.md)** — Dedicated thread pools (`ThreadPool`, `TaskSystem`) and async job macros (`SUBMIT_CALC`, `SUBMIT_AI`).
  - **[Layers Subsystem Architecture](Architecture/Engine/Source/Framework/Application/Source/Layers/ARCHITECTURE.md)** — Modular execution stack (`LayerStack`), regular game layers vs top-priority GUI overlays.
  - **[Plugin Manager Architecture](Architecture/Engine/Source/Runtime/Core/Source/Plugin/ARCHITECTURE.md)** — Dynamic OS library loader (`LoadLibraryW` / `dlopen`), `.teplugin` descriptor parser, and symbol factories.
- **[TimeEditor IGDE Architecture](Architecture/TimeEditor/Source/ARCHITECTURE.md)** — Visual editor startup, workspace modes, layout manager, saving, and viewport rendering.
- **[Marketplace Plugins Guide](UserGuide.md#plugins-22-total)** — Dynamic `.dll`/`.so` plugin slot architecture partitioned into `Shipping/` (4) and `Experimental/` (18) tiers.
  - **[MCP Plugin Architecture](Architecture/Plugins/Shipping/MCPPlugin/ARCHITECTURE.md)** — Model Context Protocol HTTP/SSE AI receiver plugin (`http://127.0.0.1:3000`).

---

## 4. Tiered Premake Build Pipeline

TimeEngine uses **Premake5** ([`premake5.lua`](../premake5.lua)) with a **Tiered Parallel Compilation Pipeline**:
- Generated solution and project files live in `Artifacts/Intermediate/ProjectFiles/<toolset>/`.
- Intermediate object files (`.obj`, `.o`, `.pch`) live in `Artifacts/Intermediate/<config>/`.
- Compiled binaries (`.dll`, `.exe`, `.pdb`, `.so`, `.dylib`) live in `Artifacts/Bin/<config>/`.

```mermaid
flowchart TD
    T1["Tier 1: ThirdParty Libraries\n(GLM, GLFW, Velox, ForgeUI, Logger)"]
    T2["Tier 2: PCH, TEHT & Core Types\n(PreRequisites.h, TEHT, TECore, TEMath)"]
    T3["Tier 3: Abstract Interfaces\n(TERHI, IWindow, UIAPI, IPlugin)"]
    T4["Tier 4: Concrete Backends & Subsystems in Parallel\n(OpenGL, Vulkan, DX11, GLES, Metal, TEScene, TEScripting, TETesting)"]
    T5["Tier 5: TimeEditor & Plugins in Parallel"]

    T1 --> T2 --> T3 --> T4 --> T5
```

### Generating & Opening Project Files

| Platform & Toolset | Generation Script | Generated Workspace / Solution Path |
|---|---|---|
| **Windows (MSVC)** | `Scripts\Windows\MSVC\GenerateProjectFiles.bat` | `Artifacts\Intermediate\ProjectFiles\vs2022\TimeEngine.sln` |
| **Windows (Clang-cl)** | `Scripts\Windows\Clang\GenerateProjectFiles.bat` | `Artifacts\Intermediate\ProjectFiles\clangcl\TimeEngine.sln` |
| **Windows (MinGW)** | `Scripts\Windows\MinGW\GenerateProjectFiles.bat` | `Artifacts\Intermediate\ProjectFiles\mingw\` |
| **macOS (Xcode)** | `bash Scripts/Mac/Xcode/GenerateProjectFiles.sh` | `Artifacts/Intermediate/ProjectFiles/xcode/TimeEngine.xcworkspace` |
| **macOS (Makefiles)** | `bash Scripts/Mac/Makefiles/GenerateProjectFiles.sh` | `Artifacts/Intermediate/ProjectFiles/gmake-mac/` |
| **Linux (GCC)** | `bash Scripts/Linux/GCC/GenerateProjectFiles.sh` | `Artifacts/Intermediate/ProjectFiles/gmake-linux/` |
| **Linux (Clang)** | `bash Scripts/Linux/Clang/GenerateProjectFiles.sh` | `Artifacts/Intermediate/ProjectFiles/gmake-clang/` |

### Opening in Visual Studio & Debugging
1. Open `Artifacts\Intermediate\ProjectFiles\vs2022\TimeEngine.sln`.
2. In Solution Explorer, right-click **`TimeEditor`** and select **Set as Startup Project**.
3. Select your build configuration (e.g., `Debug` or `CommercialRelease`) and target `x64`.
4. Press **F5** to compile and run with the debugger attached.

### Command-Line Building

#### Windows (MSVC)
```bat
:: Generate Visual Studio 2022 project files
Scripts\Windows\MSVC\GenerateProjectFiles.bat

:: Compile x64 Debug build via project script
Scripts\Windows\MSVC\BuildDebug.bat
```

#### Linux / Unix (GCC / Clang)
```bash
# 1. Setup submodules & dependencies
bash Scripts/Linux/SetupSubmodules.sh

# 2. Generate workspace Makefiles:
bash Scripts/Linux/GCC/GenerateProjectFiles.sh
# OR Clang:
bash Scripts/Linux/Clang/GenerateProjectFiles.sh

# 3. Build the engine and editor:
bash Scripts/Linux/GCC/BuildDebug.sh
# OR Clang:
bash Scripts/Linux/Clang/BuildDebug.sh
```

---

## 5. Automation & Tooling Scripts (`Scripts/`)

- **[`Scripts/Windows/RunTests.bat`](../Scripts/Windows/RunTests.bat)** — Runs headless unit and integration test suites.
- **[`Scripts/Windows/RunStressTests.bat`](../Scripts/Windows/RunStressTests.bat)** — Multi-threaded memory and entity stress testing harness.
- **[`Scripts/Linux/SetupSubmodules.sh`](../Scripts/Linux/SetupSubmodules.sh)** / **[`Scripts/Windows/SetupSubmodules.bat`](../Scripts/Windows/SetupSubmodules.bat)** — Dependency validator, submodule updater, and Premake downloader.
- **[`Scripts/Linux/GCC/`](../Scripts/Linux/GCC/)** & **[`Scripts/Linux/Clang/`](../Scripts/Linux/Clang/)** — Dedicated Linux build scripts.
- **[`Scripts/Windows/MSVC/`](../Scripts/Windows/MSVC/)**, **[`Scripts/Windows/Clang/`](../Scripts/Windows/Clang/)**, **[`Scripts/Windows/MinGW/`](../Scripts/Windows/MinGW/)** — Dedicated Windows build scripts.
- **[`Scripts/Mac/Makefiles/`](../Scripts/Mac/Makefiles/)** & **[`Scripts/Mac/Xcode/`](../Scripts/Mac/Xcode/)** — Dedicated macOS build suites.
- **[`Scripts/Linux/RegisterFileExtension.sh`](../Scripts/Linux/RegisterFileExtension.sh)** / **[`Scripts/Windows/RegisterFileExtension.bat`](../Scripts/Windows/RegisterFileExtension.bat)** — OS file association registration utilities.

---

## 6. Tools & Build Utilities (`Tools/`)

| Tool | Location | What It Does | When It's Used |
| :--- | :--- | :--- | :--- |
| **TEHT** (TimeEngine Header Tool) | `Tools/TEHT/` | Scans engine and gameplay headers for reflection macros (`T_REGISTER_PROPERTY` / `TEReflection`) and generates reflection metadata boilerplate | Runs during Tier 2 of the Premake build pipeline, before Core and higher subsystems compile |

---

## 7. Standalone Engine Types & ThirdParty Vendor Isolation

Direct calls to third-party vendor APIs outside their wrapper layers and raw unmanaged memory allocations are prohibited:

| Subsystem / Type | Wrapper Layer / Convention | Class / Header |
| :--- | :--- | :--- |
| **Smart Pointers** | `TEScope<T>` (`CreateScope`), `TERef<T>` (`CreateRef`), `TEWeakRef<T>` | [`PreRequisites.h`](../Engine/Source/Runtime/Core/Include/PreRequisites.h) |
| **Engine String** | `TEString`, `TEStringView` (No raw `std::string` in engine APIs) | [`TEString.hpp`](../Engine/Source/Runtime/Core/Include/EngineTypes/TEString.hpp) |
| **Containers & Views** | `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEOption<T>`, `TESpan<T>`, `TEResult<T, E>` | [`GameplayUtils.hpp`](../Engine/Source/Framework/Gameplay/Include/GameplayUtils.hpp) |
| **Math & Vectors** | `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat` | [`MathUtils.hpp`](../Engine/Source/Runtime/Math/Include/MathUtils.hpp) |
| **UI Engine** | `TimeGUI` (Strict one-way abstraction: `TimeGUI` -> `UIEngine`/`UIAPI` -> Backends) | [`TimeGUI.hpp`](../Engine/Source/Runtime/UI/Include/TimeGUI.hpp) |
| **Windowing** | `IWindow` | [`IWindow.hpp`](../Engine/Source/Runtime/Window/Include/IWindow.hpp) |
| **Physics** | `PhysicsWorld` | [`PhysicsWorld.hpp`](../Engine/Source/Runtime/Physics/Include/PhysicsWorld.hpp) |

### ThirdParty Libraries (`ThirdParty/`, 15 Total)

| Library | Engine Wrapper / Backend Layer | Role |
| :--- | :--- | :--- |
| **ANGLE** | `Engine/Source/Runtime/RHI/` (OpenGLES backend) | OpenGL ES translation layer |
| **Customizable_Logger** | `Engine/Source/Runtime/Core/` (Logger) | Structured engine logging |
| **ForgeUI** | `Engine/Source/Runtime/UI/` (UI backend) | Isolated UI rendering backend |
| **GLAD** | `Engine/Source/Runtime/RHI/` (OpenGL backend) | OpenGL 4.5+ function loader |
| **GLFW** | `Engine/Source/Runtime/Window/` | OS window creation & input callbacks |
| **GLM** | `Engine/Source/Runtime/Math/` | Internal math backing for `TEVector`/`TEMatrix4`/`TEQuat` |
| **IMGUI** | `Engine/Source/Runtime/UI/` (ImGuiUIAPI backend) | Isolated immediate-mode UI backend |
| **md4c** | `Engine/Source/Framework/Application/` (MarkdownAssetEditor) | Markdown parser for `.md` assets |
| **miniaudio** | `Engine/Source/Runtime/Core/` (Audio) | Cross-platform audio playback & mixing |
| **OpenGL-Registry** | `Engine/Source/Runtime/RHI/` (OpenGL backend) | OpenGL specification headers |
| **Premake** | Root build system (`premake5.lua`) | Project generation & rule-checker scripts |
| **stb_image** | `Engine/Source/Framework/Asset/` (Texture loading) | PNG/JPG/TGA/BMP image decoding |
| **Velox** | `Engine/Source/Runtime/Physics/` & `Scene/` | XPBD physics & simulation utilities |
| **volk** | `Engine/Source/Runtime/RHI/` (Vulkan backend) | Dynamic Vulkan loader |
| **Vulkan** | `Engine/Source/Runtime/RHI/` (Vulkan backend) | Vulkan 1.3 SDK headers |

---

## 8. Further References

- **[llms.txt](../llms.txt)** / **[llms.md](../llms.md)** — Architectural reference files for AI coding assistants.
