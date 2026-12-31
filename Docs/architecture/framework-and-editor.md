# Framework & TimeEditor Architecture

## Framework Layer (`Engine/Source/Framework/`, 5 Modules)

### 1. `Application` (`Engine/Source/Framework/Application/`)
Hosts the application loop, layer stack, project config, pure-ECS `EditorWorld`, and packaging backends:
- **Core Loop & Layers:** `Application.hpp` and `Include/Layers/` (`LayerStack` separating regular game layers from top-priority GUI overlays).
- **Project Config:** `Include/Project/` manages `.teproj` serialization, active project root resolution, and `Artifacts/` path derivation.
- **Editor Framework:** `Include/Editor/ECS/` (`EditorWorld`, `EditorComponents`, `EditorSystems`), `Include/Editor/Traits/AssetEditorTraits.hpp`, `Include/Editor/History/EditorUndoActions.hpp`, and implementations in `Source/Editor/*.cpp` (plus `Source/Editor/Panels/`) host pure-ECS panels, modes, shortcuts, asset editors, settings pages, layout persistence, and undo/redo history.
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
Pure-ECS action-mapped input layer: `Input.hpp`, `InputAction.hpp`, `InputComponent.hpp`, `InputMappingContext.hpp`, `InputRemapper.hpp`, `InputRouting.hpp`, and `ShortcutManager.hpp`.

### 5. `VCS` (`Engine/Source/Framework/VCS/`)
Version control abstraction and automatic local recovery snapshots:
- `IVCSProvider.hpp`, `VCSManager.hpp`, `VCSTypes.hpp`
- `GitVCSProvider.hpp` — Git status and repository integration powering the toolbar VCS badge.
- `LocalHistoryManager.hpp`, `LocalHistoryTypes.hpp` — automatic local file history snapshots independent of Git commits.

---

## TimeEditor Desktop Suite (`TimeEditor/Source/` & `Tools/`)

`TimeEditor` is the desktop IDE while standalone tooling lives under top-level `Tools/` (all three output into `Artifacts/Bin/<cfg>/TimeEditor` to share `Engine.dll` and `Plugins/`):

| Executable | Entry Point | Responsibility |
| :--- | :--- | :--- |
| **`TimeEditor`** | `TimeEditor/Source/TimeEditorApplication.cpp` | Full desktop IGDE workspace: CLI launch flag parsing (`RegisterTimeEditorFlags`), splash/plugin bootstrap, Project Hub, scene viewport, PIE, headless recording (`--record`), and universal UI capture (`--capture-*`). |
| **`AssetEditorHost`** | `Tools/AssetEditorHost/Main.cpp` | Lightweight standalone host opening any single `.teasset` (`--asset=`), blank registered editor tab (`--editor=`), or batch screenshot generator (`--capture-all --capture-dir=`). |
| **`TimeEngineCLI`** | `Tools/TimeEngineCLI/Main.cpp` | Non-interactive CLI tooling backed by `AssetValidator.cpp` and `ApiInspector.cpp` (29 subcommands across `asset`, `api`, `tscript`, `scene`, `project`, `plugin`, `check`, `reflect`, `doctor`, `test`, `watch`, and `sprite`). |

### Supporting Modules
- **`TimeEditor/Source/Crash/EditorCrashHandler.hpp`** — crash interception and dump output (configurable via `--crash-dir`).
- **`TimeEditor/Source/IPC/EditorIPC.hpp`** — single-instance window coordination (bypassed with `--new-instance`).
