# Coding Standards & Engine Rules

TimeEngine enforces strict standalone C++20 rules validated automatically by `premake5 check-rules` (defined in `Scripts/Premake/Rules.lua`).

## 1. Standalone Engine Types (Global Namespace)

All engine types live in the **global namespace**. Never prefix types with `TE::` or `TimeEngine::` (`TE_NS01`–`TE_NS04`), and avoid raw `std::` containers, strings, smart pointers, file streams, or `<filesystem>` outside foundational headers.

| Concept | Engine Type / Utility | Header |
| :--- | :--- | :--- |
| **Smart Pointers** | `TEScope<T>` (`CreateScope`), `TERef<T>` (`CreateRef`), `TEWeakRef<T>` | `Engine/Source/Runtime/Core/Include/EngineTypes/SmartPointers.hpp` |
| **Strings** | `TEString`, `TEStringView` | `Engine/Source/Runtime/Core/Include/EngineTypes/TEString.hpp` |
| **Containers** | `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEBitSet` | `Engine/Source/Runtime/Core/Include/EngineTypes/` |
| **Optional / Result / View** | `TEOption<T>`, `TEResult<T, E>`, `TESpan<T>` | `Engine/Source/Runtime/Core/Include/EngineTypes/` |
| **Filesystem I/O** | `TEFileSystem` (`ReadAllText`, `WriteAllText`, `ForEachLine`, `Exists`, `CreateDirectories`) | `Engine/Source/Runtime/Core/Include/Utils/TEFileSystem.hpp` |
| **Exact Numerics & Casts** | `int8`..`int64`, `uint8`..`uint64`, `float32`, `float64`, `TECast<To>(from)` | `Engine/Source/Runtime/Core/Include/EngineTypes/TENumeric.hpp` |
| **Math Types** | `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat` | `Engine/Source/Runtime/Math/Include/MathUtils.hpp` |
| **Logging (Engine / Client)** | `TE_CORE_INFO` / `TE_CORE_WARN` / `TE_CORE_ERROR` · `TE_CLIENT_*` | `Engine/Source/Runtime/Core/Include/Log.h` |

## 2. Memory Ownership Rules

- **Zero raw owning pointers:** Never call `new`, `delete`, `malloc`, or `free` in engine or plugin code.
- Use `CreateScope<T>(...)` / `TEScope<T>` for exclusive ownership.
- Use `CreateRef<T>(...)` / `TERef<T>` for shared ownership.
- Use `TEWeakRef<T>` for non-owning observer links to break reference cycles.

## 3. Strict Vendor Isolation

- **Graphics APIs:** OpenGL, DirectX 11, Vulkan, OpenGL ES, and Metal headers live exclusively inside `Engine/Source/Runtime/RHI/Source/Backends/` (and matching backend headers under `Engine/Source/Runtime/RHI/Include/Renderer/`).
- **UI Backends (Strict One-Way Flow):** `TimeGUI` / `TimeHUD` -> `ForgeUI` RHI backends (`Engine/Source/Runtime/UI/Source/ForgeUI/`). Client and editor code must never include `ForgeUI` headers; conversely, UI backend code inside `Source/ForgeUI/` must never call or include `TimeGUI`.
- **Physics, Windowing & Audio:** Never leak `Velox`, `GLFW`, or `miniaudio` types into gameplay, scene, or editor layers — go through `PhysicsWorld`, `IWindow`, and `AudioEngine` / `AudioWorld`.

## 4. Header & Formatting Conventions

- Start every header with `#pragma once`.
- Place **all `#include` directives at the very top of the file**, immediately after `#pragma once`. Never interleave includes between classes or at the bottom.
- **Naming:** `PascalCase` classes/structs, `camelCase` variables (`m_` prefix for private members), `SCREAMING_SNAKE_CASE` macros prefixed with `TE_`.
- **Formatting:** `.clang-format` enforced with 4-space indentation. Run `clang-format -i <files>` before submitting PRs from forks.

## 5. Commit Message Format

Enforced in CI by `.github/scripts/commit_guidelines.py`:
- Format: `<Tag>: <Imperative description>`
- Maximum length: **49 characters** (strictly under 50).
- Approved tags: `Core`, `Renderer`, `Platform`, `Window`, `Utils`, `ECS`, `GameFrameWork`, `Input`, `Threading`, `Time`, `Asset`, `Collision`, `Events`, `Physics`, `Plugin`, `Project`, `Scene`, `Editor`, `Docs`, `CI/CD`, `Vendor`, `AI Agents`, `Automation`, `MAC`, `Linux`, `Windows`, `Release`, `Build`.
