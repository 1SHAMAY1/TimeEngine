# Troubleshooting & Comprehensive FAQ

> **What it is:** A practical, plain-English troubleshooting guide answering the most common questions and gotchas across **Projects**, **Assets**, **Editor**, **Physics**, **Audio/UI/Scripting**, **Plugins**, and **Building TimeEngine**.

---

## 1. Project & Asset Workflow

### Q: Why do all my new assets end in `.teasset`?
TimeEngine unified default asset extensions to **`.teasset`**. Each `.teasset` stores its real asset type in its header, so `AssetEditorRegistry::ReadAssetTypeHeader` automatically opens the right editor when you double-click it. See [Asset System & FAQ](AssetSystemAndFAQ.md).

### Q: Is it safe to move or rename an asset?
Always move or rename assets inside the **Content Browser** when possible. Entities reference assets by their 64-bit **`AssetHandle`** (via `AssetRegistry`), not just raw file paths. If a reference breaks after moving files externally, re-save the registry or re-assign the asset in the **Inspector**.

### Q: My imported texture, font, or CSV changed on disk—how do I refresh it?
Right-click the `.teasset` in the **Content Browser** and select **Reimport** so TimeEngine reloads the source file while keeping the same `AssetHandle`.

### Q: What does the `*` (dirty flag) on a tab mean?
It means you have unsaved changes. Press **`Ctrl+S`** to save to disk. Remember: **`Ctrl+Z` / `Ctrl+Y` (History)** only covers in-session undo/redo (`100` commands by default) and does **not** replace saving.

---

## 2. Editor & Viewport

### Q: I closed a panel and can't find it again.
Reopen any panel from the Editor window menus (or **Edit -> Plugins** for the Plugins panel). See the panel combination matrix in [Workspace Overview](WorkspaceOverview.md).

### Q: My viewport looks completely empty.
Check three things:
1. Make sure an entity with a visual component (`SpriteComponent`, `FlipBookComponent`, `TilemapComponent`, or a shape) exists in the scene.
2. Check that its `TransformComponent` **Scale** is not `0`.
3. Check the Viewport camera position and zoom level.

### Q: Why did my edits disappear after stopping Play mode?
Stop Play mode **before** making permanent level changes. Play preview is for testing runtime behavior, physics, and time manipulation (pause/rewind/slow-motion).

---

## 3. Scene, Hierarchy & Physics

### Q: My physics crate falls straight through the floor.
The floor needs a **`StaticBody2DComponent`**. Visual components (`SpriteComponent`, `BoxComponent`, `TilemapComponent`) do **not** collide on their own.

### Q: Which 2D physics body should I use?

| Component | When to Use It |
| :--- | :--- |
| **`StaticBody2DComponent`** | Ground, walls, platforms that never move |
| **`RigidBody2DComponent`** | Crates, boulders, balls moved by gravity and forces |
| **`CharacterBody2DComponent`** | Players and enemies with direct, responsive movement |
| **`Area2DComponent`** | Coins, checkpoints, doorways, damage/trigger zones (overlap only, no blocking) |

### Q: Why isn't my trigger zone letting the player walk through?
You likely attached `StaticBody2DComponent` instead of **`Area2DComponent`**.

### Q: Why does moving a child entity seem offset?
When `TransformComponent::Parent` is non-zero, `Position`, `Rotation`, and `Scale` are **local** relative to the parent entity.

### Q: Why isn't the camera following my player?
Attach **`PlayerCameraComponent`** to the player (or as a child entity of the player) and verify it is the active camera.

---

## 4. Audio, UI & Scripting

### Q: I can't hear my 2D sound effects.
1. Make sure the emitter has **`AudioSource2DComponent`** with a valid `.teasset` audio reference.
2. Make sure there is one active **`AudioListenerComponent`** in the scene (usually on the player or camera).

### Q: My UI isn't showing on top of the game world.
Place UI widgets under a **`CanvasLayerComponent`** so they render cleanly in screen space above the scene.

### Q: Which data or scripting tool should I pick?

| Need | Best Choice |
| :--- | :--- |
| Reusable configuration struct/stats | `DataAsset` (`.teasset`) |
| Spreadsheet-style rows imported from `.csv` | `DataTable` (`.teasset`) |
| Localized text / dialogue keys | `StringTable` (`.teasset`) |
| Shared reactive UI state | `ViewModel` (`.teasset`) |
| Custom entity gameplay logic | `TScript` (`.tscript`) attached via `ScriptComponent` |

---

## 5. Plugins

### Q: What is the difference between Shipping, Experimental, and Stub plugins?
- **Shipping (4):** Real folders under `Plugins/Shipping/` (`SpriteEditorPlugin`, `MCPPlugin`, `Lighting2DPlugin`, and placeholder `DialogueRunnerPlugin` — see its guide for details).
- **Experimental — Active (8):** Under `Plugins/Experimental/` with real functionality (`Skeletal2DPlugin`, `PCGPlugin`, `SoundSynthesizerPlugin`, `ParticleFXPlugin`, `GameplayTagPlugin`, `RichTextPlugin`, `TextToAudioPlugin`, `IKPlugin`).
- **Experimental — Stubs (10):** Early prototypes documented honestly in [ExperimentalStubs.md](../Plugins/ExperimentalStubs.md).

### Q: Where did `MaterialSystemPlugin` go?
It moved into the core engine as `MaterialAssetEditor.cpp` (`.teasset`). See [MaterialEditor.md](../AssetEditors/Visual2D/MaterialEditor.md).

### Q: How do I enable or disable plugins at runtime?
Open **Edit -> Plugins**, search by name, and toggle the `.teplugin` load state. Watch the **Terminal** panel for load/unload logs.

---

## 6. Build, Tools & Contributor Rules

### Q: How do I generate project files and build?
Always use the official scripts under `Scripts/`:
- Windows MSVC: `Scripts\Windows\MSVC\GenerateProjectFiles.bat`, then `Scripts\Windows\MSVC\BuildDebug.bat`
- Tests: `Scripts\Windows\RunTests.bat` and `Scripts\Windows\RunStressTests.bat`
- Do not invoke raw `MSBuild.exe` directly, and do not modify `Premake5.lua` or `ThirdParty/` without explicit instruction.

### Q: What is `TEHT`?
**TimeEngine Header Tool** (`Tools/TEHT/`). It runs during Tier 2 of the Premake build pipeline to generate reflection metadata from engine macros (`T_REGISTER_PROPERTY` / `TEReflection`).

### Q: Why can't I use `std::`, `new`/`delete`, `ImGui`, or graphics API headers?
TimeEngine enforces standalone engine types (`TEString`, `TEArray`, `TEMap`, `TEFileSystem`), smart pointers (`CreateScope`, `CreateRef`), and strict one-way vendor isolation (`TimeGUI` -> `UIEngine`/`UIAPI` -> Backends; graphics APIs only inside `Engine/Source/Runtime/RHI/Source/<Backend>/`). Verify compliance with:
```powershell
.\ThirdParty\Premake\Windows\premake5.exe check-rules
.\ThirdParty\Premake\Windows\premake5.exe check-memory-safety
.\ThirdParty\Premake\Windows\premake5.exe check-vendor-leakage
```
