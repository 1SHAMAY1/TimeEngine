# Asset Editor Framework & Extension API

> **Audience:** Engine & plugin programmers extending TimeEditor with custom asset editors, importers, or Dual-View (Code + Graph + Viewport) editors.

---

## 1. Core Classes

| Class | Header (`Engine/Source/Framework/Application/Include/`) | Role |
|---|---|---|
| `AssetEditor` | `AssetEditor.hpp` | Base class for all asset editors (UI rendering, saving, templates, import hooks) |
| `DualViewAssetEditor` | `DualViewAssetEditor.hpp` | Extends `AssetEditor` with synchronized **Code (`UICodeEdit`)**, **Node Graph (`NodeCanvas`)**, and optional **Live Viewport** |
| `AssetEditorRegistry` | `AssetEditorRegistry.hpp` | Global thread-safe registry mapping asset types/extensions to editors and managing open `EditorTab`s |

---

## 2. Creating a Custom Asset Editor

```cpp
#pragma once
#include "AssetEditor.hpp"
#include "AssetEditorRegistry.hpp"

class MyAssetEditor : public AssetEditor
{
public:
    TEString GetAssetType() const override { return "MyAsset"; }
    TEString GetAssetExtension() const override { return ".temyasset"; }
    TEArray<TEString> GetSupportedExtensions() const override { return {".temyasset"}; }
    TEString GetAssetCategory() const override { return "Gameplay"; }
    TEString GetAssetDescription() const override { return "Custom gameplay data asset"; }

    TEString CreateDefaultTemplate(const TEString &name) const override { return "name: " + name + "\n"; }
    void DrawEditor(EditorTab &tab) override { /* TimeGUI widgets */ }
    bool SaveTab(EditorTab &tab) override { /* serialize & return true */ return true; }
};

// Auto-registers on static init (works in Engine and Plugins)
TE_REGISTER_ASSET_EDITOR(MyAssetEditor);
```

### Decentralized Import & Reimport Hooks
Override these on `AssetEditor` to plug directly into Content Browser import/batch-import dialogs:
- `CanImportExtension(sourceExt)` & `GetSupportedImportExtensions()`
- `GetImportTargetExtension(sourceExt)`
- `OnInitImportConfig(AssetImportConfig &config)` & `DrawImportSettings(AssetImportConfig &config)`
- `SupportsReimport()`

---

## 3. Using `DualViewAssetEditor`

View modes (`DualEditorViewMode`): `Split`, `CodeOnly`, `GraphOnly`, `ViewportOnly`.

Key overrides when subclassing `DualViewAssetEditor(bool hasViewport = false)`:
- `OnGraphToScript(Graph &graph, TEString &outScript)` — serialize visual graph to DSL/TScript
- `OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)` — parse code back to graph
- `OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics)` — live code diagnostics
- `OnDrawViewport(EditorTab &tab, const TEVector2 &size)` — live preview pane (when `hasViewport = true`)
- `OnDrawVarEdit(EditorTab &tab)` — right-hand variable/property inspector
- `LoadTwoSectionAsset(...)` / `SaveTwoSectionAsset(...)` — built-in helper for combined script + graph files

---

## 4. Opening, Saving & Dirty State

```cpp
AssetEditorRegistry::OpenAsset("Assets/Hero.tesprite");
AssetEditorRegistry::MarkAssetDirty("Assets/Hero.tesprite", true);
AssetEditorRegistry::OpenAssetPicker("Assets/");
AssetEditorRegistry::OpenImportDialog("Assets/Textures/");
```

- **Save shortcut:** `Ctrl+S` saves the active tab via `EditorSaveManager` / `AssetEditor::SaveTab`.
