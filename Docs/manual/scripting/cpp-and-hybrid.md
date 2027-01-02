# C++ & Hybrid Workflow

TimeEngine supports **pure TScript**, **pure C++20**, and **Hybrid (C++ + TScript)** projects across Windows, Linux, and macOS — with no external Lua VM and no C# runtime dependency. Choose **C++** or **Hybrid** in the Project Hub's **Empty Project** wizard to scaffold `<ProjectDir>/Source/` automatically.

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

`TScriptHeaderGen` (`Engine/Source/Runtime/Scripting/Include/TScriptHeaderGen.hpp`) generates lightweight C++ wrapper headers (`*.generated.hpp`) plus `GeneratedIndex.hpp` for TScript programs, all 16 `DualViewTrait` asset types, reflected `UserEnum` assets, and `UserStruct` assets:
- Generated wrappers use 100% standalone TimeEngine types (`TEString`, `TEArray`, `TESet`, `TEMap`, `TEVector2`, `TEVector`, `TEVector4`, etc.) and compile-time 64-bit FNV-1a property/function hashes.
- Emits `<Stem>HandlersView` for flat True-ECS top-level declarations, typed `Call_<fn>(...)` thunks from `EventFuncNode::returnType`, zero-string static `Get_`/`Set_` accessors backed directly by `TEProperty::ReadAt`/`WriteAt`, `ReadOnly` guards, `Tooltip` doc comments (`///`), and function execution/network metadata (`kExecFlags_*`, `kNetBits_*`).
- `TScriptAsset::Recompile()` automatically syncs parsed classes/structs/enums into `TEReflectionRegistry`, and `TScriptAsset::SaveToFile()` / `DualViewTrait::Save()` write hash-gated `*.generated.hpp` headers via `WriteIfChanged(...)` so unchanged scripts never trigger unnecessary C++ recompilation.
- Invoke batch generation via `TScriptHeaderGen::GenerateForDirectory(scriptsDir, outputDir)`, which strips `---TSCRIPT---` / `---VARIABLES---` / `---GRAPH_LAYOUT---` editor sections across all 16 `DualViewTrait` asset types.

### C++ to TScript (`TEHT`)

The **TimeEngine Header Tool** (`Tools/TEHT/`) scans engine, game, and plugin headers during Tier 2 of the build pipeline and generates reflection metadata:
- **Single-Form Declarations**: Both classes and structs use `GENERATED_BODY(Type)`, and `TE_PROPERTY(...)` accepts named specifiers only with the C++ member declared on the next line.
- **Public-Only True-ECS Reflection & Storage Detection**: Reflected `TE_PROPERTY(...)` and `TE_FUNCTION(...)` declarations must live in `public:` sections (or structs); placing them in `private:` or `protected:` is a **parse error**. `static` / `const` / `constexpr` are inferred exclusively from C++ (and TScript) syntax into a packed 1-byte `TEMemberModifiers`. Passing `Public`, `Protected`, `Private`, or `Static` inside `TE_PROPERTY(...)`, `TE_FUNCTION(...)`, or TScript `#[...]` is a **syntax error**.
- **Organized, Validated Specifiers**:
  - **Shared Presentation**: `DisplayName = "..."`, `Tooltip = "..."`, nested `Category = "A|B|C"` (also preserves `"Asset:<Type>"`).
  - **Variables (`TE_PROPERTY` & Declaration Containers)**: `EditAnywhere` | `ReadOnly`; single unified `EditCondition = "..."` (bool vars, zero-arg bool functions, `!`/`&&`/`||`/`==`/`!=`) + `EditConditionHides`; `Transient` | `Config`; Replication Type `Replicated` | `OnRep = "Fn"` (mutually exclusive, forbidden on `static`), Replication Method `Everyone` | `RepOwnerOnly` | `SimulatedOnly` | `ServerOnly`, plus `InitialOnly` and `Reliable` | `Unreliable`.
  - **Functions (`TE_FUNCTION` & TScript `#[...]`)**: Execution Flow `Pure` | `MultiOut` | `Async` (`MultiOut` and `Async` are forbidden on RPCs); Call Wire `Server` | `Client` | `Multicast` + `Reliable` | `Unreliable`; Authority Guard `ServerOnly` | `LocalOnly` (blocks invocation on mismatched authority via `TENetAuthorityHook`).
- **Hot/Cold Memory Layout**: `TEProperty` packs core/network/UI flags into 2 bytes and allocates `TEPropertyRareMeta` (`Tooltip`, `OnRepFunc`, `EditCondition` + inline 8-op `TECompiledCondition`) lazily only when used; declaration containers (`DualViewVariable`, `UserStructField`, `ViewModelFieldDef`) similarly store a nullable `TEScope<TEPropertySpec> RareSpec`.
- **Shared Offset Codecs & Batched Interning**: Generated properties use `TEProperty::MakeNative(...)` with shared per-type `TEPropertyStringCodec<T>::ToStringAt` / `FromStringAt` function pointers (no per-property lambdas), omit default setter calls, and batch-resolve `TypeId`s inside `RegisterType`/`RegisterStruct` under a single lock.
- Emits per-module `TEHT_UnregisterModule_<Module>()` cleanup hooks so unloading a game or plugin module cleanly deregisters only its own types.
- `TEProperty::GetNameHash()` and `TEClass::FindPropertyIndexByHash(...)` resolve reflected property lookups in $O(1)$ without heap-allocating lookup keys.

### Scaffolding New C++ Classes

The Editor's **New C++ Class** modal (`CppClassScaffolder`) scaffolds files from `Resources/Templates/CppClasses/`, including pure-data ECS `Component` classes (`ComponentRegistry.hpp`, `GENERATED_BODY`, non-virtual destructor, `OnAttach`/`OnDetach(EntityManager*, EntityID)`) and `TE_STRUCT()` `ViewModel` types inheriting `ViewModelAsset`.

## Cross-Platform Shadow-Copy Hot-Reload

`PluginManager` (`Engine/Source/Runtime/Core/Include/Plugin/PluginManager.hpp`) loads native `.dll` (`LoadLibraryW`/`GetProcAddress`), `.so`, and `.dylib` (`dlopen`/`dlsym`) modules by first copying binaries into `.hot/<Name>_<counter>.<ext>`:

1. The original compiled binary on disk is never locked by the OS while TimeEditor is running, allowing you to recompile while the editor stays open.
2. `PluginManager::UnloadPlugin(name)` invokes `TEHT_UnregisterModule_<Name>()` (if exported) and `TEReflectionRegistry::Get().UnregisterByOwner(name)` so unloading one plugin never removes types owned by other modules.
3. `PluginManager::ReloadNativePlugin(name)` unloads the previous shadow copy and loads the newly compiled module.

## Related Documentation

- [TScript Language Guide](/manual/scripting/tscript)
- [Build System, TEHT & Tooling](/architecture/build-and-tooling)
- [Extending TimeEngine](/architecture/extending)
