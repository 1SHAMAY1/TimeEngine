<p align="center">
  <img width="120" height="120" alt="TimeEngine Logo" src="Resources/Branding/TimeEngineIcon.png" />
</p>

<h1 align="center">TimeEngine</h1>

<p align="center">
  <strong>An Integrated Game Development Environment (IGDE) — unifying a C++20 runtime, 32 built-in asset editors, scripting, and profiling in one native workspace.</strong>
</p>

<p align="center">
  <a href="https://1shamay1.github.io/TimeEngine/"><img src="https://img.shields.io/badge/Docs-GitHub%20Pages-0969da.svg" alt="Documentation"></a>
  <img src="https://img.shields.io/badge/Language-C%2B%2B20-blue.svg" alt="C++20">
  <img src="https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg" alt="Windows | Linux | macOS">
  <img src="https://img.shields.io/badge/Graphics-OpenGL%20%7C%20Vulkan%20%7C%20Metal%20%7C%20DX11%20%7C%20GLES-orange.svg" alt="Graphics Backends">
  <img src="https://img.shields.io/badge/License-MIT-green.svg" alt="License MIT">
</p>

---

## Overview

**TimeEngine** is a cross-platform **Integrated Game Development Environment (IGDE)** built in C++20 for 2D game development and deterministic simulation research.

Traditional game development forces constant context-switching between separate art suites, external IDEs, asset pipelines, profiling tools, and engine runtimes. TimeEngine brings scene editing, procedural sprite authoring, materials, UI canvases, audio buses, TScript/C++ hybrid development, and profiling into a single native workspace.

> [!NOTE]
> **Development Status:** Core 2D runtime, ECS (39 scene components), Velox XPBD physics, batched `Renderer2D`, audio, UI (`ForgeUI` default / `ImGui`), TScript/C++ hybrid tooling, 32 built-in asset editors, `TimeEngineCLI`, and 4 Shipping plugins are implemented today. Full deterministic time manipulation (runtime snapshot rewind and state branching) and 3D rendering remain active architectural goals under development.

---

## Editor Showcase

| Splash Screen & Plugin Bootstrapper | Project Launcher Hub |
| :---: | :---: |
| <img src="Resources/Media/Screenshots/Editor_SplashScreen.png" alt="Splash Screen and Plugin Bootstrapper" width="100%" /> | <img src="Resources/Media/Screenshots/Editor_ProjectLauncher.png" alt="Project Launcher Hub" width="100%" /> |
| **Viewport & 2D Scene Editor** | **Dual-View Asset Editor (Graph View)** |
| <img src="Resources/Media/Screenshots/Editor_Viewport_Scene.png" alt="Viewport and 2D Scene Editor" width="100%" /> | <img src="Resources/Media/EditorScreenshots/OpenGL/Graph/AnimationStateMachine_Graph.png" alt="Animation State Machine Dual-View Graph Editor" width="100%" /> |

### Sample Showcases

Showcase scenes live under `Resources/Assets/Scenes/` as `.teasset` files, with screenshots and 10s recordings under [`Resources/Media/`](Resources/Media/). See the full gallery and video players on the [Showcase page](https://1shamay1.github.io/TimeEngine/getting-started/showcase).

| 2D Physics Arena (Velox XPBD) | 2D Platformer Playground | Basic 2D Lighting |
| :---: | :---: | :---: |
| <img src="Resources/Media/Screenshots/Showcase_2D_Physics.png" alt="Showcase 2D Physics" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_Platformer.png" alt="Showcase 2D Platformer" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_BasicLighting.png" alt="Showcase 2D Basic Lighting" width="100%" /> |
| [Watch Recording](Resources/Media/Recordings/Showcase_2D_Physics.mp4) | [Watch Recording](Resources/Media/Recordings/Showcase_2D_Platformer.mp4) | [Watch Recording](Resources/Media/Recordings/Showcase_2D_BasicLighting.mp4) |
| **2D Lighting & Post-Process** | **Spatial Audio** | **UI & HUD Overlay** |
| <img src="Resources/Media/Screenshots/Showcase_2D_Lighting_PostProcess.png" alt="Showcase 2D Lighting and Post-Process" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_SpatialAudio.png" alt="Showcase 2D Spatial Audio" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_UI_HUD.png" alt="Showcase 2D UI and HUD" width="100%" /> |
| [Watch Recording](Resources/Media/Recordings/Showcase_2D_Lighting_PostProcess.mp4) | [Watch Recording](Resources/Media/Recordings/Showcase_2D_SpatialAudio.mp4) | [Watch Recording](Resources/Media/Recordings/Showcase_2D_UI_HUD.mp4) |

---

## Getting Started

### 1. Clone & Initialize Submodules

```bash
git clone --recursive https://github.com/1SHAMAY1/TimeEngine.git
cd TimeEngine
```

- **Windows:** `Scripts\Windows\SetupSubmodules.bat`
- **macOS:** `bash Scripts/Mac/SetupSubmodules.sh`
- **Linux:** `bash Scripts/Linux/SetupSubmodules.sh` *(auto-detects missing apt packages on Debian/Ubuntu)*

### 2. Build

Every platform script incrementally configures dependencies, runs Premake5 only when needed, performs the architecture rule check, and compiles into `Artifacts/Bin/`. All `Build` and `Rebuild` scripts accept `[Debug|Release|Dist] [--graphics-api=<api>] [--ui-backend=<backend>]`:

| Platform & Toolset | Incremental Build | Clean Rebuild | Distribution Build |
| :--- | :--- | :--- | :--- |
| **Windows (MSVC)** | `Scripts\Windows\MSVC\Build.bat` | `Scripts\Windows\MSVC\Rebuild.bat` | `Scripts\Windows\MSVC\BuildCommercialRelease.bat` |
| **Windows (Clang-cl)** | `Scripts\Windows\Clang\Build.bat` | `Scripts\Windows\Clang\Rebuild.bat` | `Scripts\Windows\Clang\BuildCommercialRelease.bat` |
| **Windows (MinGW)** | `Scripts\Windows\MinGW\Build.bat` | `Scripts\Windows\MinGW\Rebuild.bat` | `Scripts\Windows\MinGW\BuildCommercialRelease.bat` |
| **macOS (Xcode)** | `bash Scripts/Mac/Xcode/Build.sh` | `bash Scripts/Mac/Xcode/Rebuild.sh` | `bash Scripts/Mac/Xcode/BuildCommercialRelease.sh` |
| **macOS (Makefiles)** | `bash Scripts/Mac/Makefiles/Build.sh` | `bash Scripts/Mac/Makefiles/Rebuild.sh` | `bash Scripts/Mac/Makefiles/BuildCommercialRelease.sh` |
| **Linux (GCC)** | `bash Scripts/Linux/GCC/Build.sh` | `bash Scripts/Linux/GCC/Rebuild.sh` | `bash Scripts/Linux/GCC/BuildCommercialRelease.sh` |
| **Linux (Clang)** | `bash Scripts/Linux/Clang/Build.sh` | `bash Scripts/Linux/Clang/Rebuild.sh` | `bash Scripts/Linux/Clang/BuildCommercialRelease.sh` |

Generated IDE workspaces live under `Artifacts/Intermediate/ProjectFiles/` (`vs2022/TimeEngine.sln`, `xcode4/TimeEngine.xcworkspace`, `gmake2/`). Set **`TimeEditor`** as the startup target.

### 3. Test & Verify

- **Windows:** `Scripts\Windows\RunTests.bat` · `Scripts\Windows\RunStressTests.bat` · `Scripts\Windows\TimeEngineCLI.bat doctor`
- **macOS:** `bash Scripts/Mac/RunTests.sh`
- **Linux:** `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEditor --headless --test`
- **Rule Checker:** `ThirdParty/Premake/<OS>/premake5 check-rules`

See [Installation & Building](Docs/getting-started/installation.md) for Linux package lists, backend flags, and maintenance scripts.

---

## Performance Benchmarks

Measured via the headless stress suite (`--headless --stress-test`), using standalone engine types (`TEArray`, `TEString`, `TEMap`, `TESet`, `TEBitSet`):

| Benchmark Subsystem | Workload / Scale | Execution Time | Throughput |
| :--- | :--- | :--- | :--- |
| **Pure ECS Iteration & Queries** | Archetype query & mutate 100,000 entities | **2.04 ms** | **48,947,626 ops/s** |
| **ECS Direct Entity Spawning** | Spawn 100,000 entities with Pos & Vel | **969.18 ms** | **103,180 ops/s** |
| **ECS Entity Allocation Stress** | Batch spawn 200,000 entities + transforms | **3,651.00 ms** | **54,780 ops/s** |
| **ECS Archetype Churn Stability** | Continuous spawn & destroy (50k iterations) | **933.44 ms** | **53,566 ops/s** |
| **ECS Entity Destruction** | Destroy 100,000 entities | **432.62 ms** | **231,152 ops/s** |
| **Event System Dispatch** | 1,000,000 dispatched keyboard/app events | **35.67 ms** | **28,033,506 ops/s** |
| **Transform Hierarchy Mutations** | 200,000 transform node updates | **93.96 ms** | **2,128,516 ops/s** |
| **Physics 2D Dynamic Collisions (Velox)** | Step 1,000 dense dynamic bodies (60 ticks) | **1,109.61 ms** | **54 ticks/s (18.5 ms/tick)** |
| **Physics 2D Settled Sleep Islands** | Step 1,000 settled bodies (60 ticks) | **1,222.75 ms** | **49 ticks/s (20.3 ms/tick)** |
| **Drag & Drop Pipeline** | 50,000 window drop event dispatches | **177.61 ms** | **281,512 ops/s** |
| **Binary Path Serialization** | 10,000 batch encode/decode (50 paths/batch) | **1,701.40 ms** | **5,877 ops/s** |

---

## Documentation

Browse the searchable documentation site at **[https://1shamay1.github.io/TimeEngine/](https://1shamay1.github.io/TimeEngine/)** or directly in [`Docs/`](Docs/index.md):

- **Getting Started:** [Installation](Docs/getting-started/installation.md) · [First Project](Docs/getting-started/first-project.md) · [Showcase](Docs/getting-started/showcase.md)
- **User Manual:** [Editor Workspace](Docs/manual/editor-workspace.md) · [Scenes & ECS](Docs/manual/scenes-and-ecs.md) · [Assets & `.teasset`](Docs/manual/assets-and-teasset.md) · [TScript](Docs/manual/scripting/tscript.md) · [C++ & Hybrid](Docs/manual/scripting/cpp-and-hybrid.md) · [CLI & Testing](Docs/manual/cli-and-automation.md)
- **Reference:** [Components (39 Scene + 2 Network)](Docs/reference/components/index.md) · [Asset Editors (32 Registered)](Docs/reference/asset-editors/index.md) · [CLI & Flags](Docs/reference/cli-and-flags.md) · [Build Options](Docs/reference/build-options.md)
- **Plugins:** [4 Shipping & 8 Active Experimental Plugins](Docs/plugins/index.md)
- **Architecture:** [System Overview (12 Runtime, 5 Framework, 17 ThirdParty)](Docs/architecture/index.md) · [Build & TEHT](Docs/architecture/build-and-tooling.md) · [Coding Standards](Docs/architecture/coding-standards.md) · [Extending TimeEngine](Docs/architecture/extending.md)
- **AI & Contributors:** [`llms.txt`](llms.txt) · [`llms.md`](llms.md) · [`.github/CONTRIBUTING.md`](.github/CONTRIBUTING.md)

---

## Community & License

- [GitHub Discussions](https://github.com/1SHAMAY1/TimeEngine/discussions) — Questions, showcases, RFCs, and engine architecture discussions.
- [Code of Conduct](.github/CODE_OF_CONDUCT.md) — Contributor Covenant v2.1 standards.
- Licensed under the [MIT License](LICENSE).
