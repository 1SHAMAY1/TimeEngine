# TimeEngine — AI Agent Guidelines & Project Skills

Welcome to **TimeEngine**! This document provides operational guidelines, architecture references, and directory mappings for AI coding assistants working in this repository.

---

## 1. Core Architecture & Identity

* **Engine Type**: Custom C++ game engine and Integrated Game Development Environment (2D primary, 3D secondary).
* **Core Differentiator**: Deterministic simulation with **Time Manipulation** (rewind, slow-motion, state-branching).
* **Language & Standard**: Modern C++ (C++Latest / C++20).
* **Graphics Backends**: OpenGL 4.5+ DSA, Vulkan 1.3, DirectX 11, OpenGL ES 3.0, Metal (built-in `RHI` layer; see [`Docs/architecture/index.md`](Docs/architecture/index.md)).
* **Architecture Pattern**: Entity-Component System (ECS) with batched 2D/3D renderers.
* **UI Abstraction**: Non-vendor `TimeGUI` & `TimeHUD` wrappers over native `ForgeUI`. Vendor headers (`ForgeUI`) are strictly forbidden in client headers and only allowed in isolated UI backend implementations (`Engine/Source/Runtime/UI/Source/ForgeUI/` and `TimeGUI.cpp`).

---

## 2. Non-Negotiable Coding Rules

All AI agents must strictly comply with the engine's development priorities (defined in [`.agents/rules/priority.md`](.agents/rules/priority.md) and [`.agentsrules`](.agentsrules)):

1. **100% Standalone Engine Types**:
   * Never use raw `std::` containers or utilities (`std::string`, `std::vector`, `std::unordered_map`, `std::unique_ptr`, `std::shared_ptr`, `std::optional`, `std::filesystem`).
   * Exclusively use engine types:
     * Strings: `TEString`, `TEStringView`
     * Containers: `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEOption<T>`, `TESpan<T>`, `TEResult<T, E>`, `TEPair<T1, T2>`, `TEFixedArray<T, N>`
     * Memory: `TEScope<T>` (`CreateScope<T>`), `TERef<T>` (`CreateRef<T>`), `TEWeakRef<T>`
     * File I/O: `TEFileSystem` (`ReadAllText`, `WriteAllText`, `ForEachLine`, `Exists`)
     * Numerics & Casts: `uint8`..`uint64`, `int8`..`int64`, `float32`, `float64`, `TECast<To>(from)`
     * Math: `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `TEQuat`
2. **Zero Raw Owning Pointers**:
   * Never use `new` or `delete`. Always use smart pointer factories (`CreateScope`, `CreateRef`).
3. **Strict Vendor Isolation**:
   * Graphics APIs (OpenGL, Vulkan, DirectX 11, Metal) must remain strictly encapsulated inside `Engine/Source/Runtime/RHI/Source/<Backend>/`.
   * UI vendor libraries (`ForgeUI`) must NEVER be included in `TimeGUI` / `TimeHUD` public headers or engine code; dependencies flow strictly one-way (`TimeGUI` / `TimeHUD` -> `ForgeUI` RHI backends).
4. **Header Cleanliness**:
   * All headers must have `#pragma once`.
   * All `#include` directives must appear at the very head of the file. Never place includes between class declarations or at the bottom.
5. **No Unsolicited Modifications to Premake/Build Scripts or `ThirdParty/`**:
   * Do not touch `Premake5.lua`, Premake rule scripts, or build batch scripts without explicit instruction.
   * Do not clone skills into `ThirdParty/` or add them as git submodules.

---

## 3. Agent Workflow & Git Rules

1. **Think First & Maintain a Task Transcript**:
   * **Think Before Coding**: Never jump straight into writing or editing code. Analyze the problem, inspect relevant files/architecture, and plan the approach first.
   * **Maintain a Live Task Transcript**: For any task, create and maintain a structured task transcript/checklist using checkboxes (`[ ]` pending, `[/]` in progress, `[x]` done) to track TODOs, halts/blockers, decisions, and progress.
2. **Temporary Script & Scratch Cleanup**:
   * **Remove Temporary Scripts on Completion**: Delete any temporary or scratch scripts created during a task once the task is complete.
   * **Never Commit Temporary Scripts**: Never stage or commit temporary/scratch scripts to Git.
3. **Git Workflow (Local Commits & Atomic Pushes)**:
   * **Commit Every Edit Locally**: Make a local `git commit` after every edit/task so changes are easy to roll back.
   * **Never Push Autonomously**: Do not run `git push` unless explicitly instructed by the user.
   * **Organize Atomic Commits Before Pushing**: When asked to push, organize the local commits into clean, logical, atomic commits before pushing.

---

## 4. Project-Specific Skills (`.agents/skills/`)

These skills are located in [`.agents/skills/`](.agents/skills) and are **automatically discovered and auto-enabled** for this workspace via progressive disclosure:

| Skill | Path | Description / Trigger |
|---|---|---|
| **`engine-rule-checker`** | [`.agents/skills/engine-rule-checker/SKILL.md`](.agents/skills/engine-rule-checker/SKILL.md) | Enforces code quality, STL ban, memory safety, and vendor isolation using the engine's Premake rule checker (`premake5 check-rules`). |
| **`shader-pipeline`** | [`.agents/skills/shader-pipeline/SKILL.md`](.agents/skills/shader-pipeline/SKILL.md) | Procedures for authoring, cross-compiling, and validating shaders (GLSL, HLSL, SPIR-V, DXIL) across RHI backends. |
| **`rhi-backend-validator`** | [`.agents/skills/rhi-backend-validator/SKILL.md`](.agents/skills/rhi-backend-validator/SKILL.md) | Guidelines for developing, refactoring, and verifying RHI backends while preventing vendor library leakage. |
| **`ecs-subsystem-dev`** | [`.agents/skills/ecs-subsystem-dev/SKILL.md`](.agents/skills/ecs-subsystem-dev/SKILL.md) | Building ECS components, systems, and scene serialization while maintaining deterministic state for time manipulation. |
| **`profiler-and-diagnostics`** | [`.agents/skills/profiler-and-diagnostics/SKILL.md`](.agents/skills/profiler-and-diagnostics/SKILL.md) | Investigating performance bottlenecks, CPU/GPU frame budgets, memory allocation spikes, RenderDoc frame captures, and test execution. |

---

## 5. Standard Verification Commands

Always run verification via official repository tools and scripts:

### A. Run Code Quality & Memory Safety Checks
```powershell
.\ThirdParty\Premake\Windows\premake5.exe check-rules
.\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
.\ThirdParty\Premake\Windows\premake5.exe check-vendor-leakage
```

### B. Compile the Engine (MSVC Debug)
```powershell
.\Scripts\Windows\MSVC\Build.bat
```

### C. Run Headless Tests
```powershell
.\Scripts\Windows\RunTests.bat
.\Scripts\Windows\RunStressTests.bat
```
