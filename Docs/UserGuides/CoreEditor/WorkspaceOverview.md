# Core Editor Workspace & Tools

> **Scope:** TimeEditor panels, undo/redo history, runtime plugin loading, settings, and standalone `AssetEditorHost`.

---

## 1. Editor Panels (`IEditorPanel`)

| Panel | Header | Designer Purpose |
|---|---|---|
| **Viewport** | `Editor/Panels/ViewportPanel.hpp` | 2D/3D scene camera, gizmos, entity selection, sticky notes, play/pause preview |
| **Scene Hierarchy** | `Editor/Panels/SceneHierarchyPanel.hpp` | Entity tree, parent/child reparenting, create/destroy entities |
| **Inspector** | `Editor/Panels/InspectorPanel.hpp` | Component & reflected property editing (`T_REGISTER_PROPERTY` / `TEReflection`) |
| **Content Browser** | `Editor/Panels/ContentBrowserPanel.hpp` | Asset browsing, drag-and-drop, right-click create/import/reimport |
| **History** | `Editor/Panels/HistoryPanel.hpp` | Visual undo/redo command timeline (click any entry to jump) |
| **Terminal** | `Editor/Panels/TerminalPanel.hpp` | Integrated engine/client log output and command console |
| **Plugins** | `Editor/Panels/PluginsPanel.hpp` | Opened via **Edit -> Plugins**; search, load/unload `.teplugin` DLLs at runtime |
| **Settings** | `Editor/Panels/SettingsPanels.hpp` | Editor Settings (Appearance, Gizmo/Grid, Logging, Viewport Camera) & Project Settings (General, Rendering, Physics, Audio, UI, Math, Network, Performance) |

---

## 2. Undo / Redo (`EditorCommandHistory`)

- **Designer:** `Ctrl+Z` (Undo), `Ctrl+Y` (Redo), or jump to any state in the **History** panel (default depth: `100` commands).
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

## 3. Standalone Asset Editor Host (`AssetEditorHost`)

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

## 4. Runtime Plugin Management

- **Designer:** Open **Edit -> Plugins** to inspect discovered `Shipping/` and `Experimental/` plugins and toggle load/unload at runtime.
- **Programmer:** Plugins are discovered from `.teplugin` descriptors via `PluginManager::Initialize()` and `PluginManager::LoadAllDiscoveredPlugins()` (`Runtime/Core/Include/Plugin/PluginManager.hpp`). Each plugin implements `IPlugin`.
