# Asset Editor Reference

TimeEngine registers **32 built-in Asset Editor descriptors** across `Engine/Source/Framework/Application/Source/Editor/` (plus `Source/Editor/Panels/` and `Source/Editor/Traits/AssetEditorTraits.cpp`) using `TE_REGISTER_ASSET_EDITOR_EXT(...)`. Asset editors are strictly UI tools operating on pure-ECS `AssetWorld` handles (`EditorTab::LoadedAssetHandle`) with canonical `AssetTypeRegistry` type names. All newly created assets use the unified **`.teasset`** format (see [Assets & `.teasset` Pipeline](/manual/assets-and-teasset)).

Dual-view editors derive from `DualViewAssetEditor` and let you switch cleanly between **Code View** and the **Visual Node Graph View** (with live variables, syntax validation output log, and Class Defaults).

## Visual 2D (11 Registered Editors)

| Registered Class | Asset Type / Imports | Mode | Guide |
| :--- | :--- | :--- | :--- |
| `TextureAssetEditor` | Texture (`.png`, `.jpg`, `.jpeg`, `.tga`, `.bmp`) | Standard (Reimport) | [Visual 2D](/reference/asset-editors/visual-2d#texture) |
| `SpriteAssetEditor` | Sprite | Standard | [Visual 2D](/reference/asset-editors/visual-2d#sprite) |
| `SpriteSheetAssetEditor` | SpriteSheet | Standard | [Visual 2D](/reference/asset-editors/visual-2d#sprite-sheet) |
| `FlipBookAssetEditor` | FlipBookAnimation | Standard | [Visual 2D](/reference/asset-editors/visual-2d#flipbook-animation) |
| `TileSetAssetEditor` | TileSet | Standard | [Visual 2D](/reference/asset-editors/visual-2d#tileset) |
| `FontAssetEditor` | Font (`.ttf`, `.otf`) | Standard (Reimport) | [Visual 2D](/reference/asset-editors/visual-2d#font) |
| `MaterialAssetEditor` | Material | Dual-View (Code + Graph) | [Visual 2D](/reference/asset-editors/visual-2d#materials-4-editors) |
| `MaterialModuleAssetEditor` | MaterialModule | Dual-View (Code + Graph) | [Visual 2D](/reference/asset-editors/visual-2d#materials-4-editors) |
| `MaterialInstanceAssetEditor` | MaterialInstance | Standard | [Visual 2D](/reference/asset-editors/visual-2d#materials-4-editors) |
| `MaterialParamCollectionAssetEditor` | MaterialParamCollection | Standard | [Visual 2D](/reference/asset-editors/visual-2d#materials-4-editors) |
| `UIAssetEditor` | UIAsset | Dual-View (Code + Graph) | [Visual 2D](/reference/asset-editors/visual-2d#ui-asset) |

## Audio (2 Registered Editors)

| Registered Class | Asset Type / Imports | Mode | Guide |
| :--- | :--- | :--- | :--- |
| `AudioAssetEditor` | Audio (`.wav`, `.mp3`, `.ogg`, `.flac`) | Standard | [Audio](/reference/asset-editors/audio#audio-editor) |
| `AudioBusAssetEditor` | AudioBus | Standard | [Audio](/reference/asset-editors/audio#audio-bus-editor) |

## Data & Scripting (11 Registered Editors)

| Registered Class | Asset Type / Imports | Mode | Guide |
| :--- | :--- | :--- | :--- |
| `DataAssetEditor` | DataAsset | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#data-asset) |
| `DataTableAssetEditor` | DataTable (`.csv`) | Standard (Reimport) | [Data & Scripting](/reference/asset-editors/data-and-scripting#data-table) |
| `StringTableAssetEditor` | StringTable | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#string-table) |
| `CurveFloatAssetEditor` | CurveFloat | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#curves-3-editors) |
| `CurveVectorAssetEditor` | CurveVector | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#curves-3-editors) |
| `CurveColorAssetEditor` | CurveColor | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#curves-3-editors) |
| `UserEnumAssetEditor` | UserEnum | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#user-enum--user-struct) |
| `UserStructAssetEditor` | UserStruct | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#user-enum--user-struct) |
| `ViewModelAssetEditor` | ViewModel | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#viewmodel) |
| `MarkdownAssetEditor` | MarkdownAsset (`.md`, `.markdown`, `.txt`) | Standard | [Data & Scripting](/reference/asset-editors/data-and-scripting#markdown-asset) |
| `TScriptAssetEditor` | TScript (`// AssetType: TScript`) | Dual-View (Code + Graph) | [Data & Scripting](/reference/asset-editors/data-and-scripting#tscript) |

## Gameplay & AI (8 Registered Editors)

| Registered Class | Asset Type | Mode | Guide |
| :--- | :--- | :--- | :--- |
| `AnimationStateMachineAssetEditor` | AnimationStateMachine | Dual-View (Code + Graph) | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#animation-state-machine) |
| `StateTreeAssetEditor` | StateTreeAsset | Standard | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#state-tree) |
| `InputMappingContextAssetEditor` | InputMappingContext | Standard | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#input-mapping-context) |
| `PlayerAssetEditor` | Player | Dual-View (Code + Graph) | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#player) |
| `MovementModeAssetEditor` | MovementMode | Dual-View (Code + Graph) | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#movement-mode) |
| `PlayerControllerAssetEditor` | PlayerController | Dual-View (Code + Graph) | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#player-controller) |
| `GameManagerAssetEditor` | GameManager | Dual-View (Code + Graph) | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#game-manager) |
| `SaveGameAssetEditor` | SaveGame | Standard | [Gameplay & AI](/reference/asset-editors/gameplay-and-ai#save-game) |

> **Plugin Asset Editors:** Enabled plugins register additional editors dynamically (for example `DialogueAssetEditor`, `SkeletalAssetEditor`, `PCGAssetEditor`, `ParticleFXAssetEditor`, `RichTextAssetEditor`, `SoundSynthAssetEditor`, and `TTSAssetEditor`). See [Plugins](/plugins/).
