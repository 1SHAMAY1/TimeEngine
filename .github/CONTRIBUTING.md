# Contributing to TimeEngine

Thank you for contributing to TimeEngine. **TimeEngine is maintained by a single developer**, so clear, focused PRs are genuinely welcome and make reviews fast. Before opening a Pull Request, please skim the conventions below and browse the [Coding Standards](https://timeengineorg.github.io/TimeEngine/architecture/coding-standards) and [Extending TimeEngine](https://timeengineorg.github.io/TimeEngine/architecture/extending) guides.

---

## Code of Conduct & Community

- By participating, you agree to abide by our [Code of Conduct](CODE_OF_CONDUCT.md) (Contributor Covenant v2.1). Report unacceptable behavior to **shankharajdatta2004@gmail.com** or repository maintainers.
- Join [GitHub Discussions](https://github.com/TimeEngineOrg/TimeEngine/discussions) for questions, RFCs, and architectural proposals before implementing major changes.

---

## Development Setup

### 1. Clone & Initialize Submodules

```bash
git clone --recursive https://github.com/TimeEngineOrg/TimeEngine.git
cd TimeEngine
```

- **Windows:** `Scripts\Windows\SetupSubmodules.bat`
- **macOS:** `bash Scripts/Mac/SetupSubmodules.sh`
- **Linux:** `bash Scripts/Linux/SetupSubmodules.sh` *(checks and installs missing packages on Debian/Ubuntu)*

### 2. Build the Engine & Editor

All `Build` and `Rebuild` scripts automatically configure dependencies, invoke Premake5 when needed, run the incremental rule check (`premake5 --changed-only check-rules`), and compile. Optional flags: `[Debug|Release|Dist] [--graphics-api=<api>] [--ui-backend=<backend>]`.

| Platform & Toolset | Build Command | Rebuild Command |
| :--- | :--- | :--- |
| **Windows (MSVC)** | `Scripts\Windows\MSVC\Build.bat` | `Scripts\Windows\MSVC\Rebuild.bat` |
| **Windows (Clang-cl)** | `Scripts\Windows\Clang\Build.bat` | `Scripts\Windows\Clang\Rebuild.bat` |
| **Windows (MinGW)** | `Scripts\Windows\MinGW\Build.bat` | `Scripts\Windows\MinGW\Rebuild.bat` |
| **macOS (Xcode)** | `bash Scripts/Mac/Xcode/Build.sh` | `bash Scripts/Mac/Xcode/Rebuild.sh` |
| **macOS (Makefiles)** | `bash Scripts/Mac/Makefiles/Build.sh` | `bash Scripts/Mac/Makefiles/Rebuild.sh` |
| **Linux (GCC)** | `bash Scripts/Linux/GCC/Build.sh` | `bash Scripts/Linux/GCC/Rebuild.sh` |
| **Linux (Clang)** | `bash Scripts/Linux/Clang/Build.sh` | `bash Scripts/Linux/Clang/Rebuild.sh` |

See [`Docs/getting-started/installation.md`](../Docs/getting-started/installation.md) for Linux package lists and IDE workspace paths.

---

## Commit & Pull Request Guidelines

CI runs an automated **Commit Guidelines Validator** (`.github/scripts/commit_guidelines.py`) on every push and PR.

### 1. Commit Header Format

```text
<Tag>: <Brief Imperative Description>
```

- **Maximum length:** 49 characters (strictly less than 50).
- **Style:** Imperative mood (e.g., `Editor: Fix texture inspector crash`).
- **No generic headers:** Messages such as `fix`, `update`, `test`, `wip`, or `changes` fail CI.

### 2. Approved Canonical Tags

`Core`, `Renderer`, `Platform`, `Window`, `Utils`, `ECS`, `GameFrameWork`, `Input`, `Threading`, `Time`, `Asset`, `Collision`, `Events`, `Physics`, `Plugin`, `Project`, `Scene`, `Editor`, `Docs`, `CI/CD`, `Vendor`, `AI Agents`, `Automation`, `MAC`, `Linux`, `Windows`, `Release`, `Build`

### 3. Pull Request Template & Policy

Fill out the relevant sections of [`.github/PULL_REQUEST_TEMPLATE.md`](PULL_REQUEST_TEMPLATE.md).

- **Small & Focused PRs:** One bug fix or feature per PR keeps reviews fast for a solo maintainer. Use **Draft PRs** for work in progress.
- **Avoid Duplicate Work:** Leaving a quick comment on an issue before starting is appreciated (no formal claim gate required).
- **Major Changes First:** For large features or architectural changes not covered by an open issue, start a thread in [GitHub Discussions](https://github.com/TimeEngineOrg/TimeEngine/discussions) first so you don't spend time on something that conflicts with the roadmap.
- **Review Pace:** There is no strict PR cap or cooldown — just remember reviews are handled by one person. Opening several small, clean PRs is fine, though waiting for feedback when possible helps keep turnaround quick.
- **Commit Formatting Help:** If CI flags a minor commit-header format issue on a fork PR, don't stress — maintainers can squash-merge with the formatted title.

### 4. AI-Assisted Contributions

AI assistants are welcome, subject to strict quality ownership:
- You are 100% responsible for every submitted line. Never submit code you have not inspected and verified locally.
- Zero hallucinated APIs, zero raw owning pointers (`new`/`delete`), and zero raw `std::` containers where engine types exist.
- Compile and pass tests locally via platform build/test scripts before opening a PR.

---

## Code Style & Architecture Rules

Run `clang-format -i <modified_files>` before submitting PRs from forks (4-space indent, `.clang-format` enforced). Always put `#pragma once` and all `#include` directives at the very top of every file.

### Standalone Engine Types (Global Namespace)

Never prefix types with `TE::` or `TimeEngine::` (`TE_NS01`–`TE_NS04`). All engine types reside in the global namespace:

- **Smart Pointers:** `TEScope<T>` / `CreateScope<T>(...)`, `TERef<T>` / `CreateRef<T>(...)`, `TEWeakRef<T>` (`Engine/Source/Runtime/Core/Include/EngineTypes/SmartPointers.hpp`). Zero `new`/`delete`.
- **Strings:** `TEString`, `TEStringView` (`Engine/Source/Runtime/Core/Include/EngineTypes/TEString.hpp`).
- **Containers & Error Types:** `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEOption<T>`, `TESpan<T>`, `TEResult<T, E>` (`Engine/Source/Runtime/Core/Include/EngineTypes/`).
- **Filesystem:** `TEFileSystem` (`ReadAllText`, `WriteAllText`, `ForEachLine`, `Exists`, `CreateDirectories`) (`Engine/Source/Runtime/Core/Include/Utils/TEFileSystem.hpp`).
- **Math:** `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat` (`Engine/Source/Runtime/Math/Include/MathUtils.hpp`).

### Strict Vendor Isolation

- **UI:** One-way architecture: `TimeGUI` / `TimeHUD` -> `ForgeUI` RHI backends inside `Engine/Source/Runtime/UI/Source/ForgeUI/`. Never include vendor UI headers outside UI backends, and never include `TimeGUI` inside `Source/ForgeUI/` backends.
- **Physics, Windowing, Audio & RHI:** Never leak `Velox`, `GLFW`, `miniaudio`, or graphics API headers outside their wrapper/backend modules.

### Extending Components, Plugins, Assets & Docs

- **Components:** Place under `Engine/Source/Runtime/Scene/Include/` and annotate with `TE_CLASS()` / `TE_PROPERTY(...)`.
- **Plugins:** Author `<PluginName>.teplugin` under `Plugins/Experimental/<PluginName>/` (or scaffold with `TimeEngineCLI plugin create <Name>`).
- **Documentation:** All docs live under `Docs/` (single source of truth; do not create in-tree `ARCHITECTURE.md` files). All images/videos live in `Resources/` or `Plugins/<Tier>/<Plugin>/Resources/` and are referenced directly. Validate changes in `Tools/DocsSite/` with `npm run docs:verify` and `npm run docs:build`.

Full details: [`Docs/architecture/coding-standards.md`](../Docs/architecture/coding-standards.md) and [`Docs/architecture/extending.md`](../Docs/architecture/extending.md).
