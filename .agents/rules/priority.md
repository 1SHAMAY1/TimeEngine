---
trigger: always_on
---

# TimeEngine Development Priorities

1. **Leverage Existing Systems & 100% Standalone Engine Types**:
   - Use established engine classes and types (`TEString`, `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEOption<T>`, `TEResult<T, E>`, `TEPair<T1, T2>`, `TEFixedArray<T, N>`, `TEMove`, `TEForward`, `TECast<To>`, `TEVector2`, `TEVector`, `TEVector4`, `TEMatrix4`, `Texture2D`, `TEFileSystem`, etc.) instead of raw `std::string`, raw STL containers, raw `std::` utilities, raw file streams (`std::ofstream`/`std::ifstream`/`std::fstream`), raw GLM math, or raw OpenGL/DirectX/Vulkan calls. Always use `TEFileSystem` (`WriteAllText`, `ReadAllText`, `ForEachLine`, `Exists`) for file I/O operations.
   - **No Raw Owning Pointers**: Always use smart pointer aliases (`TEScope<T>` / `CreateScope`, `TERef<T>` / `CreateRef`, `TEWeakRef<T>`) instead of managing memory with raw `new`/`delete` or unmanaged pointers.
   - **Strict STL & `std::` Isolation**: Standard library containers and `std::` prefixes are prohibited in engine and gameplay code outside foundational headers.
   - **Strict UI Vendor Isolation & Anti-Cycle**: UI vendor libraries (`ImGui`, `ForgeUI`) must NEVER be referenced directly in `TimeGUI` public headers or engine client code. All UI operations must go through the abstract `UIAPI` interface implemented inside `Engine/Source/Runtime/UI/`. Conversely, `TimeGUI` must NEVER be called or included inside `Engine/Source/Runtime/UI/` backends (`ImGuiUIAPI`, `ForgeUIAPI`, Metal/OpenGL/DirectX/Vulkan UI glue); architecture flow is strictly one-way: `TimeGUI` -> `UIEngine`/`UIAPI` -> Backends.
2. **Local Workflow & Documentation Compliance**: Always follow local documentation and rules: `llms.md`, `llms.txt`, the modular architecture docs under `Docs/architecture/`, and `.agentsrules`. Avoid using Chrome; perform searches and lookups locally.
3. **Build & Test Validation**: For all build, test, and generation steps, strictly use project scripts only (e.g., scripts under `Scripts/Windows/MSVC/` such as `Build.bat`). Do not run direct MSBuild.exe commands.
4. **Offline-First Research**: Check local headers and project documentation before searching external resources.
5. **Clean Header Includes at File Head**: All `#include` preprocessor directives must always be placed at the very top (head) of source and header files, immediately following `#pragma once` or prerequisites. Never place `#include` directives in the middle, bottom, or in-between function/class definitions.