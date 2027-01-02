# CLI, Headless Workflows & Testing

TimeEngine ships three native command-line workflows: **`TimeEngineCLI`** for project/asset/script tooling, **`TimeEditor` headless mode** for offscreen screenshots and MP4 capture, and the **Headless Test & Stress Suite** for automated regression testing.

## TimeEngineCLI

`TimeEngineCLI` (`Tools/TimeEngineCLI/Main.cpp`) provides non-interactive inspection, validation, scaffolding, and asset pipelines. On Windows, invoke it via `Scripts/Windows/TimeEngineCLI.bat` (or call `TimeEngineCLI` directly from `Artifacts/Bin/` on any platform).

### Common Workflows

```powershell
# Verify engine root, templates, scripts, and TEHT health
.\Scripts\Windows\TimeEngineCLI.bat doctor

# Create a new project from a starter template
.\Scripts\Windows\TimeEngineCLI.bat project create MyGame --template SampleShowcase --out ./MyGame

# Validate asset integrity and references (JSON output for CI)
.\Scripts\Windows\TimeEngineCLI.bat asset validate Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset --json

# Check forward and reverse asset dependencies
.\Scripts\Windows\TimeEngineCLI.bat asset refs Samples/SampleShowcase/TScript/Assets/Textures --reverse

# Find unreferenced orphan assets without deleting them
.\Scripts\Windows\TimeEngineCLI.bat asset clean-orphans Samples/SampleShowcase/TScript/Assets --dry-run

# Lex and parse TScript (.teasset) files headlessly
.\Scripts\Windows\TimeEngineCLI.bat tscript check Samples/SampleShowcase/TScript/Assets/Scripting

# Inspect reflected C++ / TScript types and properties
.\Scripts\Windows\TimeEngineCLI.bat api list --scope all --filter Sprite
.\Scripts\Windows\TimeEngineCLI.bat api inspect SpriteComponent --json

# Render a procedural sprite TScript directly to PNG or spritesheet
.\Scripts\Windows\TimeEngineCLI.bat sprite run-tscript --in my_sprite.teasset --out out.png
```

All commands accept global flags (`--quiet`/`-q`, `--verbose`/`-v`, `--no-color`, `--help`/`-h`) and most support `--json` for CI pipelines. See [CLI Commands & Launch Flags](/reference/cli-and-flags) for the complete command table.

## Headless Rendering, Screenshots & MP4 Capture

`TimeEditor` supports hidden-window offscreen execution (`--headless`) backed by `Engine/Source/Runtime/Video/` (`OpenH264MP4Backend` and `ImageSequenceBackend`):

### Record a Gameplay MP4

```powershell
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe `
  --headless --play `
  --project Samples/SampleShowcase/TScript/SampleShowcase.teproj `
  --scene Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset `
  --record Saved/Recordings/physics_demo.mp4 `
  --record-region viewport `
  --record-fps 30 --quit-after 310
```

### Capture a UI Screenshot

```powershell
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe `
  --headless --no-splash `
  --project Samples/SampleShowcase/TScript/SampleShowcase.teproj `
  --scene Samples/SampleShowcase/TScript/Assets/Scenes/MainScene.teasset `
  --capture-ui Saved/editor_capture.png `
  --capture-frames 60 --quit-after 65
```

Pass `--capture-region viewport` to crop strictly to the main viewport, and `--vsync off|on|half` to override VSync timing. Both `--capture-ui` and `--capture-target` enable headless mode automatically.

### Null RHI Smoke Check

Pass `-nullrhi` to initialize core subsystems without creating an OS window or GPU swapchain and exit cleanly:

```powershell
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe -nullrhi
```

## Automated Testing & Benchmarks

TimeEngine's testing subsystem (`Engine/Source/Runtime/Testing/`) registers unit tests, integration tests, image-diff checks, and high-entity stress benchmarks via `TestRegistry` and `HeadlessTestRunner`.

| Suite | Windows | macOS | Linux |
| :--- | :--- | :--- | :--- |
| **Unit & Integration Tests** | `Scripts\Windows\RunTests.bat` | `bash Scripts/Mac/RunTests.sh` | `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEditor --headless --test` |
| **Stress & Hardware Benchmarks** | `Scripts\Windows\RunStressTests.bat` | — | `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEditor --headless --stress-test` |
| **Filtered CLI Tests** | `Scripts\Windows\TimeEngineCLI.bat test --suite ECS --json` | — | `./Artifacts/Bin/Debug-linux-x86_64-gmake2/TimeEditor/TimeEngineCLI test --suite ECS --json` |

On Windows, `RunTests.bat` and `RunStressTests.bat` automatically pick the newest built `TimeEditor.exe` by timestamp (preferring Debug over Release across toolset folders such as `v145` and `vs2022`).

### Code Quality & Architecture Rule Checks

Run the Premake Rule Checker across the whole codebase or only Git-changed files (`--changed-only`):

```powershell
# Full scan (Memory/Types Safety, AI Slop, Copyright, Vendor Isolation)
.\ThirdParty\Premake\Windows\premake5.exe check-rules

# Fast incremental scan of modified files
.\ThirdParty\Premake\Windows\premake5.exe --changed-only check-rules

# Run the Rule Checker self-test suite against Pass/Fail fixtures
.\ThirdParty\Premake\Windows\premake5.exe check-rules-tests
```

### Profiling CLI (`profile`)

`ProfileCLICommand` is registered in `CLIRegistry` and works in both `TimeEngineCLI` and the Editor's **Console & Terminal -> Terminal Shell**:

```powershell
# Record a continuous session to Saved/Profiling/
profile start --name my_capture --format all
profile mark "WaveStart"
profile status --json
profile stop

# Retroactively dump the last N frames from the 300-frame ring buffer
profile dump --frames 120 --format all
profile clear
```
