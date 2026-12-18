# TimeEngine Premake Code Quality, Type & Memory Safety Rules

This document details the code rules and Premake actions available via `premake5` located in `Scripts/Premake/Rules/` and loaded by `Scripts/Premake/Rules.lua`.

---

## Available Premake Actions

```bash
# Master Check: Runs all safety, isolation, slop, and copyright checks across engine codebase
premake5 check-rules

# Rule Checker Self-Test: Runs test suite against positive/negative fixtures in Tests/RuleChecker/
premake5 check-rules-tests

# TimeEngine Types & Memory Safety Rule
premake5 check-memory-safety

# Strict Vendor Isolation Rule
premake5 check-vendor-leakage

# AI Slop & Boilerplate Rule
premake5 check-ai-slop

# Copyright & Competitor Detector Rule
premake5 check-copyright
```

---

## Rule Specifications

### 1. 🧠 TimeEngine Types & Memory Safety Rule ([`EngineTypesAndMemorySafetyRule.lua`](file:///e:/TimeEngine/Scripts/Premake/Rules/EngineTypesAndMemorySafetyRule.lua))
- **`TE_HDR01`**: Prohibits direct STL header inclusion (`<vector>`, `<string>`, `<map>`, `<set>`, `<memory>`, `<optional>`, `<span>`, `<utility>`, `<iostream>`, `<fstream>`, `<sstream>`, `<filesystem>`, `<cstring>`, `<cctype>`, `<algorithm>`).
- **`TE_STD01`**: Prohibits `std::` prefix in engine and gameplay code. Enforces native TimeEngine types (`TEMove`, `TEForward`, `TEPair`, `TEFixedArray`, `TEArray`, `TEMap`, `TESet`, `TEString`, `TEScope`, `TERef`, `TECast`).
- **`TE_MEM01` / `TE_MEM01B`**: Prohibits direct `new` / raw pointer allocation. Enforces `CreateRef<T>()` or `CreateScope<T>()`.
- **`TE_MEM02`**: Prohibits direct `delete`. Enforces TimeEngine smart pointers (`Ref<T>` / `TERef<T>`, `Scope<T>` / `TEScope<T>`, `WeakRef<T>` / `TEWeakRef<T>`).
- **`TE_MEM03` / `TE_MEM03B`**: Prohibits `std::string`, `std::wstring`, `std::string_view`. Enforces TimeEngine `TEString` across all files.
- **`TE_MEM04`**: Prohibits direct `std::filesystem`. Enforces `TEFileSystem` and `TEString` path methods (`GetStem`, `GetFilename`, `GetParentPath`, `GetExtension`).
- **`TE_MEM05`**: Prohibits direct `getline`. Enforces `TEFileSystem::ForEachLine` or `TEString::Split`.
- **`TE_MEM06`**: Prohibits C-style allocations (`malloc`, `calloc`, `realloc`, `free`) outside allocator internals.
- **`TE_MEM07`**: Prohibits direct `unique_ptr`, `shared_ptr`, `weak_ptr`, `make_unique`, `make_shared`.
- **`TE_CHAR01`**: Prohibits raw `char[]` buffers, `TEArray<char>`, and `unsigned char*`. Enforces `TEString` or `TEArray<uint8_t>`.
- **`TE_CONT01` / `TE_CONT02` / `TE_CONT03`**: Prohibits `std::vector`, `std::unordered_map`, `std::unordered_set`. Enforces `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`.
- **`TE_NS01` - `TE_NS04`**: Prohibits `TE::`, `::TE::`, `TimeEngine::`, and `namespace TE`. All engine symbols live in global scope.
- **`TE_INC02`**: Enforces that all `#include` preprocessor directives must appear only at the very top (head) of source/header files. Includes in the middle or bottom of code declarations are prohibited.

### 2. 🛡️ Strict Vendor Isolation Rule ([`VendorLeakageRule.lua`](file:///e:/TimeEngine/Scripts/Premake/Rules/VendorLeakageRule.lua))
- **ImGui** (`TE_VND08`): **Strictly allowed ONLY in `Engine/Source/Runtime/UI/` backends** (`ImGuiUIAPI.*`). Strictly forbidden in `TimeGUI` public headers and client code.
- **ForgeUI** (`TE_VND11`): **Strictly allowed ONLY in `Engine/Source/Runtime/UI/` backends** (`ForgeUIAPI.*`). Strictly forbidden in `TimeGUI` public headers and client code.
- **stb_image** (`TE_VND09`): **Strictly allowed ONLY in Asset Manager** (`Engine/Source/Framework/Asset/*`).
- **OpenGL / GLAD** (`TE_VND03`): **Strictly allowed ONLY in `Engine/Source/Runtime/RHI/` OpenGL backend**.
- **Vulkan / Volk** (`TE_VND05`): **Strictly allowed ONLY in `Engine/Source/Runtime/RHI/` Vulkan backend**.
- **DirectX 11** (`TE_VND06`): **Strictly allowed ONLY in `Engine/Source/Runtime/RHI/` DirectX 11 backend**.
- **Metal** (`TE_VND07`): **Strictly allowed ONLY in `Engine/Source/Runtime/RHI/` Metal backend**.
- **GLFW** (`TE_VND02`): **Strictly allowed ONLY in `Engine/Source/Runtime/Window/`**.

### 3. 🤖 AI Slop & Boilerplate Rule ([`AISlopRule.lua`](file:///e:/TimeEngine/Scripts/Premake/Rules/AISlopRule.lua))
- Scans for LLM prompt echoes, conversational filler (`as per user request`, `as an ai language model`, `certainly! here is`), and lazy omission stubs (`... existing code ...`, `todo: insert your logic here`).

### 4. ⚖️ Copyright & Competitor Mentions Rule ([`CopyrightDetectorRule.lua`](file:///e:/TimeEngine/Scripts/Premake/Rules/CopyrightDetectorRule.lua))
- Flags mentions of competitor engines/products (`Unreal Engine`, `UE5`, `Fortnite/UEFN`, `Unity`, `Godot`, `Frostbite`, `CryEngine`, `Source 2`) and proprietary subsystem classes (`Nanite`, `Lumen`, `Blueprints`, `MonoBehaviour`, `ScriptableObject`, `GDScript`), foreign copyright notices, and license anomalies.
