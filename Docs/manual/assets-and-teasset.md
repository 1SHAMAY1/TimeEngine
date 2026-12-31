# Assets & `.teasset` Pipeline

TimeEngine manages all project and engine content through `Engine/Source/Framework/Asset/`, using a **unified `.teasset` extension** as the default format across scenes, visual 2D assets, materials, audio cues, UI canvases, gameplay assets, data tables, and scripts.

## Unified `.teasset` Format

Rather than relying on dozens of file extensions to infer asset types, `.teasset` files declare their type on **Line 1**:

- **Key-value / structured assets:** `<AssetType>: <Name>` (for example, `Scene: MainLevel`, `Material: SpriteLit`, `Type: Dialogue`)
- **Code/script & documentation assets:** `// AssetType: TScript`, `// AssetType: AudioClip`, `// AssetType: MarkdownAsset` (importing `.md`, `.markdown`, or `.txt` wraps the text into a `.teasset` with the `// AssetType: MarkdownAsset` Line-1 header).

`AssetRegistry::GetAssetType(path)` inspects the Line-1 header, caches the resolved type, and maps it to the appropriate registered `AssetEditor`.

::: info Unified Extension Only
TimeEngine uses `.teasset` exclusively for all engine assets and scenes (plus `.teproj`, `.ini`, and `.teplugin`). Legacy per-type extensions (such as `.tesprite`, `.tetexture`, `.teaudio`, `.tescene`, and `.tscript`) have been removed and are no longer recognized at runtime.
:::

## Pure-ECS `AssetWorld`, `AssetTypeRegistry`, and `AssetRegistry`

TimeEngine treats assets as **pure-data ECS entities** inside `AssetWorld` (`Engine/Source/Framework/Asset/Include/AssetWorld.hpp`) — there is no polymorphic `Asset` base class:

- **`AssetHandle`** (`uint64`) uniquely identifies an asset independently of runtime pointers.
- **`AssetWorld`** stores lightweight metadata (`AssetMetaComponent`, `AssetDependencyComponent`, and editor-only `EditorAssetMetaComponent` stripped in shipping builds) in ECS chunks. Heavy payloads (GPU textures, shaders, PCM audio, parsed TScript ASTs) live in handle-backed pools (`AssetPayloadRef<T>`).
- **`AssetTypeRegistry`** (`Engine/Source/Framework/Asset/Include/AssetTypeRegistry.hpp`) registers per-type function pointers (`LoadFn`, `SaveFn`, `ImportFn`, `ReimportFn`, `CloneFn`, `CreateDefaultFn`, `OnContentBrowserCreateFn`) via `TE_REGISTER_ASSET_TYPE(Name, Descriptor)` — replacing legacy `TE_REGISTER_ASSET` prototypes.
- **`AssetSystems`** (`AssetLoadSystem`, `AssetReloadSystem`, `AssetSaveSystem`, `AssetStreamingSystem`, `AssetGCSystem`) drive asset lifecycles without virtual dispatch.
- **`AssetRegistry`** (`Engine/Source/Framework/Asset/Include/AssetRegistry.hpp`) maintains bidirectional `AssetHandle <-> Path` and exact `Path -> AssetType` disk index mappings:
  - `AssetRegistry::RegisterPath(path)` assigns or retrieves a handle.
  - `AssetRegistry::GetPath(handle)` resolves a handle back to its relative asset path.
  - `AssetRegistry::GetAssetsByType(reflectedTypeName)` filters registered assets for editor asset pickers.
  - `AssetRegistry::InvalidateAssetType(path)` refreshes cached metadata after edits.
- **`AssetFileWatcher`** (`Engine/Source/Framework/Asset/Include/AssetFileWatcher.hpp`) monitors project asset folders for external file modifications.

### Handle Pointer Types (`EngineTypes/TEObjectPtr.hpp`)

Engine code references assets and classes using four exact standalone types (no aliases):
- **Hard 8-byte handles:** `TEObjectPtr<T>` and `TEClassPtr<T>` (preferred in hot ECS components).
- **Soft lazy handles (`Handle` + `TEString Path`):** `TESoftObjectPtr<T>` and `TESoftClassPtr<T>` (for optional, on-demand, or serialized references).

## Importing and Reimporting External Files

Use **Content Browser -> Import** (or right-click an existing asset and select **Reimport**) to bring external source media into a project:

| Asset Type | Supported Source Formats | Resulting Asset Editor |
| :--- | :--- | :--- |
| **Texture** | `.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp` | `TextureAssetEditor` |
| **Font** | `.ttf`, `.otf` | `FontAssetEditor` |
| **Audio** | `.wav`, `.mp3`, `.ogg`, `.flac` | `AudioAssetEditor` |
| **DataTable** | `.csv` | `DataTableAssetEditor` |
| **Markdown** | `.md`, `.markdown`, `.txt` | `MarkdownAssetEditor` |

Importing through the Content Browser generates the `.teasset` wrapper and registers a stable `AssetHandle` so scene components and materials do not break when source files are updated and reimported.

## Project & Starter Asset Layout

- **Project assets** live under `<ProjectDir>/Assets/` and are configured by `<ProjectDir>/<ProjectName>.teproj`.
- **Sample showcase assets** live under `Samples/SampleShowcase/TScript/Assets/` (audio buses/cues/synth/scores, textures, animations, materials, gameplay/input assets, UI assets, VFX, PCG, and showcase scenes), alongside starter WAV tracks in `Resources/Audio/`.
- **Plugin assets** live inside `Plugins/<Category>/<PluginName>/Resources/`.

## Validating Assets from the CLI

`TimeEngineCLI` includes dedicated asset validation and reference-graph tools:

```powershell
# Validate integrity and broken references in an asset or folder
.\Scripts\Windows\TimeEngineCLI.bat asset validate Samples/SampleShowcase/TScript/Assets/Scenes/PhysicsShowcase.teasset

# Inspect forward and reverse references
.\Scripts\Windows\TimeEngineCLI.bat asset refs Samples/SampleShowcase/TScript/Assets/Materials/_Shared/Mat_Sprite_Default.teasset --reverse

# Detect unreferenced assets without deleting anything
.\Scripts\Windows\TimeEngineCLI.bat asset clean-orphans Resources/Assets --dry-run
```

## Related Documentation

- [Asset Editor Reference](/reference/asset-editors/) — All 32 built-in asset editors with screenshots.
- [Framework & TimeEditor Architecture](/architecture/framework-and-editor) — `AssetManager`, `AssetRegistry`, and `AssetComponentContainer` internals.
