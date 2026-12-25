# Unified C++, TScript & Hybrid Workflow Guide

TimeEngine supports **pure TScript**, **pure C++**, and **Hybrid (C++ + TScript)** development for both game projects (`<ProjectDir>/Source/`) and plugins (`*.teplugin`) across **Windows, Linux, and macOS** — with no Lua runtime VM and no C# dependency.

---

## 1. Project & Artifact Layout

Every project keeps its build outputs inside `<ProjectDir>/Artifacts/`, matching the engine layout so a shipped read-only Engine SDK is never modified:

```text
MyGame/
├── MyGame.teproj
├── Source/                  # Optional C++20 game module (<ProjectName>.dll/.so/.dylib)
│   ├── GameModule.cpp
│   └── MyGame.lua           # Optional power-user hook for custom 3rd-party libs/flags
├── Plugins/                 # Optional project-local plugins (*/*.teplugin)
├── Assets/
│   └── Scripts/             # .tscript source files
└── Artifacts/
    ├── Bin/<outputdir>/     # Compiled outputs (+ .hot/ shadow-copied DLLs/SOs/dylibs)
    ├── Intermediate/<outputdir>/
    └── Generated/           # Auto-generated *.generated.hpp + GeneratedIndex.hpp
```

---

## 2. Generating Project Files (Cross-Platform)

Pass `--project=<path>` to Premake to include `<ProjectDir>/Source/` and `<ProjectDir>/Plugins/*/*.teplugin`:

- **Windows (MSVC):**
  ```powershell
  .\ThirdParty\Premake\Windows\premake5.exe vs2022 --project="E:\Games\MyGame"
  ```
- **Linux / macOS (Makefiles / Xcode):**
  ```bash
  ./ThirdParty/Premake/Linux/premake5 gmake2 --project="/path/to/MyGame"
  ```

---

## 3. Bidirectional C++ ↔ TScript (No UE5 Blind Spot)

- **TScript → C++**: `TScriptHeaderGen::GenerateForDirectory(scriptsDir, "<ProjectDir>/Artifacts/Generated")` generates lightweight C++ wrapper headers (`*.generated.hpp`) plus `GeneratedIndex.hpp` using pure TimeEngine types and compile-time 64-bit FNV-1a hash constants (`kHash_<Name>`).
  - Property syntax in TScript uses comma-separated arguments: `T_REGISTER_PROPERTY(float, MoveSpeed, 250.0)`.
  - Plugin wizards (`PluginManager::CreateUserPlugin`) scaffold `Script` and `Hybrid` plugins with `Scripts/plugin_main.teasset` (and `Include/` + `Source/` for `Native` and `Hybrid`).
- **Hash-Gated Rebuilds**: `WriteIfChanged` compares FNV-1a hashes before touching disk, so unchanged `.tscript` files never trigger C++ recompilation.
- **C++ → TScript**: `TEHT` generates per-module reflection registration and `TEHT_UnregisterModule_<Module>()` for clean unloading.
- **O(1) Property Lookup**: `TEProperty::GetNameHash()` and `TEClass::FindPropertyIndexByHash(...)` resolve properties in constant time without heap-allocating string keys.

---

## 4. Cross-Platform Shadow-Copy Hot-Reload

`PluginManager` uses platform-native dynamic library loaders (`LoadLibraryA`/`GetProcAddress`/`FreeLibrary` on Windows; `dlopen`/`dlsym`/`dlclose` on Linux & macOS) and copies native binaries into `.hot/<Name>_<counter>.<ext>` before loading:

- The original binary on disk is **never locked** by the OS.
- `PluginManager::UnloadPlugin(name)` calls `TEHT_UnregisterModule_<Name>()` (if exported) and `TEReflectionRegistry::Get().UnregisterByOwner(name)` so unloading one plugin **never** wipes another plugin's types.
- `PluginManager::ReloadNativePlugin(name)` cleanly unloads the old shadow copy and loads the rebuilt binary.
