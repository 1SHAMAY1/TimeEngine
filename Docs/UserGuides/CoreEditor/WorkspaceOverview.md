# Core Editor Workspace & Tools

> **Scope:** A beginner-friendly guide to **TimeEditor** panels, layout combinations, shortcuts, undo/redo history, runtime plugin loading, settings, and the standalone `AssetEditorHost`.

All core editor panels live under `Engine/Source/Framework/Application/Include/Editor/Panels/` and implement `IEditorPanel`.

---

## 1. Panel-by-Panel Walkthrough

| Panel | Header | What It Does |
|---|---|---|
| **Viewport** | `Editor/Panels/ViewportPanel.hpp` | Your main 2D/3D scene view. Navigate the camera, select and move entities with gizmos, drop sticky notes, and toggle Play/Pause preview. |
| **Scene Hierarchy** | `Editor/Panels/SceneHierarchyPanel.hpp` | Lists every entity in the open scene as a tree. Create, delete, rename, and drag entities to parent/unparent them. |
| **Inspector** | `Editor/Panels/InspectorPanel.hpp` | Shows and edits components and reflected properties (`T_REGISTER_PROPERTY` / `TEReflection`) on the currently selected entity or asset. |
| **Content Browser** | `Editor/Panels/ContentBrowserPanel.hpp` | Browse project folders and assets, drag assets into the scene or Inspector, and right-click to create, import, or reimport files. |
| **History** | `Editor/Panels/HistoryPanel.hpp` | Visual timeline of your recent actions (undo/redo stack). Click any entry to jump straight to that state. |
| **Terminal** | `Editor/Panels/TerminalPanel.hpp` | Displays engine and game log output and lets you run console commands. |
| **Plugins** | `Editor/Panels/PluginsPanel.hpp` | Opened via **Edit -> Plugins**. Search discovered `Shipping/` and `Experimental/` `.teplugin` DLLs and toggle them loaded/unloaded at runtime. |
| **Settings** | `Editor/Panels/SettingsPanels.hpp` | Two settings views: **Editor Settings** (Appearance, Gizmo/Grid, Logging, Viewport Camera) and **Project Settings** (General, Rendering, Physics, Audio, UI, Math, Network, Performance). |
| **Asset Component Hierarchy** | `Editor/Panels/AssetComponentHierarchyPanel.hpp` | Used inside dual-view asset editors (such as UI, Player, and Controller editors) to inspect and organize child components inside an asset. |

---

## 2. Editor UI & Panel Combination Matrix

Use this quick-reference matrix to pick the best panel and mode combination for whatever you are working on:

| If You Want To... | Open These Panels | Mode / Tab Setup |
|---|---|---|
| **Build or arrange a level** | **Scene Hierarchy** (left) + **Viewport** (center) + **Inspector** (right) + **Content Browser** (bottom) | Default Scene mode; dock **Viewport** as the largest center tab |
| **Edit an entity's properties or components** | **Scene Hierarchy** + **Inspector** | Select the entity in Hierarchy (or click it in Viewport) to inspect `T_REGISTER_PROPERTY` fields |
| **Import, organize, or reimport assets** | **Content Browser** + **Inspector** | Right-click inside Content Browser to create, import, or reimport `.teasset` files |
| **Author a UI canvas or dual-view gameplay asset** | **Asset Component Hierarchy** + **Inspector** + Asset Editor Preview Tab | Open any Dual-View asset (`.teasset` for UI, Player, Controller, MovementMode, GameManager, SaveGame) |
| **Debug runtime errors or run commands** | **Viewport** + **Terminal** (bottom/side) + **Inspector** | Keep **Terminal** visible during Play preview to catch warnings and log output immediately |
| **Review or revert a batch of scene edits** | **History** + **Scene Hierarchy** + **Viewport** | Click any earlier entry in **History** (up to `100` commands) to jump straight back to that state |
| **Enable, disable, or search plugins at runtime** | **Plugins** (`Edit -> Plugins`) + **Terminal** | Filter `Shipping/` and `Experimental/` `.teplugin` DLLs; check **Terminal** for load/unload logs |
| **Configure project or editor preferences** | **Settings** (`Editor Settings` / `Project Settings`) + **Viewport** | Use **Editor Settings** for Appearance/Gizmo/Grid/Logging/Camera, and **Project Settings** for Rendering/Physics/Audio/UI/Math/Network/Performance |
| **Edit a single asset without loading the full project** | Standalone **AssetEditorHost** window | Launch `AssetEditorHost.exe --asset=...` or `--editor=...` |

---

## 3. Common Shortcuts

| Shortcut | Action |
|---|---|
| `Ctrl+Z` | Undo last editor action |
| `Ctrl+Y` | Redo undone editor action |
| `Ctrl+S` | Save the active scene or asset |
| Double-click asset | Open the asset in its registered Asset Editor |
| Right-click in Content Browser | Create, import, or reimport assets |

---

## 4. Common Mistakes to Avoid

1. **Editing during Play preview expecting changes to stick:** Always stop Play mode before making permanent scene edits unless you intentionally want to test runtime tweaks.
2. **Importing raw files instead of using the Content Browser:** Use right-click **Import** / **Reimport** so TimeEngine generates the matching `.tetexture`, `.tefont`, `.teaudio`, or `.tedatatable` asset wrapper and keeps references valid.
3. **Forgetting to save `.teproj` / scene changes:** Use `Ctrl+S` frequently; the **History** panel helps undo mistakes inside a session, not replace saving to disk.
4. **Looking for panels in `TimeEditor/Source/Editor/`:** The reusable editor panel implementations live in `Engine/Source/Framework/Application/Include/Editor/Panels/`, while `TimeEditor/Source/` holds the desktop app entry, CLI, crash handling, IPC, and `AssetEditorHost`.

---

## 5. Undo / Redo (`EditorCommandHistory`)

- **Designer:** Use `Ctrl+Z` (Undo), `Ctrl+Y` (Redo), or click any entry in the **History** panel (default depth: `100` commands).
- **Programmer:** Include `Editor/History/EditorCommandHistory.hpp` and implement `IEditorCommand`:

```cpp
class MyCommand : public IEditorCommand {
public:
    void Execute() override { /* apply */ }
    void Undo() override { /* revert */ }
    TEString GetName() const override { return "My Action"; }
};

EditorCommandHistory::Get().ExecuteCommand(CreateRef<MyCommand>());
```

Built-in commands (`Editor/History/Commands/`): `CreateEntityCommand`, `DestroyEntityCommand`, `EntityHierarchyCommand`, `EntityTransformCommand`, `PropertyChangeCommand`, `ChangeAssetTextureCommand`.

---

## 6. Standalone Asset Editor Host (`AssetEditorHost`)

Launch any registered asset editor without opening a full project (`TimeEditor/Source/Tools/AssetEditorHost/Main.cpp`):

```powershell
# Open the visual Asset Editor Studio catalog
.\Artifacts\Bin\Debug-windows-x86_64-v145\AssetEditorHost.exe

# Open a specific asset file
.\Artifacts\Bin\Debug-windows-x86_64-v145\AssetEditorHost.exe --asset=Assets/Hero.tesprite

# Open a new scratch tab for a registered editor type
.\Artifacts\Bin\Debug-windows-x86_64-v145\AssetEditorHost.exe --editor=MaterialAsset
```

---

## 7. Runtime Plugin Management

- **Designer:** Open **Edit -> Plugins** to inspect discovered `Shipping/` and `Experimental/` plugins and toggle load/unload at runtime.
- **Programmer:** Plugins are discovered from `.teplugin` descriptors via `PluginManager::Initialize()` and `PluginManager::LoadAllDiscoveredPlugins()` (`Runtime/Core/Include/Plugin/PluginManager.hpp`). Each plugin implements `IPlugin`.
