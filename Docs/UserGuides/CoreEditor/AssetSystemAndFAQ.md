# Asset System, Architecture Concepts & FAQ

> **What it is:** A plain-English guide to how **TimeEngine** stores, identifies, edits, and protects assets—plus answers to the most common beginner and contributor questions.

---

## 1. How Assets Work

An **Asset** is any reusable resource in your game (a sprite, texture, audio clip, font, curve, material, data table, UI canvas, player template, or script).

- **`Asset`:** The base class for all engine assets. It defines virtual hooks for loading, saving, and describing asset metadata.
- **`ISavable`:** The common saving interface so assets and scenes can serialize cleanly to disk.
- **`AssetHandle`:** A 64-bit unique ID assigned to every asset. Entities and other assets reference the handle instead of fragile raw file paths, so moving or renaming a file doesn't break your game.
- **`AssetRegistry`:** The project's master phonebook mapping each `AssetHandle` to its file path, type, and metadata. You can query it by handle, path, or type (`AssetRegistry::GetAssetsByType`).
- **`TEAssetPtr<T>`:** A typed smart reference to an asset by handle (safe to serialize and inspect in the Editor).
- **`TEClassPtr<T>` / `TESubclassOf`:** A typed reference to a reflected class (for example, choosing which `MovementMode` or `PlayerController` class to spawn).

---

## 2. Why Everything Is `.teasset` (and How TimeEngine Tells Them Apart)

TimeEngine unified default asset extensions to **`.teasset`** (commit `be605362`).

Instead of inventing dozens of separate file extensions, each `.teasset` file carries its **asset type in its header**:
1. When you double-click a `.teasset` file in the **Content Browser**, **`AssetEditorRegistry::ReadAssetTypeHeader(...)`** reads the type tag from the file header.
2. **`AssetEditorRegistry::GetEditorForPath(...)`** matches that type to the right registered editor (for example, `TextureEditor`, `SpriteEditor`, `MaterialEditor`, or `CurveEditor`).
3. At runtime and in editor dropdowns, **`AssetRegistry::GetAssetsByType(...)`** filters assets by their actual type—even though they all share the `.teasset` extension.

> **Plain-English benefit:** One consistent extension makes file association, asset browsing, renaming, and tooling simpler while keeping strong type safety inside the engine.

---

## 3. How Asset Editors & Abstractions Work

All 27 built-in Asset Editors follow the same clean framework:

- **`AssetEditor`:** Base class for standard single-view asset editors (properties, preview, Save/Reimport hooks).
- **`DualViewAssetEditor`:** Base class for editors that combine a live preview/canvas with a component hierarchy and inspector (used by `UIAsset`, `Player`, `MovementMode`, `PlayerController`, `GameManager`, `SaveGame`, `AnimationStateMachine`, and `TScript`).
- **`AssetEditorRegistry`:** Central registry that maps asset types and paths to editor factories.
- **`TE_REGISTER_ASSET_EDITOR`:** One-line registration macro that plugs a new editor into both `TimeEditor` and the standalone `AssetEditorHost`.

For building your own custom Asset Editor, see [Asset Editor Framework & Extension API](../AssetEditors/Framework.md).

---

## 4. How Metadata Is Stored

- **Inside the Asset:** Virtual overrides on `Asset` describe the asset's type, display name, and serializable properties.
- **In the `.teasset` Header:** Stores the asset type header so `AssetEditorRegistry::ReadAssetTypeHeader` can identify it without loading the entire file.
- **In `AssetRegistry`:** Caches `AssetHandle` ↔ path ↔ type mappings and saves/loads the registry alongside your project (`.teproj`).

---

## 5. Common Doubts & FAQ

### Q: Why does TimeEngine use `TEString`, `TEArray`, `TEMap` instead of `std::string`, `std::vector`?
TimeEngine enforces **100% standalone engine types** (`AGENTS.md`). Using `TEString`, `TEArray<T>`, `TEMap<K, V>`, `TESet<T>`, `TEOption<T>`, `TEResult<T, E>`, `TEVector`, `TEMatrix4`, and `TEFileSystem` keeps memory behavior, ABI boundaries, and serialization consistent across Windows, Linux, and macOS.

### Q: Why can't I use `new` and `delete`?
Raw owning pointers are forbidden to prevent leaks and double-frees. Always use **`TEScope<T>`** (`CreateScope<T>`), **`TERef<T>`** (`CreateRef<T>`), and **`TEWeakRef<T>`**.

### Q: Why can't I include `ImGui`, `ForgeUI`, Vulkan, OpenGL, or DirectX headers in gameplay/editor code?
TimeEngine enforces **strict one-way vendor isolation**:
- Graphics APIs stay inside `Engine/Source/Runtime/RHI/Source/<Backend>/`.
- UI vendor libraries (`ImGui`, `ForgeUI`) stay inside `Engine/Source/Runtime/UI/` backends. Client and editor code must go through **`TimeGUI`** -> `UIEngine`/`UIAPI` -> Backends.

### Q: Where should `#include` directives go?
Every header must start with **`#pragma once`**, and all `#include` directives must sit at the **very top** of the file—never between class declarations or at the bottom.

### Q: Should I edit `Premake5.lua`, build batch scripts, or `ThirdParty/`?
No—never make unsolicited changes to `Premake5.lua`, Premake rule scripts, build scripts, or `ThirdParty/` unless explicitly asked.

### Q: How should I use Git when contributing or working with agents?
- Make small **local `git commit`s** so changes are easy to roll back.
- **Never run `git push` autonomously**—wait until explicitly instructed, and keep commits clean and atomic.
- Always delete any temporary scratch scripts when finished and never commit them.

### Q: Where do I double-check project rules?
Run the engine's built-in Premake rule checks:
```powershell
.\ThirdParty\Premake\Windows\premake5.exe check-rules
.\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
.\ThirdParty\Premake\Windows\premake5.exe check-vendor-leakage
```
