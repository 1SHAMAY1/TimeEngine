# TimeEngine User Guide

Your starting point for **Designers** (editor workflows, asset authoring, plugins) and **Programmers** (headers, APIs, extension hooks).

| Project Launcher | Viewport & Scene Editor |
| :---: | :---: |
| <img src="../Resources/Media/Screenshots/Editor_ProjectLauncher.png" alt="Project Launcher" width="100%" /> | <img src="../Resources/Media/Screenshots/Editor_Viewport_Scene.png" alt="Viewport and Scene Editor" width="100%" /> |
| **2D Physics Arena** | **2D Platformer Playground** |
| <img src="../Resources/Media/Screenshots/Showcase_2D_Physics.png" alt="2D Physics Arena" width="100%" /> | <img src="../Resources/Media/Screenshots/Showcase_2D_Platformer.png" alt="2D Platformer Playground" width="100%" /> |

---

## Quick Start Path

1. **Learn the Workspace:** [Core Editor Workspace & Tools](UserGuides/CoreEditor/WorkspaceOverview.md) — panel-by-panel walkthrough, panel combination matrix, shortcuts, `Ctrl+Z`/`Ctrl+Y` history, **Edit -> Plugins**, and standalone `AssetEditorHost`.
2. **Understand Scenes & Components:** [Components & Scene Guide](UserGuides/CoreEditor/ComponentsAndScene.md) — plain-English overview of entities, components, combination recipes, and troubleshooting.
3. **Understand Assets & FAQ:** [Asset System & FAQ](UserGuides/CoreEditor/AssetSystemAndFAQ.md) — how `.teasset`, `AssetHandle`, `AssetRegistry`, and `AssetEditorRegistry` work, plus common rules & questions.
4. **Hit a Problem?** [Troubleshooting & FAQ](UserGuides/CoreEditor/TroubleshootingAndFAQ.md) — fixes for projects, viewport, physics, audio, UI, plugins, and building.
3. **Pick an Asset Editor:** Browse the 5 category hubs or jump directly into any of the **27 dedicated Asset Editor guides** below. Note that TimeEngine uses **`.teasset`** as the unified default asset extension (commit `be605362`), while legacy per-type extensions remain listed for reference.
4. **Add Optional Features:** Enable **Shipping** or **Experimental** [Plugins](#plugins-22-total) as your project grows.
5. **Understand the Engine:** [ARCHITECTURE.md](ARCHITECTURE.md) — big-picture layer diagram, time-reversal frame flow, and build pipeline.
6. **Write Gameplay Scripts:** [TScriptUserGuide.md](../Engine/Source/Runtime/Scripting/Source/TScriptUserGuide.md) — syntax and runtime bridge reference for TScript (`.teasset` with `// AssetType: TScript`).
7. **Extend the Editor:** [Asset Editor Framework & Extension API](UserGuides/AssetEditors/Framework.md) — `AssetEditor`, `DualViewAssetEditor`, `AssetEditorRegistry`, and `TE_REGISTER_ASSET_EDITOR`.

---

## Asset Editor Category Hubs (5)

| Category Hub | What It Covers |
|---|---|
| **[Framework](UserGuides/AssetEditors/Framework.md)** | Building custom Asset Editors, `DualViewAssetEditor`, registration macros, and lifecycle hooks |
| **[Visual2D](UserGuides/AssetEditors/Visual2D.md)** | Textures, sprites, sprite sheets, flipbook animations, tile sets, fonts, materials, and UI assets |
| **[Audio](UserGuides/AssetEditors/Audio.md)** | Audio clips and audio mixer buses |
| **[DataAndScripting](UserGuides/AssetEditors/DataAndScripting.md)** | Data assets, data tables, string tables, curves, user enums/structs, view models, Markdown notes, and TScript |
| **[GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md)** | Animation state machines, state trees, input contexts, players, movement modes, controllers, game managers, and save games |

---

## Core Asset Editors (27 Built-in)

> **Note:** Default asset extensions were unified to **`.teasset`** (commit `be605362`). Legacy type-specific extensions are still shown below where helpful for recognizing older project files.

### Visual2D (8)

| Asset Type | Extension(s) | Imports | Editor Mode | Dedicated Guide |
|---|---|---|---|---|
| **Texture** | `.teasset` (legacy `.tetexture`) | `.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp` | Standard (Reimport) | [TextureEditor.md](UserGuides/AssetEditors/Visual2D/TextureEditor.md) |
| **Sprite** | `.teasset` (legacy `.tesprite`) | — | Standard | [SpriteEditor.md](UserGuides/AssetEditors/Visual2D/SpriteEditor.md) |
| **SpriteSheet** | `.teasset` (legacy `.tesheet`) | — | Standard | [SpriteSheetEditor.md](UserGuides/AssetEditors/Visual2D/SpriteSheetEditor.md) |
| **FlipBookAnimation** | `.teasset` (legacy `.teflipbook`) | — | Standard | [FlipBookAnimationEditor.md](UserGuides/AssetEditors/Visual2D/FlipBookAnimationEditor.md) |
| **TileSet** | `.teasset` (legacy `.tetileset`) | — | Standard | [TileSetEditor.md](UserGuides/AssetEditors/Visual2D/TileSetEditor.md) |
| **Font** | `.teasset` (legacy `.tefont`) | `.ttf`, `.otf` | Standard (Reimport) | [FontEditor.md](UserGuides/AssetEditors/Visual2D/FontEditor.md) |
| **Material** | `.teasset` (legacy `.tematerial`) | — | Standard | [MaterialEditor.md](UserGuides/AssetEditors/Visual2D/MaterialEditor.md) |
| **UIAsset** | `.teasset` (legacy `.teui`, `.tecanvas`) | — | Dual-View | [UIAssetEditor.md](UserGuides/AssetEditors/Visual2D/UIAssetEditor.md) |

### Audio (2)

| Asset Type | Extension(s) | Imports | Editor Mode | Dedicated Guide |
|---|---|---|---|---|
| **Audio** | `.teasset` (legacy `.teaudio`) | `.wav`, `.mp3`, `.ogg`, `.flac` | Standard | [AudioEditor.md](UserGuides/AssetEditors/Audio/AudioEditor.md) |
| **AudioBus** | `.teasset` (legacy `.teaudiobus`) | — | Standard | [AudioBusEditor.md](UserGuides/AssetEditors/Audio/AudioBusEditor.md) |

### Data & Scripting (9)

| Asset Type | Extension(s) | Imports | Editor Mode | Dedicated Guide |
|---|---|---|---|---|
| **DataAsset** | `.teasset` (legacy `.tedataasset`) | — | Standard | [DataAssetEditor.md](UserGuides/AssetEditors/DataAndScripting/DataAssetEditor.md) |
| **DataTable** | `.teasset` (legacy `.tedatatable`) | `.csv` | Standard (Reimport) | [DataTableEditor.md](UserGuides/AssetEditors/DataAndScripting/DataTableEditor.md) |
| **StringTable** | `.teasset` (legacy `.testringtable`) | — | Standard | [StringTableEditor.md](UserGuides/AssetEditors/DataAndScripting/StringTableEditor.md) |
| **Curve** | `.teasset` | — | Standard | [CurveEditor.md](UserGuides/AssetEditors/DataAndScripting/CurveEditor.md) |
| **UserEnum** | `.teasset` | — | Standard | [UserEnumEditor.md](UserGuides/AssetEditors/DataAndScripting/UserEnumEditor.md) |
| **UserStruct** | `.teasset` | — | Standard | [UserStructEditor.md](UserGuides/AssetEditors/DataAndScripting/UserStructEditor.md) |
| **ViewModel** | `.teasset` | — | Standard | [ViewModelEditor.md](UserGuides/AssetEditors/DataAndScripting/ViewModelEditor.md) |
| **MarkdownAsset** | `.md`, `.markdown`, `.txt` | — | Standard | [MarkdownAssetEditor.md](UserGuides/AssetEditors/DataAndScripting/MarkdownAssetEditor.md) |
| **TScript** | `.teasset` (`// AssetType: TScript`) | — | Dual-View | [TScriptEditor.md](UserGuides/AssetEditors/DataAndScripting/TScriptEditor.md) |

### Gameplay & AI (8)

| Asset Type | Extension(s) | Imports | Editor Mode | Dedicated Guide |
|---|---|---|---|---|
| **AnimationStateMachine** | `.teasset` (legacy `.teanimstate`, `.teanimstate2d`) | — | Dual-View | [AnimationStateMachineEditor.md](UserGuides/AssetEditors/GameplayAndAI/AnimationStateMachineEditor.md) |
| **StateTreeAsset** | `.teasset` (legacy `.testatetree`) | — | Standard | [StateTreeAssetEditor.md](UserGuides/AssetEditors/GameplayAndAI/StateTreeAssetEditor.md) |
| **InputMappingContext** | `.teasset` (legacy `.teimc`, `.teinputmap`, `.teinput`) | — | Standard | [InputMappingContextEditor.md](UserGuides/AssetEditors/GameplayAndAI/InputMappingContextEditor.md) |
| **Player** | `.teasset` (legacy `.teplayer`) | — | Dual-View | [PlayerEditor.md](UserGuides/AssetEditors/GameplayAndAI/PlayerEditor.md) |
| **MovementMode** | `.teasset` (legacy `.temovemode`, logic registered in `Scene`) | — | Dual-View | [MovementModeEditor.md](UserGuides/AssetEditors/GameplayAndAI/MovementModeEditor.md) |
| **PlayerController** | `.teasset` (legacy `.tecontroller`) | — | Dual-View | [PlayerControllerEditor.md](UserGuides/AssetEditors/GameplayAndAI/PlayerControllerEditor.md) |
| **GameManager** | `.teasset` (legacy `.tegamemanager`) | — | Dual-View | [GameManagerEditor.md](UserGuides/AssetEditors/GameplayAndAI/GameManagerEditor.md) |
| **SaveGame** | `.teasset` (legacy `.tesave`) | — | Dual-View | [SaveGameEditor.md](UserGuides/AssetEditors/GameplayAndAI/SaveGameEditor.md) |

---

## Plugins (22 Total)

### Shipping Plugins (4)

> **Note:** `MaterialSystemPlugin` no longer exists under `Plugins/Shipping/` — it was moved into the core engine as [`MaterialAssetEditor.cpp`](UserGuides/AssetEditors/Visual2D/MaterialEditor.md) (`.teasset`). See [MaterialSystemPlugin.md](UserGuides/Plugins/Shipping/MaterialSystemPlugin.md) for the redirect note.

| Plugin | Status | Asset / Editor / Endpoint | Guide |
|---|---|---|---|
| **SpriteEditorPlugin** | `Shipping` | `SpriteMode` / `SpriteEditorLayer` (Pixel, Vector, Code) | [SpriteEditorPlugin](UserGuides/Plugins/Shipping/SpriteEditorPlugin.md) |
| **DialogueRunnerPlugin** | `Shipping` | Placeholder `DllMain` stub (see guide for alternatives) | [DialogueRunnerPlugin](UserGuides/Plugins/Shipping/DialogueRunnerPlugin.md) |
| **MCPPlugin** | `Shipping` | HTTP/SSE Automation Server (`http://127.0.0.1:3000`) | [MCPPlugin](UserGuides/Plugins/Shipping/MCPPlugin.md) |
| **Lighting2DPlugin** | `Shipping (Lightweight)` | `Lighting2DTypes` & Project Settings | [Lighting2DPlugin](UserGuides/Plugins/Shipping/Lighting2DPlugin.md) |

### Experimental Plugins — Active (8)

| Plugin | Status | Asset / Editor / Tools | Guide |
|---|---|---|---|
| **Skeletal2DPlugin** | `Experimental - Active` | `SkeletalAssetEditor` (`.teasset`, `// AssetType: Skeletal2D`), `SkeletalAnimationEditorMode`, Spine Import | [Skeletal2DPlugin](UserGuides/Plugins/Experimental/Skeletal2DPlugin.md) |
| **PCGPlugin** | `Experimental - Active` | `PCGAssetEditor` (`.teasset`), `PCGVolumeComponent` | [PCGPlugin](UserGuides/Plugins/Experimental/PCGPlugin.md) |
| **SoundSynthesizerPlugin** | `Experimental - Active` | `SoundAssetEditor` (`.teasset`), Virtual Piano, Baker | [SoundSynthesizerPlugin](UserGuides/Plugins/Experimental/SoundSynthesizerPlugin.md) |
| **ParticleFXPlugin** | `Experimental - Active` | `ParticleAssetEditor` (`.teasset`), `ParticleStackEditorPanel` | [ParticleFXPlugin](UserGuides/Plugins/Experimental/ParticleFXPlugin.md) |
| **GameplayTagPlugin** | `Experimental - Active` | `GameplayTagManagerLayer`, `GameplayTagComponent` | [GameplayTagPlugin](UserGuides/Plugins/Experimental/GameplayTagPlugin.md) |
| **RichTextPlugin** | `Experimental - Active` | `RichTextAssetEditor` (`.teasset`, `RichTextTable:`), `RichTextComponent` | [RichTextPlugin](UserGuides/Plugins/Experimental/RichTextPlugin.md) |
| **TextToAudioPlugin** | `Experimental - Active` | `TTSAsset` (`.teasset`), `TTSAssetEditor`, `TTSAudioComponent` (WinSAPI) | [TextToAudioPlugin](UserGuides/Plugins/Experimental/TextToAudioPlugin.md) |
| **IKPlugin** | `Experimental - Active` | `IKChain2DComponent`, `IKTarget2DComponent`, 2D/3D Solvers, MCP Tools | [IKPlugin](UserGuides/Plugins/Experimental/IKPlugin.md) |

### Experimental Plugins — Stubs & Prototypes (10)

Covered in a single table at [ExperimentalStubs.md](UserGuides/Plugins/ExperimentalStubs.md):  
`AdaptiveDifficultyPlugin`, `AdaptiveMusicPlugin`, `AnalyticsHeatmapPlugin`, `CheatDetectionPlugin`, `LLMDialoguePlugin`, `MLLevelGenPlugin`, `MotionMatchingPlugin`, `NeuralAIPlugin`, `PhysicsSurrogatePlugin`, `TextureUpscalerPlugin`.

---

## TimeEditor CLI Flags

| Flag | Description |
|---|---|
| `--project <path.teproj>` | Full path to a `.teproj` file to open directly (skipping the Project Hub). |
| `--scene <path.teasset>` | Startup scene to load after opening the project. |
| `--play`, `--pie` | Auto-start Play-in-Editor once the startup scene finishes loading. |
| `--headless` | Run with a hidden window for offscreen rendering (screenshots / video recording). |
| `-nullrhi` | Skip window and swapchain creation and exit early. |
| `--record <path.mp4>` | Record viewport frames to an MP4 file (defaults to `Saved/Recordings`). |
| `--record-fps <n>` | Target frame rate for `--record` (default: `60`). |
| `--quit-after <frames>` | Exit cleanly after rendering `<frames>` frames. |
| `--capture-ui <path.png>` | Capture a UI screenshot PNG to `<path>`. |
| `--capture-frames <n>` | Number of frames to wait before taking `--capture-ui` (default: `5`; use `60+` to skip the splash screen). |

**Example (10-second headless physics recording at 30fps):**
```powershell
.\Artifacts\Bin\Debug-windows-x86_64-v145\TimeEditor\TimeEditor.exe `
  --headless --play `
  --project "E:\TimeEngine\Resources\Templates\SampleShowcase\SampleShowcase.teproj" `
  --scene "E:\TimeEngine\Resources\Assets\Scenes\Showcase_2D_Physics.teasset" `
  --record "E:\TimeEngine\Resources\Media\Recordings\Showcase_2D_Physics.mp4" `
  --record-fps 30 --quit-after 310
```
