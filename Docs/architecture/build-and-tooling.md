# Build System, TEHT & Tooling

TimeEngine uses **Premake5** (`Premake5.lua`) with a tiered parallel compilation pipeline, a custom header reflection tool (**`TEHT`**), an automated code-rule checker (`Scripts/Premake/Rules.lua`), and a 7-target cross-platform CI matrix (`.github/workflows/ci.yml`).

## Tiered Compilation Pipeline

```mermaid
flowchart TD
    T1["Tier 1: ThirdParty Libraries\n(Customizable_Logger, GLFW, Velox, ForgeUI, miniaudio, openh264, minimp4)"]
    T2["Tier 2: TEHT & Core\n(Tools/TEHT -> Reflection Codegen -> TECore, TEMath)"]
    T3["Tier 3: Abstract Interfaces\n(TERHI, IWindow, TimeGUI/TimeHUD, IPlugin)"]
    T4["Tier 4: Concrete Backends & Runtime\n(OpenGL, DX11, Vulkan, OpenGLES, Metal, Renderer2D, Physics, Scene, Scripting, Network, Video, Testing)"]
    T5["Tier 5: Framework, Apps & Plugins\n(Application, Asset, Gameplay, Input, VCS, TimeEditor, AssetEditorHost, TimeEngineCLI, Plugins)"]

    T1 --> T2 --> T3 --> T4 --> T5
```

`Premake5.lua` defines:
- Workspace location: `Artifacts/Intermediate/ProjectFiles/<action>/`
- C++ dialect: `C++20` (`x64` architecture on non-macOS targets)
- Configurations: `Debug`, `Release`, `Dist`
- Options: `--graphics-api` (`all`, `dx11`, `opengl`, `vulkan`, `opengles`, `metal`)
- Startup project: `TimeEditor`

Platform scripts (`Scripts/Windows/{MSVC,Clang,MinGW}/Build.bat`, `Scripts/Linux/{GCC,Clang}/Build.sh`, `Scripts/Mac/{Xcode,Makefiles}/Build.sh`) automate:
1. Incremental CMake builds for `Customizable_Logger` and `GLFW` tracked with per-config cache stamps so switching between `Debug` and `Release` rebuilds dependencies automatically.
2. Stamp- and Git-aware Premake5 regeneration (only re-runs when flags, `Premake5.lua`, `Scripts/Premake/`, or added/removed/renamed source files change).
3. Incremental architecture and safety checks (`premake5 --changed-only check-rules`), setting `TE_RULES_CHECKED=1` so the `Engine` prebuild step does not re-run them.
4. Thermal-safe parallel compilation (`cores / 2`, clamped to `[1, 4]` jobs across all 7 compiler `Build`, `Rebuild`, and `BuildCommercialRelease` scripts) into `Artifacts/Bin/<Config>-<Platform>-<Arch>-<Toolset>/`.

## TimeEngine Header Tool (`TEHT`)

Located at `Tools/TEHT/`, **`TEHT`** is built in Tier 2 before Core and higher modules compile:
- Scans `Engine/Source/Runtime` and `Engine/Source/Framework` headers (`Engine/premake5.lua`) as well as every shipping and experimental plugin (`Plugins/premake5.lua`).
- Extracts `TE_CLASS()`, `TE_STRUCT()`, `TE_ENUM()`, `TE_PROPERTY(...)`, `TE_FUNCTION(...)`, and reflection metadata into per-module `Artifacts/Generated/Reflection/<Module>.gen.cpp` manifests (emitting `TEProperty::MakeNative(...)` with shared per-type `TEPropertyStringCodec<T>::ToStringAt` / `FromStringAt` codecs and deferring `TypeId` interning to `RegisterType`/`RegisterStruct` under a single lock).
- Maintains incremental per-module caches at `Artifacts/Intermediate/TEHT/<Module>.teht_cache` (e.g. `Engine.teht_cache`, `GameplayTagPlugin.teht_cache`).
- Emits per-module `TEHT_UnregisterModule_<Module>()` functions so dynamic plugin unloading cleans up only its own reflected types.

## Automated Rule Checker (`Scripts/Premake/Rules.lua`)

Premake loads four modular rule scripts from `Scripts/Premake/Rules/`:

| Module | Premake Action | Enforces |
| :--- | :--- | :--- |
| `EngineTypesAndMemorySafetyRule.lua` | `check-memory-safety` | Bans raw `new`/`delete`, raw `std::` containers/streams, `<filesystem>`, and `TE::` / `TimeEngine::` namespace qualifiers. |
| `VendorLeakageRule.lua` | `check-vendor-leakage` | Blocks direct vendor headers (`Velox`, `GLFW`, `ForgeUI`, graphics APIs) outside isolated wrapper/backend folders. |
| `AISlopRule.lua` | `check-ai-slop` | Flags boilerplate LLM comments and unfinished placeholder markers. |
| `CopyrightDetectorRule.lua` | `check-copyright` | Checks for unauthorized competitor references and copyright notices. |

Self-test fixtures live in `Engine/Source/Runtime/Testing/Fixtures/RuleChecker/Pass/` and `Fail/`. Run `premake5 check-rules-tests` to verify the rule checker itself.

## Continuous Integration (`.github/workflows/ci.yml`)

CI runs in three stages:
1. **`static-checks`** (Ubuntu): Runs `.github/scripts/commit_guidelines.py` (advisory warning) and `premake5 check-rules` (required gate).
2. **`build-matrix`** (7 targets, skipped for docs-only PRs):
   - Linux (GCC), Linux (Clang)
   - Windows (MSVC), Windows (ClangCL), Windows (MinGW)
   - macOS (Apple Clang), macOS (Xcode)
   Exports `TE_RULES_CHECKED=1` after `static-checks` succeeds so per-target builds skip duplicate rule checks. Each target builds `TEHT`, runs reflection generation, builds the workspace, and executes headless engine tests (`--headless --test`).
3. **`build-gate`**: Final merge status gate requiring `static-checks` and `build-matrix` success.

Release packaging (`.github/workflows/release.yml`) caches/installs Premake5 and ANGLE on Windows, runs `premake5 --file=Premake5.lua check-rules` upfront, and passes `TE_RULES_CHECKED: "1"` into the build. Documentation validation and GitHub Pages deployment run separately in `.github/workflows/docs.yml` using `Tools/DocsSite/scripts/verify-docs.mjs` and VitePress.
