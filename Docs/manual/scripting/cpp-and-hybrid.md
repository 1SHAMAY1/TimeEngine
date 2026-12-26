# C++ & Hybrid Workflow

TimeEngine supports **pure TScript**, **pure C++20**, and **Hybrid (C++ + TScript)** projects across Windows, Linux, and macOS — with no external Lua VM and no C# runtime dependency. See the starter template at `Resources/Templates/HybridCpp/`.

## Project & Artifact Layout

Game projects keep all compiled binaries, intermediates, and generated headers inside `<ProjectDir>/Artifacts/`, matching the engine's layout so a read-only Engine installation is never modified:

```text
MyGame/
├── MyGame.teproj
├── Source/                      # Optional C++20 game module (<ProjectName>.dll/.so/.dylib)
│   ├── GameModule.cpp
│   └── MyGame.lua               # Optional Premake hook for custom project flags or libraries
├── Plugins/                     # Optional project-local plugins (*/*.teplugin)
├── Assets/
│   └── Scripts/                 # TScript .teasset files (// AssetType: TScript)
└── Artifacts/
    ├── Bin/<outputdir>/         # Compiled outputs (+ .hot/ shadow-copied binaries)
    ├── Intermediate/<outputdir>/
    └── Generated/               # Auto-generated *.generated.hpp + GeneratedIndex.hpp
```

## Generating Project Files with `--project`

Pass `--project=<path>` to Premake5 to include `<ProjectDir>/Source/` and any `<ProjectDir>/Plugins/*/*.teplugin` modules in the generated workspace:

```powershell
# Windows (Visual Studio 2022)
.\ThirdParty\Premake\Windows\premake5.exe vs2022 --project="path/to/MyGame"
```

```bash
# Linux (GNU Make)
./ThirdParty/Premake/Linux/premake5 gmake2 --project="/path/to/MyGame"

# macOS (Xcode)
./ThirdParty/Premake/Mac/premake5 xcode4 --project="/path/to/MyGame"
```

## Bidirectional C++ and TScript Interop

TimeEngine bridges C++ and TScript in both directions through reflection and code generation:

```mermaid
flowchart LR
    TS["TScript (.teasset)\nUserEnums & UserStructs"] -->|TScriptHeaderGen| GenH["*.generated.hpp\n+ GeneratedIndex.hpp"]
    GenH -->|Compile-Time Types & Hashes| Cpp["Game / Plugin C++20"]
    Cpp -->|TEHT Reflection Scan| Reg["TEReflectionRegistry\n+ TEHT_UnregisterModule_*"]
    Reg -->|Direct Reflected Calls| TS
```

### TScript to C++ (`TScriptHeaderGen`)

`TScriptHeaderGen` (`Engine/Source/Runtime/Scripting/Include/TScriptHeaderGen.hpp`) generates lightweight C++ wrapper headers (`*.generated.hpp`) plus `GeneratedIndex.hpp` for TScript programs, reflected `UserEnum` assets, and `UserStruct` assets:
- Generated wrappers use 100% standalone TimeEngine types (`TEString`, `TEArray`, `TEVector2`, etc.) and compile-time 64-bit FNV-1a property hashes.
- `WriteIfChanged(...)` compares content hashes (`HashContent`) before touching disk so unchanged scripts never trigger unnecessary C++ recompilation.
- Invoke batch generation via `TScriptHeaderGen::GenerateForDirectory(scriptsDir, outputDir)`.

### C++ to TScript (`TEHT`)

The **TimeEngine Header Tool** (`Tools/TEHT/`) scans engine, game, and plugin headers during Tier 2 of the build pipeline and generates reflection metadata:
- Exposes reflected C++ classes, `TE_PROPERTY` fields, and `TEFunction` methods to the **Properties** panel and `TScriptInterpreter`.
- Emits per-module `TEHT_UnregisterModule_<Module>()` cleanup hooks so unloading a game or plugin module cleanly deregisters only its own types.
- `TEProperty::GetNameHash()` and `TEClass::FindPropertyIndexByHash(...)` resolve reflected property lookups in $O(1)$ without heap-allocating lookup keys.

## Cross-Platform Shadow-Copy Hot-Reload

`PluginManager` (`Engine/Source/Runtime/Core/Include/Plugin/PluginManager.hpp`) loads native `.dll` (`LoadLibraryW`/`GetProcAddress`), `.so`, and `.dylib` (`dlopen`/`dlsym`) modules by first copying binaries into `.hot/<Name>_<counter>.<ext>`:

1. The original compiled binary on disk is never locked by the OS while TimeEditor is running, allowing you to recompile while the editor stays open.
2. `PluginManager::UnloadPlugin(name)` invokes `TEHT_UnregisterModule_<Name>()` (if exported) and `TEReflectionRegistry::Get().UnregisterByOwner(name)` so unloading one plugin never removes types owned by other modules.
3. `PluginManager::ReloadNativePlugin(name)` unloads the previous shadow copy and loads the newly compiled module.

## Related Documentation

- [TScript Language Guide](/manual/scripting/tscript)
- [Build System, TEHT & Tooling](/architecture/build-and-tooling)
- [Extending TimeEngine](/architecture/extending)
