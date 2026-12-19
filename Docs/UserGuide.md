# TimeEngine User Guide

Concise reference for **Designers** (editor workflows, asset authoring, plugins) and **Programmers** (headers, APIs, extension hooks).

---

## Quick Start

- **Editor Workspace & Panels:** [Core Editor Workspace & Tools](UserGuides/CoreEditor/WorkspaceOverview.md) — panels, `Ctrl+Z`/`Ctrl+Y` history, **Edit -> Plugins**, and standalone `AssetEditorHost`.
- **Extending Asset Editors:** [Asset Editor Framework & Extension API](UserGuides/AssetEditors/Framework.md) — `AssetEditor`, `DualViewAssetEditor`, `AssetEditorRegistry`, `TE_REGISTER_ASSET_EDITOR`.
- **TScript Language Reference:** [TScriptUserGuide.md](../Engine/Source/Runtime/Scripting/Source/TScriptUserGuide.md)
- **Architecture & Roadmap:** [ARCHITECTURE.md](ARCHITECTURE.md) | [ROADMAP.md](ROADMAP.md)

---

## Core Asset Editors (22 Built-in)

| Asset Type | Extension(s) | Imports | Editor Mode | Guide |
|---|---|---|---|---|
| **Texture** | `.tetexture` | `.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp` | Standard (Reimport) | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **Sprite** | `.tesprite` | — | Standard | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **SpriteSheet** | `.tesheet` | — | Standard | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **FlipBookAnimation** | `.teflipbook` | — | Standard | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **TileSet** | `.tetileset` | — | Standard | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **Font** | `.tefont` | `.ttf`, `.otf` | Standard (Reimport) | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **UIAsset** | `.teui`, `.tecanvas` | — | Dual-View | [Visual2D](UserGuides/AssetEditors/Visual2D.md) |
| **Audio** | `.teaudio` | `.wav`, `.mp3`, `.ogg`, `.flac` | Standard | [Audio](UserGuides/AssetEditors/Audio.md) |
| **AudioBus** | `.teaudiobus` | — | Standard | [Audio](UserGuides/AssetEditors/Audio.md) |
| **DataAsset** | `.tedataasset` | — | Standard | [DataAndScripting](UserGuides/AssetEditors/DataAndScripting.md) |
| **DataTable** | `.tedatatable` | `.csv` | Standard (Reimport) | [DataAndScripting](UserGuides/AssetEditors/DataAndScripting.md) |
| **StringTable** | `.testringtable` | — | Standard | [DataAndScripting](UserGuides/AssetEditors/DataAndScripting.md) |
| **MarkdownAsset** | `.md`, `.markdown`, `.txt` | — | Standard | [DataAndScripting](UserGuides/AssetEditors/DataAndScripting.md) |
| **TScript** | `.tscript` | — | Dual-View | [DataAndScripting](UserGuides/AssetEditors/DataAndScripting.md) |
| **AnimationStateMachine** | `.teanimstate`, `.teanimstate2d` | — | Dual-View | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **StateTreeAsset** | `.testatetree` | — | Standard | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **InputMappingContext** | `.teimc`, `.teinputmap`, `.teinput` | — | Standard | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **Player** | `.teplayer` | — | Dual-View | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **MovementMode** | `.temovemode` | — | Dual-View | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **PlayerController** | `.tecontroller` | — | Dual-View | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **GameManager** | `.tegamemanager` | — | Dual-View | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |
| **SaveGame** | `.tesave` | — | Dual-View | [GameplayAndAI](UserGuides/AssetEditors/GameplayAndAI.md) |

---

## Plugins (23 Total)

### Shipping Plugins (5)

| Plugin | Status | Asset / Editor / Endpoint | Guide |
|---|---|---|---|
| **SpriteEditorPlugin** | `Shipping` | `SpriteMode` / `SpriteEditorLayer` (Pixel, Vector, Code) | [SpriteEditorPlugin](UserGuides/Plugins/Shipping/SpriteEditorPlugin.md) |
| **DialogueRunnerPlugin** | `Shipping` | `DialogueAssetEditor` (`.tedialogue`), Live Simulator | [DialogueRunnerPlugin](UserGuides/Plugins/Shipping/DialogueRunnerPlugin.md) |
| **MaterialSystemPlugin** | `Shipping` | `MaterialAssetEditor` (`.tematerial`), `MaterialInstanceEditor` (`.tematinst`) | [MaterialSystemPlugin](UserGuides/Plugins/Shipping/MaterialSystemPlugin.md) |
| **MCPPlugin** | `Shipping` | HTTP/SSE Automation Server (`http://127.0.0.1:3000`) | [MCPPlugin](UserGuides/Plugins/Shipping/MCPPlugin.md) |
| **Lighting2DPlugin** | `Shipping (Lightweight)` | `Lighting2DTypes` & Project Settings | [Lighting2DPlugin](UserGuides/Plugins/Shipping/Lighting2DPlugin.md) |

### Experimental Plugins — Active (8)

| Plugin | Status | Asset / Editor / Tools | Guide |
|---|---|---|---|
| **Skeletal2DPlugin** | `Experimental - Active` | `SkeletalAssetEditor` (`.teskeleton`), `SkeletalAnimationEditorMode`, Spine Import | [Skeletal2DPlugin](UserGuides/Plugins/Experimental/Skeletal2DPlugin.md) |
| **PCGPlugin** | `Experimental - Active` | `PCGAssetEditor` (`.tepcg`), `PCGVolumeComponent` | [PCGPlugin](UserGuides/Plugins/Experimental/PCGPlugin.md) |
| **SoundSynthesizerPlugin** | `Experimental - Active` | `SoundAssetEditor` (`.tesoundgraph`, `.tesynth`), Virtual Piano, Baker | [SoundSynthesizerPlugin](UserGuides/Plugins/Experimental/SoundSynthesizerPlugin.md) |
| **ParticleFXPlugin** | `Experimental - Active` | `ParticleAssetEditor` (`.teparticle`), `ParticleStackEditorPanel` | [ParticleFXPlugin](UserGuides/Plugins/Experimental/ParticleFXPlugin.md) |
| **GameplayTagPlugin** | `Experimental - Active` | `GameplayTagManagerLayer`, `GameplayTagComponent` | [GameplayTagPlugin](UserGuides/Plugins/Experimental/GameplayTagPlugin.md) |
| **RichTextPlugin** | `Experimental - Active` | `RichTextAssetEditor` (`.terichtext`), `RichTextComponent` | [RichTextPlugin](UserGuides/Plugins/Experimental/RichTextPlugin.md) |
| **TextToAudioPlugin** | `Experimental - Active` | `TTSAssetEditor` (`.tetts`), `TTSAudioComponent` (WinSAPI) | [TextToAudioPlugin](UserGuides/Plugins/Experimental/TextToAudioPlugin.md) |
| **IKPlugin** | `Experimental - Active` | `IKChain2DComponent`, `IKTarget2DComponent`, 2D/3D Solvers, MCP Tools | [IKPlugin](UserGuides/Plugins/Experimental/IKPlugin.md) |

### Experimental Plugins — Stubs & Prototypes (10)

Covered in a single table at [ExperimentalStubs.md](UserGuides/Plugins/ExperimentalStubs.md):  
`AdaptiveDifficultyPlugin`, `AdaptiveMusicPlugin`, `AnalyticsHeatmapPlugin`, `CheatDetectionPlugin`, `LLMDialoguePlugin`, `MLLevelGenPlugin`, `MotionMatchingPlugin`, `NeuralAIPlugin`, `PhysicsSurrogatePlugin`, `TextureUpscalerPlugin`.
