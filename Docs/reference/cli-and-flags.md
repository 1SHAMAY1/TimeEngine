# CLI Commands & Launch Flags

Verified directly against `TimeEditor/Source/TimeEditorApplication.cpp`, `Tools/AssetEditorHost/Main.cpp`, `Tools/TimeEngineCLI/Main.cpp`, `Engine/Source/Framework/Application/Source/Editor/ECS/UICaptureSystem.cpp`, and `Engine/Source/Runtime/Core/Include/CLI/`.

## `TimeEditor` Launch Flags

### Project, Scene & Execution Mode

| Flag | Description |
| :--- | :--- |
| `--project <path.teproj>` | Open a specific `.teproj` project (skips Project Hub). |
| `--scene <path.teasset>` | Open a specific Scene `.teasset` on startup. |
| `--play`, `--pie` | Auto-start Play-in-Editor after loading the scene. |
| `--game` / `--server` / `--standalone` | Launch in standalone game, server, or standalone mode. |
| `--new-instance` | Bypass the single-instance IPC guard and launch an extra window. |
| `--exec <command>` | Execute a console command after startup. |
| `--register` | Register OS `.teproj` file association and exit. |

### Display, Rendering & UI

| Flag | Description |
| :--- | :--- |
| `--api <backend>` | Override RHI backend: `opengl`, `opengles`, `vulkan`, `dx11`, `metal`. |
| `--res <WxH>` | Override initial window resolution (e.g., `1920x1080`). |
| `--fullscreen` / `--windowed` | Force initial window display mode. |
| `--vsync <off\|on\|half>` | Override VSync mode (`off`, `on`, `half`, or `0`, `1`, `2`; live monitor-Hz locked). |
| `--adapter <index>` | Select GPU adapter index. |
| `--no-splash` | Skip the startup splash screen. |
| `--nosound` | Disable audio device initialization. |
| `--gpu-validation` | Enable GPU validation layers. |
| `--d3ddebug` / `--vkvalidation` | Enable Direct3D debug layer or Vulkan validation layers. |

### Headless, Capture & Recording

| Flag | Description |
| :--- | :--- |
| `--headless` | Run with a hidden window for offscreen rendering, tests, or captures. |
| `--nullrhi` | Disable rendering hardware interface (skip window/swapchain and exit). |
| `--quit-after <N>` | Exit cleanly after rendering `N` frames. |
| `--capture-ui <path.png>` | Save a UI screenshot PNG to `<path>` (auto-enables headless mode). |
| `--capture-frames <N>` | Warmup frames to wait before capturing (default: `4`; use `60+` past splash). |
| `--capture-list` | Dump all Pure-ECS synthesized UI capture targets and sub-states, then exit `0`. |
| `--capture-target <id>[+<id2>...]` | Prepare a single or stacked (`+`) UI target before capture (e.g., `"mode/TilemapPainter+modal/save"`; auto-enables headless mode). |
| `--capture-targets <glob1,glob2,...>` | Batch-capture targets matching `*`/`?` globs into `--capture-dir` (plus `capture_manifest.json`). |
| `--capture-all` | Capture every synthesized target (works in both `TimeEditor` and `AssetEditorHost`). |
| `--capture-dir <dir>` | Output directory for `--capture-targets` and `--capture-all`. |
| `--capture-region <mode>` | Crop region: `full`, `active-window`, `active-modal`, or `viewport`. |
| `--capture-input-audit` | Run non-destructive hover input-leak assertions on modals/floating windows (exit `1` on failure). |
| `--record <path.mp4>` | Record frames via `VideoRecorder`. |
| `--record-fps <N>` | Target frame rate for `--record` (default: `60`). |
| `--record-region <mode>` | Recording region: `full` or `viewport` (default: `full`). |
| `--record-backend <mode>` | Recording backend: `auto`, `mp4`, or `images` (default: `auto`). |

### Diagnostics, Config & Network Simulation

| Flag | Description |
| :--- | :--- |
| `--log <path>` | Write engine logs to `<path>`. |
| `--log-level <level>` | Set log level (`trace`, `debug`, `info`, `warn`, `error`). |
| `--verbose` | Enable verbose logging. |
| `--crash-dir <dir>` | Override crash dump output directory. |
| `--config <path.ini>` | Override engine `.ini` config file. |
| `--listen` / `--connect <addr>` / `--port <N>` | Multiplayer listen-server or client connection (default port `7777`). |
| `--simping <ms>` / `--simjitter <ms>` / `--simloss <%>` | Simulated network latency, jitter, and packet loss. |

## `AssetEditorHost` Launch Flags

| Flag | Description |
| :--- | :--- |
| `--asset <path.teasset>` | Open a specific `.teasset` file directly. |
| `--editor <TypeName>` | Launch a blank tab for a registered asset editor (e.g., `Sprite`, `DataAsset`, `TScript`). |
| `--capture-all` | Headlessly open and screenshot every registered asset editor (plus Graph tabs for dual-view editors), then exit. |
| `--capture-dir <dir>` | Output directory for `--capture-all` (default: `Artifacts/EditorScreenshots`). |

## `TimeEngineCLI` Subcommands

Invoke via `Scripts/Windows/TimeEngineCLI.bat` on Windows or the `TimeEngineCLI` binary under `Artifacts/Bin/`. Global flags: `--quiet` / `-q`, `--verbose` / `-v`, `--no-color`, `--help` / `-h`.

| Group | Command | Purpose |
| :--- | :--- | :--- |
| **`asset`** | `asset validate <path> [--json]` | Validate asset integrity and references. |
| | `asset repair <path>` | Repair corrupted script or metadata. |
| | `asset list <dir> [--ext .e] [--json]` | List files under a directory. |
| | `asset refs <path> [--reverse] [--json]` | Find forward or reverse asset references. |
| | `asset clean-orphans <dir> [--dry-run] [--json]` | Report unreferenced assets. |
| | `asset import <src> --dest <path>` | Copy/import an asset into a project. |
| | `asset reimport <path>` | Validate and refresh asset metadata. |
| | `asset export <path> --format <fmt>` | Export asset summary/copy. |
| **`api`** | `api list [--scope tscript\|cpp\|reflection\|asset\|all] [--filter <q>] [--json]` | List reflected API symbols. |
| | `api inspect <TypeName> [--json]` | Inspect reflected type properties. |
| **`tscript`** | `tscript check <file_or_dir> [--json]` | Lex and parse TScript `.teasset` files headlessly. |
| | `tscript run <file>` | Validate and execute a script headlessly. |
| | `tscript gen-bindings` | Regenerate bindings via `TEHT`. |
| **`scene`** | `scene list <dir> [--json]` | List Scene `.teasset` files. |
| | `scene validate <path> [--json]` | Validate Scene `.teasset` structure. |
| | `scene inspect <path> [--json]` | Inspect Scene `.teasset` summary. |
| **`project`** | `project info <dir> [--json]` | Summarize project files, scenes, and scripts. |
| | `project create <name> --template <t> [--out <dir>]` | Scaffold a new project from a template. |
| **`plugin`** | `plugin list [--json]` | List discovered `.teplugin` manifests. |
| | `plugin validate <path>` | Validate a `.teplugin` manifest. |
| | `plugin enable <name>` / `plugin disable <name>` | Enable or disable a plugin. |
| | `plugin create <name>` | Scaffold a new plugin directory. |
| **`check`** | `check <rules\|memory\|vendor>` | Run Premake architecture safety checks. |
| **`reflect`** | `reflect generate` | Run `TEHT` reflection codegen. |
| **`doctor`** | `doctor [--json]` | Verify engine root, templates, scripts, and `TEHT`. |
| **`test`** | `test [--suite <name>] [--filter <q>] [--json]` | Run filtered headless unit/integration tests. |
| **`watch`** | `watch <dir>` | Validate TScript `.teasset` files under a directory. |
| **`sprite`** | `sprite list-templates` | List built-in procedural TScript sprite templates. |
| | `sprite run-tscript --in <file> --out <png> [--sheet] [--cols N] [--rows N] [--var k=v]` | Render a TScript sprite or spritesheet to PNG. |
| | `sprite export-template --id <name> --out <png> [--sheet] [--var k=v]` | Export a built-in sprite template to PNG. |
