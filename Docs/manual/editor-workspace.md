# Editor Workspace

**TimeEditor** is TimeEngine's desktop workspace application. Its reusable dockable panels live in `Engine/Source/Framework/Application/Include/Editor/Panels/` (all implementing `IEditorPanel`), while the application entry point, CLI flags, IPC, crash handling, and standalone `AssetEditorHost` live under `TimeEditor/Source/`.

![TimeEditor Workspace](../../Resources/Media/Screenshots/Editor_Viewport_Scene.png)

## Core Panels

| Panel Title (UI) | Header | Responsibility |
| :--- | :--- | :--- |
| **Viewport** | `Engine/Source/Framework/Application/Include/Editor/Panels/ViewportPanel.hpp` | Interactive 2D/3D scene viewport with camera navigation, transform gizmos, grid snapping, sticky notes, and Play/Pause/Stop/Step controls. |
| **Scene Hierarchy** | `Engine/Source/Framework/Application/Include/Editor/Panels/SceneHierarchyPanel.hpp` | Tree view of all entities in the active scene. Supports search filtering, creating/deleting entities, and drag-and-drop parenting. |
| **Properties** | `Engine/Source/Framework/Application/Include/Editor/Panels/InspectorPanel.hpp` | Displays components and reflected fields (`TE_PROPERTY` / `TE_PROPERTY`) for the selected entity or asset. |
| **Content Browser** | `Engine/Source/Framework/Application/Include/Editor/Panels/ContentBrowserPanel.hpp` | Navigates project `Assets/` and engine `Resources/`, filters by category (Scenes, Data, Animation, Audio, Input, UI, Rendering, Gameplay, VFX, AI), imports external files, and opens assets in their registered editors. |
| **Action History** | `Engine/Source/Framework/Application/Include/Editor/Panels/HistoryPanel.hpp` | Interactive undo/redo stack backed by `EditorCommandHistory` (default capacity: `100` commands). Clicking any prior entry jumps directly to that state. |
| **Console & Terminal** | `Engine/Source/Framework/Application/Include/Editor/Panels/TerminalPanel.hpp` | Live `TE_CORE_*` / `TE_CLIENT_*` output log with level filtering plus an interactive command terminal rooted at the active project directory. |
| **Plugins** | `Engine/Source/Framework/Application/Include/Editor/Panels/PluginsPanel.hpp` | Opened via **Edit -> Plugins**. Lists discovered `Shipping/` and `Experimental/` `.teplugin` manifests and toggles runtime load/unload. |
| **Editor & Project Settings** | `Engine/Source/Framework/Application/Include/Editor/Panels/SettingsPanels.hpp` | **Editor Settings** (Appearance, Gizmo/Grid, Logging, Viewport Camera) and **Project Settings** (General, Rendering, Physics, Audio, UI, Math, Network, Performance). |
| **Asset Component Hierarchy** | `Engine/Source/Framework/Application/Include/Editor/Panels/AssetComponentHierarchyPanel.hpp` | Displays child component trees inside dual-view asset editors (`UIAsset`, `Player`, `PlayerController`, `MovementMode`, `GameManager`, `SaveGame`). |

## Toolbar & Workspace Modes

The top toolbar provides:
- **Mode Selector** (`Selection Mode`, plus plugin-registered modes such as `SpriteMode` from `SpriteEditorPlugin` or `SkeletalAnimationEditorMode` from `Skeletal2DPlugin`).
- **Simulation Controls**: Play, Pause, Stop, Step, and Rewind controls.
- **`{} Script`** shortcut for quick script editing.
- **VCS Status** indicator backed by `Engine/Source/Framework/VCS/` (`GitVCSProvider` and `LocalHistoryManager`).

## Shortcuts & Undo/Redo

| Shortcut | Action |
| :--- | :--- |
| `Ctrl+Z` | Undo last command in `EditorCommandHistory` |
| `Ctrl+Y` | Redo undone command |
| `Ctrl+S` | Save active scene or focused asset editor |
| Double-click asset | Open the asset in its registered `AssetEditor` |
| Right-click in Content Browser | Create `.teasset`, import raw media, or reimport source files |

### Extending Undo/Redo in C++

Include `Editor/History/EditorCommandHistory.hpp` and derive from `IEditorCommand`:

```cpp
#pragma once
#include "Editor/History/EditorCommandHistory.hpp"

class RenameTagCommand : public IEditorCommand
{
public:
    void Execute() override { /* apply edit */ }
    void Undo() override { /* restore previous value */ }
    TEString GetName() const override { return "Rename Tag"; }
};

// Dispatch through the editor command history
EditorCommandHistory::Get().ExecuteCommand(CreateRef<RenameTagCommand>());
```

Built-in commands under `Engine/Source/Framework/Application/Include/Editor/History/Commands/` include entity creation/destruction, hierarchy reparenting, transform changes, property edits, and texture assignment.

## Standalone Asset Editor Host

`AssetEditorHost` (`Tools/AssetEditorHost/Main.cpp`) runs any registered built-in or plugin asset editor without loading a full project:

```powershell
# Launch the Asset Editor catalog
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\AssetEditorHost\AssetEditorHost.exe

# Open a specific .teasset file directly
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\AssetEditorHost\AssetEditorHost.exe --asset=Samples/SampleShowcase/TScript/Assets/Materials/_Shared/Mat_Sprite_Default.teasset

# Open a blank scratch tab for a registered editor
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\AssetEditorHost\AssetEditorHost.exe --editor=MaterialAsset

# Headlessly capture screenshots of all registered asset editors
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\AssetEditorHost\AssetEditorHost.exe --capture-all --capture-dir=Artifacts/EditorScreenshots
```

## Runtime Backend Overrides

The graphics backend can be overridden at launch without rebuilding (when compiled with `--graphics-api=all`):

```powershell
# Run with DirectX 11
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe --api dx11

# Run with OpenGL 4.5
.\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe --api opengl
```

> **Note:** On Windows, DirectX 11 and OpenGL 4.5 are full rendering + UI backends. OpenGL ES 3.0 renders the scene viewport (UI overlay awaits an upstream `ForgeUI` fix), and Vulkan 1.3 currently supports startup/teardown only while full rendering is deferred.

See [CLI Commands & Launch Flags](/reference/cli-and-flags) for the full list of options.
