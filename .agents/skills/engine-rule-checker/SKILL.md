---
name: engine-rule-checker
description: >-
  Use this skill to validate and enforce TimeEngine's strict code quality standards, STL/std:: prohibition, memory safety (no raw owning pointers), vendor library isolation, and AI slop detection using the engine's Premake rule checker.
---

# Engine Rule Checker Skill

This skill provides step-by-step procedures for running, interpreting, and fixing violations caught by TimeEngine's automated code quality and memory safety verification engine.

---

## 1. When to Use

Activate this skill:
* Before committing or finalizing any C++ code modifications in `Engine/`, `Plugins/`, or `TimeEditor/`.
* When auditing headers and source files for forbidden STL headers, `std::` prefixes, raw owning pointers (`new`/`delete`), or vendor leakage.
* When verifying that `#include` directives are cleanly positioned at the file head.
* When testing custom rules against test fixtures in `Tests/RuleChecker/`.

---

## 2. Rule Checker Commands

Run these checks from the workspace root using the local Premake executable:

### Windows (PowerShell / Command Prompt)
```powershell
# Run the complete test and rule suite
.\ThirdParty\Premake\Windows\premake5.exe check-rules

# Specific rule target checks
.\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
.\ThirdParty\Premake\Windows\premake5.exe check-vendor-leakage
.\ThirdParty\Premake\Windows\premake5.exe check-ai-slop
.\ThirdParty\Premake\Windows\premake5.exe check-copyright
.\ThirdParty\Premake\Windows\premake5.exe check-rules-tests
```

### Linux
```bash
./ThirdParty/Premake/Linux/premake5 check-rules
```

---

## 3. Rule Index & Resolution Guide

### A. Types & Memory Safety (`check-memory-safety`)
Defined in [`EngineTypesAndMemorySafetyRule.lua`](file:///e:/TimeEngine/Scripts/Premake/Rules/EngineTypesAndMemorySafetyRule.lua):

| Rule ID | Violation | TimeEngine Replacement |
|---|---|---|
| `TE_HDR01` | Direct STL header include (`<vector>`, `<string>`, `<memory>`, `<optional>`, etc.) | Remove include; use `PreRequisites.h` which brings in engine types. |
| `TE_STD01` | Use of `std::` prefix | Use engine types: `TEMove`, `TEForward`, `TEPair`, `TEFixedArray`, `TEArray`, `TEMap`, `TESet`, `TEString`, `TEScope`, `TERef`, `TECast`. |
| `TE_MEM01` | Raw `new` allocation | `CreateScope<T>(...)` or `CreateRef<T>(...)`. |
| `TE_MEM02` | Raw `delete` | Discard raw pointers; let `TEScope` / `TERef` manage lifetime. |
| `TE_MEM03` | `std::string`, `std::string_view` | `TEString`, `TEStringView`. |
| `TE_MEM04` | `std::filesystem` | `TEFileSystem` (`Exists`, `ReadAllText`, `WriteAllText`, `CreateDirectories`). |
| `TE_MEM05` | Direct `getline` | `TEFileSystem::ForEachLine` or `TEString::Split`. |
| `TE_MEM06` | `malloc`, `calloc`, `free` | Engine allocator wrappers or `TEArray`. |
| `TE_MEM07` | `std::unique_ptr`, `std::shared_ptr` | `TEScope<T>` (`CreateScope`), `TERef<T>` (`CreateRef`), `TEWeakRef<T>`. |
| `TE_CHAR01`| Raw `char[]` buffer or `TEArray<char>` | `TEString` or `TEArray<uint8_t>`. |
| `TE_CONT01`| `std::vector` | `TEArray<T>`. |
| `TE_CONT02`| `std::unordered_map` / `std::map` | `TEMap<K, V>`. |
| `TE_CONT03`| `std::unordered_set` / `std::set` | `TESet<T>`. |
| `TE_NS01`  | `namespace TE`, `TE::` prefix | All engine symbols exist in global namespace. Strip `TE::`. |
| `TE_INC02` | `#include` in middle/bottom of file | Move `#include` to very top, immediately under `#pragma once`. |

### B. Vendor Isolation (`check-vendor-leakage`)
Defined in [`VendorLeakageRule.lua`](file:///e:/TimeEngine/Scripts/Premake/Rules/VendorLeakageRule.lua):

* **ImGui (`TE_VND08`) / ForgeUI (`TE_VND11`)**:
  * Prohibited in `TimeGUI` public headers and any client/engine files.
  * Allowed ONLY in `Engine/Source/Runtime/UI/` backend sources (`ImGuiUIAPI.cpp`, `ForgeUIAPI.cpp`).
* **Graphics Backends**:
  * OpenGL / GLAD (`TE_VND03`): Allowed only in `Runtime/RHI/` OpenGL backend.
  * Vulkan / Volk (`TE_VND05`): Allowed only in `Runtime/RHI/` Vulkan backend.
  * DirectX 11 (`TE_VND06`): Allowed only in `Runtime/RHI/` DirectX 11 backend.
  * Metal (`TE_VND07`): Allowed only in `Runtime/RHI/` Metal backend.
* **GLFW (`TE_VND02`)**: Allowed only in `Engine/Source/Runtime/Window/`.
* **stb_image (`TE_VND09`)**: Allowed only in `Engine/Source/Framework/Asset/`.

---

## 4. Remediation Workflow

When a rule check fails:
1. Examine the line and file reported in Premake output.
2. Replace standard library types with TimeEngine standalone types.
3. Check header placement: Ensure all `#include` lines are at the top.
4. Rerun `.\ThirdParty\Premake\Windows\premake5.exe check-rules` to confirm zero warnings/errors.
5. Compile via `Scripts\Windows\MSVC\Build.bat Debug` to confirm MSVC compilation clean.
