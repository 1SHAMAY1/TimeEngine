# Framework & TimeEditor Architecture

## Framework Layer (`Engine/Source/Framework/`, 5 Modules)

### 1. `Application` (`Engine/Source/Framework/Application/`)
Hosts the application loop, layer stack, project config, editor framework, MCP tool registry, and packaging backends:
- **Core Loop & Layers:** `Application.hpp` and `Include/Layers/` (`LayerStack` separating regular game layers from top-priority GUI overlays).
- **Project Config:** `Include/Project/` manages `.teproj` serialization, active project root resolution, and `Artifacts/` path derivation.
- **Editor Framework:** `Include/Editor/` and top-level `Include/*AssetEditor.hpp` host `AssetEditor`, `DualViewAssetEditor`, `AssetEditorRegistry`, `EditorMode` / `EditorModeRegistry`, `EditorPanel` (`Include/Editor/Panels/`), `EditorMenubarRegistry`, `EditorToolbarRegistry`, `EditorSettingsRegistry`, `ProjectSettingsRegistry`, `EditorLayoutManager`, `EditorSaveManager`, `EditorGizmoOverlays`, and `EditorCommandHistory`.
- **MCP Registry:** `MCPToolRegistry.hpp` decouples tool registration from `MCPPlugin`.
- **Packaging (`Include/Packaging/`):** `GamePackager.hpp`, `IPlatformPackager.hpp`, and platform packagers (`WindowsPlatformPackager`, `LinuxPlatformPackager`, `MacOSPlatformPackager`, `WebPlatformPackager`).

### 2. `Asset` (`Engine/Source/Framework/Asset/`)
Manages pure-ECS assets in `AssetWorld`, function-pointer dispatch in `AssetTypeRegistry`, unified `.teasset` metadata, handles, and file watching (zero OOP `Asset` base class):
- **Core:** `AssetWorld.hpp`, `AssetTypeRegistry.hpp`, `AssetSystems.hpp`, `AssetHandle`, `AssetRegistry.hpp`, `AssetManager.hpp`, `AssetFileWatcher.hpp`, `AssetComponentContainer.hpp`.
- **Editor-Only Metadata:** `EditorAssetMetaComponent` (icon, hover description, thumbnail handle) is stripped in shipping (`TE_DIST`) builds; `AssetEditor` implementations are strictly UI tools operating on `AssetWorld` handles (`EditorTab::LoadedAssetHandle`).
- **Built-in Asset Types:** `CurveFloatAsset`, `CurveVectorAsset`, `CurveColorAsset`, `DataAsset`, `FontAsset`, `GameManagerAsset`, `MarkdownAsset`, `PlayerAsset`, `PlayerControllerAsset`, `StateTreeAsset`, `TEDataTable`, `TEStringTable`, `TETable`, `TileSetAsset`, `UIAsset`, `UserEnumAsset`, `UserStructAsset`, `ViewModelAsset`.

### 3. `Gameplay` (`Engine/Source/Framework/Gameplay/`)
Provides reflected base gameplay types and cross-cutting utilities:
- `TFunctionLibrary.hpp`
- `SaveGame.hpp`, `SaveGameManager.hpp`
- `GameplayUtils.hpp`, `CurveUtils.hpp`, `MaterialUtils.hpp`

### 4. `Input` (`Engine/Source/Framework/Input/`)
Action-mapped input layer: `InputSystem.hpp`, `InputAction.hpp`, `InputMappingContext.hpp`, `InputComponent.hpp`, `InputRemapper.hpp`, `InputRouter.hpp`, `IInputProcessor.hpp`, `ShortcutManager.hpp`, and `Input.hpp`.

### 5. `VCS` (`Engine/Source/Framework/VCS/`)
Version control abstraction and automatic local recovery snapshots:
- `IVCSProvider.hpp`, `VCSManager.hpp`, `VCSTypes.hpp`
- `GitVCSProvider.hpp` — Git status and repository integration powering the toolbar VCS badge.
- `LocalHistoryManager.hpp`, `LocalHistoryTypes.hpp` — automatic local file history snapshots independent of Git commits.

---

## TimeEditor Desktop Suite (`TimeEditor/Source/`)

`TimeEditor` produces three distinct executables built in Tier 5:

| Executable | Entry Point | Responsibility |
| :--- | :--- | :--- |
| **`TimeEditor`** | `TimeEditor/Source/TimeEditorApplication.cpp` | Full desktop IGDE workspace: CLI launch flag parsing (`RegisterTimeEditorFlags`), splash/plugin bootstrap, Project Hub, scene viewport, PIE, headless recording (`--record`), and UI capture (`--capture-ui`). |
| **`AssetEditorHost`** | `TimeEditor/Source/Tools/AssetEditorHost/Main.cpp` | Lightweight standalone host opening any single `.teasset` (`--asset=`), blank registered editor tab (`--editor=`), or batch screenshot generator (`--capture-all --capture-dir=`). |
| **`TimeEngineCLI`** | `TimeEditor/Source/CLI/Main.cpp` | Non-interactive CLI tooling backed by `AssetValidator.cpp` and `ApiInspector.cpp` (29 subcommands across `asset`, `api`, `tscript`, `scene`, `project`, `plugin`, `check`, `reflect`, `doctor`, `test`, `watch`, and `sprite`). |

### Supporting Modules
- **`TimeEditor/Source/Crash/EditorCrashHandler.hpp`** — crash interception and dump output (configurable via `--crash-dir`).
- **`TimeEditor/Source/IPC/EditorIPC.hpp`** — single-instance window coordination (bypassed with `--new-instance`).
