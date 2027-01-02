# Editor Workspace

**TimeEditor** is TimeEngine's desktop workspace application. Its dockable panels live in `Engine/Source/Framework/Application/Include/Editor/Panels/`, while the application entry point, CLI flags, IPC, and crash handling live under `TimeEditor/Source/` and standalone `AssetEditorHost` lives under `Tools/AssetEditorHost/`.

![TimeEditor Workspace](../../Resources/Media/Screenshots/Editor_Viewport_Scene.png)

## Core Panels

| Panel Title (UI) | Header | Responsibility |
| :--- | :--- | :--- |
| **Viewport** | `Engine/Source/Framework/Application/Include/Editor/Panels/ViewportPanel.hpp` | Interactive 2D/3D scene viewport with camera navigation, transform gizmos, grid snapping, sticky notes, and Play/Pause/Stop/Step controls. |
| **Scene Hierarchy** | `Engine/Source/Framework/Application/Include/Editor/Panels/SceneHierarchyPanel.hpp` | Tree view of all entities in the active scene. Supports search filtering, creating/deleting entities, and drag-and-drop parenting. |
| **Properties** | `Engine/Source/Framework/Application/Include/Editor/Panels/InspectorPanel.hpp` | Displays components and reflected fields (`TE_PROPERTY`) for the selected entity or asset. |
| **Content Browser** | `Engine/Source/Framework/Application/Include/Editor/Panels/ContentBrowserPanel.hpp` | Navigates project `Assets/` and engine `Resources/`, filters by category, imports external files, and opens assets in their registered editors. |
| **Action History** | `Engine/Source/Framework/Application/Include/Editor/Panels/HistoryPanel.hpp` | Interactive undo/redo stack backed by `EditorWorld::GetUndoHistory()` and `EditorUndoActions`. Clicking any prior entry jumps directly to that state. |
| **Console & Terminal** | `Engine/Source/Framework/Application/Include/Editor/Panels/TerminalPanel.hpp` | Live `TE_CORE_*` / `TE_CLIENT_*` output log with level filtering plus an interactive command terminal rooted at the active project directory. |
| **Plugins** | `Engine/Source/Framework/Application/Include/Editor/Panels/PluginsPanel.hpp` | Opened via **Edit -> Plugins**. Lists discovered `Shipping/` and `Experimental/` `.teplugin` manifests and toggles runtime load/unload. |
| **Editor & Project Settings** | `Engine/Source/Framework/Application/Include/Editor/Panels/SettingsPanels.hpp` | **Editor Settings** (Appearance, Gizmo/Grid, Logging, Viewport Camera) and **Project Settings** (General, Rendering, 2D Lighting, Physics, Audio, UI, Animation/IK, Gameplay Tags, Math, Network, Performance). |
| **Asset Component Hierarchy** | `Engine/Source/Framework/Application/Include/Editor/Panels/AssetComponentHierarchyPanel.hpp` | Displays child component trees inside dual-view asset editors (`UIAsset`, `Player`, `PlayerController`, `MovementMode`, `GameManager`, `SaveGame`). |

### Panel Gallery

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/Viewport.png" alt="Viewport Panel" />
    <p><strong>Viewport</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/SceneHierarchy.png" alt="Scene Hierarchy Panel" />
    <p><strong>Scene Hierarchy</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/Inspector.png" alt="Properties Inspector Panel" />
    <p><strong>Properties (Inspector)</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ContentBrowser.png" alt="Content Browser Panel" />
    <p><strong>Content Browser</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ActionHistory.png" alt="Action History Panel" />
    <p><strong>Action History</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/Terminal.png" alt="Console and Terminal Panel" />
    <p><strong>Console &amp; Terminal</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/Terminal_ConsoleLogs.png" alt="Console Logs Tab" />
    <p><strong>Console Logs</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/Terminal_TerminalShell.png" alt="Terminal Shell Tab" />
    <p><strong>Terminal Shell</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/Plugins.png" alt="Plugins Panel" />
    <p><strong>Plugins</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/EditorSettings.png" alt="Editor Settings Panel" />
    <p><strong>Editor Settings</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProjectSettings.png" alt="Project Settings Panel" />
    <p><strong>Project Settings</strong></p>
  </div>
</div>

### Profiler Panel

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel.png" alt="Profiler Panel" />
    <p><strong>Profiler</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel_Overview.png" alt="Profiler Overview" />
    <p><strong>Overview</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel_CPUProfiler.png" alt="Profiler CPU" />
    <p><strong>CPU Profiler</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel_Graphs.png" alt="Profiler Graphs" />
    <p><strong>Graphs</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel_Memory.png" alt="Profiler Memory" />
    <p><strong>Memory</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel_Rendering.png" alt="Profiler Rendering" />
    <p><strong>Rendering</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/panel/ProfilerPanel_Subsystems.png" alt="Profiler Subsystems" />
    <p><strong>Subsystems</strong></p>
  </div>
</div>

## Toolbar & Workspace Modes

The top toolbar provides:
- **Mode Selector** (`Selection Mode`, `Tilemap Painter`, plus plugin-registered modes such as `SpriteMode` from `SpriteEditorPlugin` or `SkeletalAnimationEditorMode` from `Skeletal2DPlugin`).
- **Simulation Controls**: Play, Pause, Stop, Step, and Rewind controls.
- **`{} Script`** shortcut for quick script editing.
- **VCS Status** indicator backed by `Engine/Source/Framework/VCS/` (`GitVCSProvider` and `LocalHistoryManager`).

<details>
<summary><strong>Workspace Mode Captures (Selection &amp; Tilemap Painter)</strong></summary>

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Selection_Mode.png" alt="Selection Mode" />
    <p><strong>Selection Mode</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter.png" alt="Tilemap Painter" />
    <p><strong>Tilemap Painter</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_Autotile.png" alt="Tilemap Autotile Tool" />
    <p><strong>Autotile</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_Brush.png" alt="Tilemap Brush Tool" />
    <p><strong>Brush</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_Erase.png" alt="Tilemap Erase Tool" />
    <p><strong>Erase</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_Eyedropper.png" alt="Tilemap Eyedropper Tool" />
    <p><strong>Eyedropper</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_FloodFill.png" alt="Tilemap Flood Fill Tool" />
    <p><strong>Flood Fill</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_Prop.png" alt="Tilemap Prop Tool" />
    <p><strong>Prop</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../Resources/Media/EditorScreenshots/EditorUI/mode/Tilemap_Painter_RectFill.png" alt="Tilemap Rect Fill Tool" />
    <p><strong>Rect Fill</strong></p>
  </div>
</div>

</details>

<details>
<summary><strong>Modals, VCS Dialogs &amp; Context Popups</strong></summary>

<div class="te-media-grid">
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/asset_picker.png" alt="Asset Picker" /><p><strong>Asset Picker</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/batch_import.png" alt="Batch Import" /><p><strong>Batch Import</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/create_entity.png" alt="Create Entity" /><p><strong>Create Entity</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/file_browser.png" alt="File Browser" /><p><strong>File Browser</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/import_asset.png" alt="Import Asset" /><p><strong>Import Asset</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/live_compile.png" alt="Live Compile" /><p><strong>Live Compile</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/new_cpp_class.png" alt="New C++ Class" /><p><strong>New C++ Class</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/package.png" alt="Package Game" /><p><strong>Package Game</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/rename_asset.png" alt="Rename Asset" /><p><strong>Rename Asset</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/resize_canvas.png" alt="Resize Canvas" /><p><strong>Resize Canvas</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/save.png" alt="Save Dialog" /><p><strong>Save</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/vcs.png" alt="VCS Dialog" /><p><strong>VCS</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/vcs_branches.png" alt="VCS Branches" /><p><strong>VCS Branches</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/vcs_changes.png" alt="VCS Changes" /><p><strong>VCS Changes</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/vcs_diff.png" alt="VCS Diff" /><p><strong>VCS Diff</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/vcs_history.png" alt="VCS History" /><p><strong>VCS History</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/modal/vcs_log.png" alt="VCS Log" /><p><strong>VCS Log</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/popup/add_component.png" alt="Add Component Popup" /><p><strong>Add Component</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/popup/content_browser_context.png" alt="Content Browser Context Menu" /><p><strong>Content Browser Menu</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/popup/hierarchy_context.png" alt="Hierarchy Context Menu" /><p><strong>Hierarchy Menu</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/popup/play_config.png" alt="Play Config Popup" /><p><strong>Play Config</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/popup/viewport_context.png" alt="Viewport Context Menu" /><p><strong>Viewport Menu</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/popup/viewport_options.png" alt="Viewport Options Popup" /><p><strong>Viewport Options</strong></p></div>
</div>

*Note: `new_cpp_class.png` predates the renamed `Component (Pure ECS)` and `ViewModel (ViewModelAsset)` dropdown labels.*

</details>

<details>
<summary><strong>Editor &amp; Project Settings Pages</strong></summary>

<div class="te-media-grid">
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Editor_EditorGeneralAppearance.png" alt="Editor General and Appearance" /><p><strong>Editor: General &amp; Appearance</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Editor_EditorToolingLogging.png" alt="Editor Tooling and Logging" /><p><strong>Editor: Tooling &amp; Logging</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Editor_EditorViewportCamera.png" alt="Editor Viewport Camera" /><p><strong>Editor: Viewport Camera</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Editor_EditorViewportGizmoGrid.png" alt="Editor Gizmo and Grid" /><p><strong>Editor: Gizmo &amp; Grid</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectGeneral.png" alt="Project General" /><p><strong>Project: General</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectRenderingDisplay.png" alt="Project Rendering Display" /><p><strong>Project: Rendering &amp; Display</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectRenderingLighting2D.png" alt="Project 2D Lighting" /><p><strong>Project: 2D Lighting</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectPhysics2D.png" alt="Project Physics 2D" /><p><strong>Project: Physics 2D</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectAudioMaster.png" alt="Project Audio Master" /><p><strong>Project: Audio</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectUIEngine.png" alt="Project UI Engine" /><p><strong>Project: UI Engine</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectAnimationIK.png" alt="Project Animation and IK" /><p><strong>Project: Animation &amp; IK</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectGameplayTags.png" alt="Project Gameplay Tags" /><p><strong>Project: Gameplay Tags</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectCoreMath.png" alt="Project Core Math" /><p><strong>Project: Core Math</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectNetworkMultiplayer.png" alt="Project Network Multiplayer" /><p><strong>Project: Network &amp; Multiplayer</strong></p></div>
  <div class="te-media-card"><img src="../../Resources/Media/EditorScreenshots/EditorUI/settings/Project_ProjectEnginePerformance.png" alt="Project Engine Performance" /><p><strong>Project: Performance</strong></p></div>
</div>

</details>

## Shortcuts & Undo/Redo

| Shortcut | Action |
| :--- | :--- |
| `Ctrl+Z` | Undo last entry in `EditorWorld::GetUndoHistory()` |
| `Ctrl+Y` | Redo undone entry |
| `Ctrl+S` | Save active scene or focused asset editor |
| Double-click asset | Open the asset in its registered editor descriptor |
| Right-click in Content Browser | Create `.teasset`, import raw media, or reimport source files |

### Constructing Undo Entries in C++ (`EditorUndoActions`)

TimeEngine uses zero-inheritance POD `EditorUndoEntry` factories inside `Engine/Source/Framework/Application/Include/Editor/History/EditorUndoActions.hpp`:

```cpp
#pragma once
#include "Editor/History/EditorUndoActions.hpp"

// Archetype-safe entity transform edit
EditorUndoEntry entry = EditorUndoActions::MakeEntityTransform(entityId, scene, oldTransform, newTransform);

// Other built-in factories:
// MakePropertyChange, MakeBatch, MakeEntitySnapshot, MakeReparentEntity,
// MakeCreateEntity, MakeDestroyEntity, MakeEntityHierarchy, MakeChangeAssetTexture
```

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
