# Installation & Building

TimeEngine builds natively on **Windows**, **macOS**, and **Linux** using Premake5 and C++20. Platform build scripts automatically configure ThirdParty dependencies (`Customizable_Logger`, `GLFW`), run Premake5 only when structural or flag changes occur, run the incremental architecture rule check, and invoke the native compiler.

## Prerequisites

| Platform | Compiler & Toolchain | Notes |
| :--- | :--- | :--- |
| **Windows** | Visual Studio 2022+ (MSVC v143/v145), LLVM `clang-cl` 17+, or MinGW-w64 (GCC 13+) | CMake and Git on `PATH`; `vswhere.exe` auto-detects Visual Studio installations. |
| **macOS** | Xcode 15+ / Apple Clang (macOS 13+) | Xcode Command Line Tools and CMake installed. |
| **Linux** | GCC 11+ or Clang 14+ (native or WSL2) | `Scripts/Linux/SetupSubmodules.sh` checks and installs missing packages on Debian/Ubuntu. |

### Linux System Packages (Debian / Ubuntu)

```bash
sudo apt update && sudo apt install -y \
  build-essential gcc g++ clang cmake make ninja-build git git-lfs pkg-config gdb mold \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxxf86vm-dev xorg-dev \
  libgl1-mesa-dev libglu1-mesa-dev libvulkan-dev vulkan-tools \
  libasound2-dev libpulse-dev zenity
```

## 1. Clone and Initialize Submodules

```bash
git clone --recursive https://github.com/1SHAMAY1/TimeEngine.git
cd TimeEngine
```

Run the platform setup script to update submodules and download Premake5 (plus ANGLE on Windows):

| Platform | Setup Command |
| :--- | :--- |
| **Windows** | `Scripts\Windows\SetupSubmodules.bat` |
| **macOS** | `bash Scripts/Mac/SetupSubmodules.sh` |
| **Linux** | `bash Scripts/Linux/SetupSubmodules.sh` |

## 2. Build the Engine and Editor

Every toolset provides an incremental `Build` script, a full `Rebuild` script, and a distribution `BuildCommercialRelease` script. All `Build` and `Rebuild` scripts accept optional arguments in any order:

```text
[Debug | Release | Dist] [--graphics-api=<api>] [--ui-backend=<backend>]
```

- **Configurations:** `Debug` (default), `Release`, `Dist`
- **`--graphics-api`:** `all` (default), `dx11`, `opengl`, `vulkan`, `opengles`, `metal`
- **`--ui-backend`:** `all` (default), `forgeui`, `imgui`

### Platform Build Commands

| Platform & Toolset | Incremental Build (Default: Debug) | Full Clean Rebuild | Distribution Build |
| :--- | :--- | :--- | :--- |
| **Windows (MSVC)** | `Scripts\Windows\MSVC\Build.bat` | `Scripts\Windows\MSVC\Rebuild.bat` | `Scripts\Windows\MSVC\BuildCommercialRelease.bat` |
| **Windows (Clang-cl)** | `Scripts\Windows\Clang\Build.bat` | `Scripts\Windows\Clang\Rebuild.bat` | `Scripts\Windows\Clang\BuildCommercialRelease.bat` |
| **Windows (MinGW)** | `Scripts\Windows\MinGW\Build.bat` | `Scripts\Windows\MinGW\Rebuild.bat` | `Scripts\Windows\MinGW\BuildCommercialRelease.bat` |
| **macOS (Xcode)** | `bash Scripts/Mac/Xcode/Build.sh` | `bash Scripts/Mac/Xcode/Rebuild.sh` | `bash Scripts/Mac/Xcode/BuildCommercialRelease.sh` |
| **macOS (Makefiles)** | `bash Scripts/Mac/Makefiles/Build.sh` | `bash Scripts/Mac/Makefiles/Rebuild.sh` | `bash Scripts/Mac/Makefiles/BuildCommercialRelease.sh` |
| **Linux (GCC)** | `bash Scripts/Linux/GCC/Build.sh` | `bash Scripts/Linux/GCC/Rebuild.sh` | `bash Scripts/Linux/GCC/BuildCommercialRelease.sh` |
| **Linux (Clang)** | `bash Scripts/Linux/Clang/Build.sh` | `bash Scripts/Linux/Clang/Rebuild.sh` | `bash Scripts/Linux/Clang/BuildCommercialRelease.sh` |

#### Examples

```powershell
# Windows MSVC Release build targeting OpenGL and ForgeUI only
.\Scripts\Windows\MSVC\Build.bat Release --graphics-api=opengl --ui-backend=forgeui

# Windows MSVC Debug build (all backends)
.\Scripts\Windows\MSVC\Build.bat
```

```bash
# Linux GCC Debug build with Vulkan only
bash Scripts/Linux/GCC/Build.sh Debug --graphics-api=vulkan

# macOS Xcode Release build with Metal only
bash Scripts/Mac/Xcode/Build.sh Release --graphics-api=metal
```

## 3. Opening Generated IDE Workspaces

Running `Build` generates project files under `Artifacts/Intermediate/ProjectFiles/`:

| IDE / Toolset | Generated Workspace Location | Startup Target |
| :--- | :--- | :--- |
| **Visual Studio 2022 (MSVC / Clang-cl)** | `Artifacts/Intermediate/ProjectFiles/vs2022/TimeEngine.sln` | `TimeEditor` |
| **Xcode (macOS)** | `Artifacts/Intermediate/ProjectFiles/xcode4/TimeEngine.xcworkspace` | `TimeEditor` |
| **Makefiles (Linux / macOS / MinGW)** | `Artifacts/Intermediate/ProjectFiles/gmake2/` | `TimeEditor` |

Compiled binaries (`.exe`, `.dll`, `.pdb`, `.so`, `.dylib`) are written to `Artifacts/Bin/<Config>-<Platform>-<Arch>-<Toolset>/`.

## 4. Maintenance & Verification Scripts

| Task | Windows | macOS | Linux |
| :--- | :--- | :--- | :--- |
| **Run Unit & Integration Tests** | `Scripts\Windows\RunTests.bat` | `bash Scripts/Mac/RunTests.sh` | `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEditor --headless --test` |
| **Run Stress Benchmarks** | `Scripts\Windows\RunStressTests.bat` | — | `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEditor --headless --stress-test` |
| **Clean Project Files** | `Scripts\Windows\CleanProjectFiles.bat` | `bash Scripts/Mac/Xcode/CleanProjectFiles.sh` | `bash Scripts/Linux/CleanProjectFiles.sh` |
| **Register `.teproj` / `.teasset`** | `Scripts\Windows\RegisterFileExtension.bat` | `bash Scripts/Mac/Xcode/RegisterFileExtension.sh` | `bash Scripts/Linux/RegisterFileExtension.sh` |
| **Rule Checker (All Files)** | `ThirdParty\Premake\Windows\premake5.exe check-rules` | `ThirdParty/Premake/Mac/premake5 check-rules` | `ThirdParty/Premake/Linux/premake5 check-rules` |

::: tip Next Step
Once `TimeEditor` builds cleanly, continue to [Your First Project](/getting-started/first-project) to launch the Project Hub and run a scene.
:::
