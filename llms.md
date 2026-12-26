# TimeEngine — Technical Reference for LLMs

> Concise, code-verified single-file architectural reference. Index: [`llms.txt`](llms.txt). Human docs: [`Docs/index.md`](Docs/index.md).

## Identity & Status

- **Type:** Cross-platform C++20 Integrated Game Development Environment (IGDE), 2D primary / 3D secondary.
- **Implemented Today:** Core runtime (12 modules), Framework (5 modules), 39 Scene + 2 Network components, 7 collider components, Velox XPBD 2D physics, batched `Renderer2D`, `miniaudio` audio, `Networking` (UDP/Loopback transports, replication, prediction, multiplayer PIE), `VCS` (Git + local history), `Video` (OpenH264 MP4 + image sequence), `TimeGUI` (`ForgeUI` default / `ImGui`), TScript + C++20 hybrid workflow, 32 registered built-in Asset Editors, 4 Shipping plugins, 8 active Experimental plugins, `TimeEditor`, `AssetEditorHost`, and `TimeEngineCLI` (29 subcommands).
- **In Progress (Do Not Assume Callable Runtime APIs):** Full deterministic timeline rewind/scrubbing/state-branching runtime and full 3D physics/rendering. (`TScriptInterpreter::SnapshotVariables()` / `RestoreVariables(...)` exist for script snapshotting.)

## Non-Negotiable Coding Rules

| Rule | Requirement |
| :--- | :--- |
| **Namespace** | Global namespace only — NEVER prefix types with `TE::` or `TimeEngine::` (`TE_NS01`–`TE_NS04`). |
| **Memory** | Zero raw `new`/`delete`/`malloc`/`free`. Use `TEScope<T>` (`CreateScope`), `TERef<T>` (`CreateRef`), `TEWeakRef<T>`. |
| **Strings & I/O** | `TEString`, `TEStringView`, `TEFileSystem` (`ReadAllText`, `WriteAllText`, `ForEachLine`, `Exists`, `CreateDirectories`). |
| **Containers & Error Types** | `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEBitSet`, `TEOption<T>`, `TEResult<T, E>`, `TESpan<T>`, `TEPair<T1, T2>`. |
| **Math & Numerics** | `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat`, `int8`..`int64`, `uint8`..`uint64`, `float32`, `float64`, `TECast<To>(from)`. |
| **Logging** | Engine: `TE_CORE_INFO`, `TE_CORE_WARN`, `TE_CORE_ERROR`. Client/game: `TE_CLIENT_*`. |
| **Headers & Style** | `#pragma once`, all `#include` directives at file head, 4-space `.clang-format`, `PascalCase` types, `camelCase` vars (`m_` private), `TE_` macros. |
| **Vendor Isolation** | RHI backends live under `Engine/Source/Runtime/RHI/Source/Backends/`. UI is strictly one-way: `TimeGUI` -> `UIEngine`/`UIAPI` -> `ForgeUIAPI`/`ImGuiUIAPI`. Never leak `Velox`, `GLFW`, `miniaudio`, `openh264`, or graphics APIs. |
| **Docs & Media** | All docs live in `Docs/` (no in-tree `ARCHITECTURE.md`). All images/videos live in `Resources/` or `Plugins/<Tier>/<Plugin>/Resources/`. |

## Repository Layout

```text
TimeEngine/
├── Artifacts/                        # Centralized outputs (Bin/, Intermediate/ProjectFiles/, Generated/)
├── Docs/                             # Single-source-of-truth pure Markdown docs (VitePress srcDir)
├── Engine/Source/
│   ├── Runtime/                      # Core, Math, Network, Physics, RHI, Renderer2D, Scene, Scripting, Testing, UI, Video, Window
│   └── Framework/                    # Application, Asset, Gameplay, Input, VCS
├── Plugins/
│   ├── Shipping/                     # SpriteEditorPlugin, DialogueRunnerPlugin, Lighting2DPlugin, MCPPlugin
│   └── Experimental/                 # 8 active: Skeletal2D, IK, ParticleFX, RichText, PCG, GameplayTag, SoundSynthesizer, TextToAudio (+ 10 stubs omitted from docs)
├── Resources/                        # Assets/, Audio/, Branding/, Editor/, Fonts/, Media/ (Screenshots, EditorScreenshots, Recordings), Scripts/, StandardAssets/, Templates/
├── Scripts/                          # Windows/{MSVC,Clang,MinGW}/, Linux/{GCC,Clang}/, Mac/{Xcode,Makefiles}/, Premake/
├── ThirdParty/                       # 17 libraries (see wrapper table below)
├── TimeEditor/Source/                # TimeEditorApplication.cpp, Crash/, IPC/, CLI/, Tools/AssetEditorHost/
└── Tools/
    ├── TEHT/                         # TimeEngine Header Tool (Tier 2 reflection codegen)
    └── DocsSite/                     # VitePress config + verify-docs.mjs anti-rot verifier
```

## Verified Build, Test & Tooling Commands

All `Build`/`Rebuild` scripts accept `[Debug|Release|Dist] [--graphics-api=all|dx11|opengl|vulkan|opengles|metal] [--ui-backend=all|forgeui|imgui]`.

- **Setup Submodules:** `Scripts/Windows/SetupSubmodules.bat` · `bash Scripts/Mac/SetupSubmodules.sh` · `bash Scripts/Linux/SetupSubmodules.sh`
- **Build:**
  - Windows: `Scripts/Windows/MSVC/Build.bat` (also `Clang/`, `MinGW/`, plus `Rebuild.bat`, `BuildCommercialRelease.bat`)
  - macOS: `bash Scripts/Mac/Xcode/Build.sh` (also `Makefiles/`, plus `Rebuild.sh`, `BuildCommercialRelease.sh`)
  - Linux: `bash Scripts/Linux/GCC/Build.sh` (also `Clang/`, plus `Rebuild.sh`, `BuildCommercialRelease.sh`)
- **Tests:** `Scripts/Windows/RunTests.bat` · `Scripts/Windows/RunStressTests.bat` · `bash Scripts/Mac/RunTests.sh` · `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEditor --headless --test`
- **Rule Checker:** `ThirdParty/Premake/<OS>/premake5 check-rules` (also `check-memory-safety`, `check-vendor-leakage`, `check-ai-slop`, `check-copyright`, `check-rules-tests`, `--changed-only`)
- **CLI:** `Scripts/Windows/TimeEngineCLI.bat <command>` (`asset`, `api`, `tscript`, `scene`, `project`, `plugin`, `check`, `reflect`, `doctor`, `test`, `watch`, `sprite`)
- **Docs:** `cd Tools/DocsSite && npm run docs:verify && npm run docs:build`

## Key Header Map (Relative Repo Paths)

- **Smart Pointers & Engine Types:** `Engine/Source/Runtime/Core/Include/EngineTypes/SmartPointers.hpp`, `TEString.hpp`, `TEArray.hpp`, `TEMap.hpp`, `TESet.hpp`, `TEOption.hpp`, `TEResult.hpp`, `TESpan.hpp`, `TENumeric.hpp`
- **Filesystem, Log, Events, Plugins, Audio, CLI:** `Engine/Source/Runtime/Core/Include/Utils/TEFileSystem.hpp`, `Log.h`, `Events/Event.h`, `Plugin/PluginManager.hpp`, `Audio/AudioWorld.hpp`, `CLI/CLIRegistry.hpp`
- **Math:** `Engine/Source/Runtime/Math/Include/MathUtils.hpp`, `MathAPI.hpp`
- **RHI & Renderer2D:** `Engine/Source/Runtime/RHI/Include/RendererAPI.hpp`, `Shader.hpp`, `Texture.hpp`, `Framebuffer.hpp`, `TEColor.hpp`, `Engine/Source/Runtime/Renderer2D/Include/Renderer2D.hpp`, `PostProcessStack.hpp`
- **UI & Window:** `Engine/Source/Runtime/UI/Include/TimeGUI.hpp`, `UIEngine.hpp`, `UIAPI.hpp`, `Engine/Source/Runtime/Window/Include/IWindow.hpp`
- **Physics, Scene, Scripting, Network, Video, Testing:**
  - `Engine/Source/Runtime/Physics/Include/PhysicsWorld.hpp`
  - `Engine/Source/Runtime/Scene/Include/Scene.hpp`, `SceneSerializer.hpp`, `EntityManager.hpp`, `ComponentRegistry.hpp`
  - `Engine/Source/Runtime/Scripting/Include/TScriptInterpreter.hpp`, `TScriptHeaderGen.hpp`
  - `Engine/Source/Runtime/Network/Include/NetworkManager.hpp`, `NetworkObjectComponent.hpp`, `NetworkTransformComponent.hpp`, `BitStream.hpp`
  - `Engine/Source/Runtime/Video/Include/VideoRecorder.hpp`
  - `Engine/Source/Runtime/Testing/Include/HeadlessTestRunner.hpp`, `TestRegistry.hpp`, `ImageDiff.hpp`
- **Framework:** `Engine/Source/Framework/Asset/Include/AssetRegistry.hpp`, `AssetManager.hpp`, `Engine/Source/Framework/Gameplay/Include/GameplayUtils.hpp`, `Engine/Source/Framework/Input/Include/InputSystem.hpp`, `Engine/Source/Framework/VCS/Include/VCSManager.hpp`, `Engine/Source/Framework/Application/Include/AssetEditorRegistry.hpp`, `MCPToolRegistry.hpp`

## Serialization & MCP Automation

- **Unified Asset Format:** `.teasset` (Line-1 `<AssetType>: <Name>` or `// AssetType: TScript`), plus `.teproj` project manifests and `.teplugin` plugin descriptors.
- **MCP Server (`Plugins/Shipping/MCPPlugin/`):** `http://127.0.0.1:3000` (`GET /health`, `GET /sse`, `POST /message`).
  - Built-in tools (16): `get_engine_info`, `get_scene_hierarchy`, `create_entity`, `destroy_entity`, `create_sprite`, `create_directory`, `delete_file_or_directory`, `get_editor_modes`, `set_editor_mode`, `get_viewport_screenshot`, `send_editor_input`, `select_entity`, `set_entity_properties`, `add_component`, `delete_screenshot`, `open_asset_editor`.
  - Extensible via `MCPToolRegistry::RegisterTool(...)`.

## ThirdParty Wrapper Mapping (17 Libraries)

| Library | Wrapper Location | Role |
| :--- | :--- | :--- |
| `ANGLE` | `Engine/Source/Runtime/RHI/` | OpenGL ES translation layer |
| `Customizable_Logger` | `Engine/Source/Runtime/Core/` | Structured logging backend |
| `ForgeUI` | `Engine/Source/Runtime/UI/` | Default isolated UI backend |
| `GLAD` | `Engine/Source/Runtime/RHI/` | OpenGL 4.5+ loader |
| `GLFW` | `Engine/Source/Runtime/Window/` | Windowing and input callbacks |
| `GLM` | `Engine/Source/Runtime/Math/` | Internal backing for `GLMMathAPI` |
| `IMGUI` | `Engine/Source/Runtime/UI/` | Optional isolated UI backend |
| `md4c` | `Engine/Source/Runtime/UI/` & `Application` | Markdown rendering |
| `miniaudio` | `Engine/Source/Runtime/Core/` | Audio playback & spatial mixing |
| `minimp4` | `Engine/Source/Runtime/Video/` | MP4 container muxer |
| `OpenGL-Registry` | `Engine/Source/Runtime/RHI/` | OpenGL specification headers |
| `openh264` | `Engine/Source/Runtime/Video/` | H.264 video encoder |
| `Premake` | `Premake5.lua` | Project generation & rule checker |
| `stb_image` | `Engine/Source/Framework/Asset/` & `RHI` | Image decoding |
| `Velox` | `Engine/Source/Runtime/Physics/` | XPBD physics & collision |
| `volk` | `Engine/Source/Runtime/RHI/` | Dynamic Vulkan loader |
| `Vulkan` | `Engine/Source/Runtime/RHI/` | Vulkan 1.3 SDK headers |
