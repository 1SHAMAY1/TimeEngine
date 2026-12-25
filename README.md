<p align="center">
  <img width="120" height="120" alt="TimeEngine Logo" src="https://github.com/user-attachments/assets/97592994-22ae-4371-8024-3b3c35344666" />
</p>

<h1 align="center">TimeEngine</h1>

<p align="center">
  <strong>An Integrated Game Development Environment (IGDE) — eliminating multi-app workflow bloat by unifying engine runtime, asset design, code IDE, and profiling into one performant workspace.</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Architecture-IGDE-purple.svg" alt="Integrated Game Development Environment">
  <img src="https://img.shields.io/badge/Language-C%2B%2B20-blue.svg" alt="C++20">
  <img src="https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg" alt="Windows | Linux | macOS">
  <img src="https://img.shields.io/badge/Graphics-OpenGL%20%7C%20Vulkan%20%7C%20Metal%20%7C%20DirectX%2011%20%7C%20OpenGL%20ES-orange.svg" alt="Graphics">
  <img src="https://img.shields.io/badge/License-MIT-green.svg" alt="License MIT">
</p>

---

## 📌 Overview

**TimeEngine** is a cross-platform **Integrated Game Development Environment (IGDE)** designed for 2D game development and deterministic simulation research.

### 💡 The IGDE Vision
Traditional game development forces creators to constantly context-switch between fragmented external software — digital art suites (Photoshop, Inkscape), external code IDEs, particle editors, and separate engine runtimes. 

**TimeEngine aims to eliminate this multi-app overhead** by building an all-in-one, high-performance in-editor ecosystem where designers and programmers can author code, craft procedural 2D assets, profile memory/frame timings, and execute game logic inside a single native workspace.

> [!NOTE]  
> **Development Status:** The full IGDE multi-app replacement vision (in-engine vector/raster art creation) and deterministic time manipulation (snapshot rewind & time dilation) are core architectural goals currently under active development.

---

## 🖼️ Editor Showcase

| Splash Screen & Plugin Bootstrapper | Project Launcher & Hub |
| :---: | :---: |
| <img src="Resources/Media/Screenshots/Editor_SplashScreen.png" alt="Splash Screen and Plugin Bootstrapper" width="100%" /> | <img src="Resources/Media/Screenshots/Editor_ProjectLauncher.png" alt="Project Launcher Hub" width="100%" /> |
| **Viewport & 2D Scene Editor** | **Performance & Profiler Dashboard** |
| <img src="Resources/Media/Screenshots/Editor_Viewport_Scene.png" alt="Viewport and 2D Scene Editor" width="100%" /> | <img src="https://github.com/user-attachments/assets/27e7108a-7ee5-4650-9cb2-da97b523afef" alt="Performance Profiler Dashboard" width="100%" /> |

### Sample Showcases

All showcase scenes live under `Resources/Assets/Scenes/` (and plugin `Resources/Scenes/`) as `.teasset` files, with captures stored in [`Resources/Media/`](Resources/Media/).

| 2D Physics Arena (Velox XPBD) | 2D Platformer Playground | Basic 2D Lighting |
| :---: | :---: | :---: |
| <img src="Resources/Media/Screenshots/Showcase_2D_Physics.png" alt="Showcase 2D Physics" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_Platformer.png" alt="Showcase 2D Platformer" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_BasicLighting.png" alt="Showcase 2D Basic Lighting" width="100%" /> |
| [Watch 10s Video](Resources/Media/Recordings/Showcase_2D_Physics.mp4) | | |
| **2D Lighting & Post-Process** | **Spatial Audio** | **UI & HUD Overlay** |
| <img src="Resources/Media/Screenshots/Showcase_2D_Lighting_PostProcess.png" alt="Showcase 2D Lighting and Post-Process" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_SpatialAudio.png" alt="Showcase 2D Spatial Audio" width="100%" /> | <img src="Resources/Media/Screenshots/Showcase_2D_UI_HUD.png" alt="Showcase 2D UI and HUD" width="100%" /> |
| **Procedural Content Generation (PCG)** | | |
| <img src="Resources/Media/Screenshots/Showcase_PCG_2D.png" alt="Showcase PCG 2D" width="100%" /> | | |

---

## 🚀 Getting Started

### Prerequisites
* **C++20 Compliant Compiler**:
  * **Windows**: MSVC (Visual Studio 2022 v143+), MinGW-w64 (GCC 13+), or LLVM Clang-cl (17+)
  * **macOS**: Apple Clang / Xcode 15+ (macOS 13+)
  * **Linux (Native or WSL2)**: GCC 11+ or Clang 14+
* **Build Tools & Libraries (Linux)**:
  * Compilers & Build Tools: `build-essential gcc g++ clang cmake make ninja-build git git-lfs pkg-config gdb mold`
  * Windowing & Graphics: `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxxf86vm-dev xorg-dev libgl1-mesa-dev libglu1-mesa-dev libvulkan-dev vulkan-tools`
  * Audio & Desktop Utilities: `libasound2-dev libpulse-dev zenity`
  *(Note: Running `Scripts/Linux/SetupSubmodules.sh` will automatically detect and install missing Linux packages on Debian/Ubuntu).*

---

### Setup & Building from Source

1. **Clone the repository**:
   ```bash
   git clone --recursive https://github.com/1SHAMAY1/TimeEngine.git
   cd TimeEngine
   ```

2. **Initialize Submodules & Tools**:
   * **Windows**:
     ```cmd
     Scripts\Windows\SetupSubmodules.bat
     ```
   * **macOS**:
     ```bash
     bash Scripts/Mac/SetupSubmodules.sh
     ```
   * **Linux**:
     ```bash
     bash Scripts/Linux/SetupSubmodules.sh
     ```

3. **Generate Workspace & Project Files**:
   * **Windows (Visual Studio 2022 / MSVC)**:
     ```cmd
     Scripts\Windows\MSVC\GenerateProjectFiles.bat
     ```
     *Generated Solution Location:* `Artifacts\Intermediate\ProjectFiles\vs2022\TimeEngine.sln`
   * **Windows (MinGW / GCC)**:
     ```cmd
     Scripts\Windows\MinGW\GenerateProjectFiles.bat
     ```
     *Generated Makefiles Location:* `Artifacts\Intermediate\ProjectFiles\mingw\`
   * **Windows (LLVM Clang-cl)**:
     ```cmd
     Scripts\Windows\Clang\GenerateProjectFiles.bat
     ```
     *Generated Solution Location:* `Artifacts\Intermediate\ProjectFiles\clangcl\TimeEngine.sln`
   * **macOS (Xcode)**:
     ```bash
     bash Scripts/Mac/Xcode/GenerateProjectFiles.sh
     ```
     *Generated Xcode Workspace:* `Artifacts/Intermediate/ProjectFiles/xcode/TimeEngine.xcworkspace`
   * **macOS (Makefiles / Apple Clang)**:
     ```bash
     bash Scripts/Mac/Makefiles/GenerateProjectFiles.sh
     ```
     *Generated Makefiles Location:* `Artifacts/Intermediate/ProjectFiles/gmake-mac/`
   * **Linux (GCC)**:
     ```bash
     bash Scripts/Linux/GCC/GenerateProjectFiles.sh
     ```
     *Generated Makefiles Location:* `Artifacts/Intermediate/ProjectFiles/gmake-linux/`
   * **Linux (Clang)**:
     ```bash
     bash Scripts/Linux/Clang/GenerateProjectFiles.sh
     ```
     *Generated Makefiles Location:* `Artifacts/Intermediate/ProjectFiles/gmake-clang/`

4. **Opening the Solution in your IDE**:
   * **Visual Studio 2022 (Windows)**:
     * Open `Artifacts\Intermediate\ProjectFiles\vs2022\TimeEngine.sln` (or `clangcl\TimeEngine.sln`).
     * Set **`TimeEditor`** as the Startup Project.
     * Select configuration (`Debug` or `Release`) and platform (`x64`), then press **F5** to build and launch with debugging.
   * **Xcode (macOS)**:
     * Open `Artifacts/Intermediate/ProjectFiles/xcode/TimeEngine.xcworkspace`.
     * Select the **`TimeEditor`** scheme and click **Run**.
   * **VS Code / CLion / Terminal**:
     * Open the root `TimeEngine` folder. Makefiles and projects are anchored cleanly inside `Artifacts/Intermediate/ProjectFiles/`.

5. **Building via Command Line & Project Scripts**:
   * **Windows (MSVC)**:
     * Debug: `Scripts\Windows\MSVC\BuildDebug.bat`
     * Commercial Release: `Scripts\Windows\MSVC\BuildCommercialRelease.bat`
   * **Windows (MinGW)**:
     * Debug: `Scripts\Windows\MinGW\BuildDebug.bat`
     * Commercial Release: `Scripts\Windows\MinGW\BuildCommercialRelease.bat`
   * **Windows (Clang)**:
     * Debug: `Scripts\Windows\Clang\BuildDebug.bat`
     * Commercial Release: `Scripts\Windows\Clang\BuildCommercialRelease.bat`
   * **macOS (Xcode)**:
     * Debug: `bash Scripts/Mac/Xcode/BuildDebug.sh`
     * Commercial Release: `bash Scripts/Mac/Xcode/BuildCommercialRelease.sh`
   * **macOS (Makefiles)**:
     * Debug: `bash Scripts/Mac/Makefiles/BuildDebug.sh`
     * Commercial Release: `bash Scripts/Mac/Makefiles/BuildCommercialRelease.sh`
   * **Linux (GCC)**:
     * Debug: `bash Scripts/Linux/GCC/BuildDebug.sh`
     * Commercial Release: `bash Scripts/Linux/GCC/BuildCommercialRelease.sh`
   * **Linux (Clang)**:
     * Debug: `bash Scripts/Linux/Clang/BuildDebug.sh`
     * Commercial Release: `bash Scripts/Linux/Clang/BuildCommercialRelease.sh`
   * **Linux (Headless Automated Test Suite)**:
     * Run Tests: `bash Scripts/Linux/RunTests.sh`

   *All compiled binaries (`.exe`, `.dll`, `.pdb`) are output to `Artifacts/Bin/$(Config)-$(Platform)-$(Arch)-$(Toolset)/`.*

6. **Clean & Maintenance Scripts**:
   * **Windows Clean**: `Scripts\Windows\CleanProjectFiles.bat`
   * **macOS Clean**: `bash Scripts/Mac/Xcode/CleanProjectFiles.sh` or `bash Scripts/Mac/Makefiles/CleanProjectFiles.sh`
   * **Linux Clean**: `bash Scripts/Linux/CleanProjectFiles.sh`
   * **OS File Associations (`.teproj` / `.teasset`)**:
     * Windows: `Scripts\Windows\RegisterFileExtension.bat`
     * macOS: `bash Scripts/Mac/Xcode/RegisterFileExtension.sh`
     * Linux: `bash Scripts/Linux/RegisterFileExtension.sh`

---

## ⚡ Performance Benchmarks & Stress Testing

TimeEngine is architected for zero unnecessary allocations, high data locality, 100% standalone engine types (`TEArray`, `TEString`, `TEMap`, `TESet`, `TEBitSet`), and native multithreaded scalability. The test harness runs automated headless stress suites and hardware benchmarks (`--stress-test`):

| Benchmark Subsystem | Workload / Scale | Execution Time | Throughput |
| :--- | :--- | :--- | :--- |
| **Pure ECS Iteration & Queries** | Archetype query & mutate 100,000 entities | **2.04 ms** | **48,947,626 ops/s** |
| **ECS Direct Entity Spawning** | Spawn 100,000 entities with Pos & Vel | **969.18 ms** | **103,180 ops/s** |
| **ECS Entity Allocation Stress** | Batch spawn 200,000 entities + transforms | **3,651.00 ms** | **54,780 ops/s** |
| **ECS Archetype Churn Stability** | Continuous spawn & immediate destroy (50k iterations) | **933.44 ms** | **53,566 ops/s** |
| **ECS Entity Destruction** | Destroy 100,000 entities | **432.62 ms** | **231,152 ops/s** |
| **Event System Dispatch** | 1,000,000 dispatched keyboard/app events | **35.67 ms** | **28,033,506 ops/s** |
| **Transform Hierarchy Mutations** | 200,000 transform node position updates | **93.96 ms** | **2,128,516 ops/s** |
| **Physics 2D Dynamic Collisions (Velox)** | Step 1,000 dense dynamic bodies (60 ticks) | **1,109.61 ms** | **54 ticks/s (18.5 ms/tick)** |
| **Physics 2D Settled Sleep Islands** | Step 1,000 settled bodies (60 ticks) | **1,222.75 ms** | **49 ticks/s (20.3 ms/tick)** |
| **Drag & Drop Pipeline** | 50,000 window drop event dispatches | **177.61 ms** | **281,512 ops/s** |
| **Binary Path Serialization** | 10,000 batch encode/decode (50 paths/batch) | **1,701.40 ms** | **5,877 ops/s** |

---

## 💬 Community & Discussions

* 💬 **[GitHub Discussions](https://github.com/1SHAMAY1/TimeEngine/discussions)** — Join our community to ask questions, share game showcases, pitch RFCs, and discuss engine architecture.
* 🤝 **[.github/CODE_OF_CONDUCT.md](.github/CODE_OF_CONDUCT.md)** — Our pledge and standards for a welcoming, inclusive community.

---

## 📚 Documentation & Developer Guides

* 📖 **[Docs/UserGuide.md](Docs/UserGuide.md)** — Designer & Programmer User Guides for all 22 core Asset Editors, 23 Plugins (`Shipping/` & `Experimental/`), and TimeEditor workflows.
* 🏛️ **[Docs/ARCHITECTURE.md](Docs/ARCHITECTURE.md)** — Core subsystems, ECS components, rendering backends, vendor wrappers, and MCP automation specs.
* 🤖 **[llms.txt](llms.txt)** / **[llms.md](llms.md)** — LLM architecture summary, coding rules, vendor wrapping guidelines, and MCP server tools.
* 🤝 **[.github/CONTRIBUTING.md](.github/CONTRIBUTING.md)** — Guidelines for code style, submodules, and PR submissions.

---

## 📄 License

This project is licensed under the [MIT License](LICENSE).
