# Plugins Overview & Lifecycle

TimeEngine extends both runtime and editor features through dynamic plugins (`.teplugin` manifest + `.dll` / `.so` / `.dylib`) discovered and loaded by `PluginManager` (`Engine/Source/Runtime/Core/Include/Plugin/PluginManager.hpp`).

Plugins live in two tiers:
- **`Plugins/Shipping/`** — **4 production-tier plugins** enabled for regular workflows.
- **`Plugins/Experimental/`** — **8 active experimental plugins** documented with Experimental notices.

*(Empty prototype folders without complete runtime implementations are intentionally excluded from these docs.)*

## `.teplugin` Manifest Format

Each plugin folder contains a `<PluginName>.teplugin` manifest describing discovery metadata and tier state:

```text
Name: DialogueRunnerPlugin
Version: 1.0.0
Author: TimeEngine Team
Description: Story trees, NPC branching dialogues, quest flags, localized string substitution, and visual graph asset editor.
State: Shipping
Category: Engine
SubCategory: Dialogue
```

Plugin icons, assets, and starter scenes live inside `Plugins/<Tier>/<PluginName>/Resources/` (for example, `Plugins/Shipping/MCPPlugin/Resources/Icons/PluginIcon.png`).

## Managing Plugins in TimeEditor

1. Open **Edit -> Plugins** (`PluginsPanel.hpp`).
2. Search or filter discovered `Shipping/` and `Experimental/` plugins.
3. Toggle a plugin to load or unload its native binary at runtime.
4. Check **Console & Terminal** for load/unload logs and registered components or asset editors.

## Shadow-Copy Hot-Reload

When `PluginManager` loads a native plugin, it copies the binary to a `.hot/<Name>_<counter>.<ext>` shadow file before invoking `LoadLibraryW` (Windows) or `dlopen` (Linux/macOS):
- Rebuilding the plugin never hits an OS file lock while TimeEditor is open.
- Unloading invokes `IPlugin::OnUnload()`, `TEHT_UnregisterModule_<Name>()` (if exported), and `TEReflectionRegistry::Get().UnregisterByOwner(name)` so unloading one plugin never wipes another module's reflected types.
- Calling `PluginManager::ReloadNativePlugin(name)` cleanly swaps in the rebuilt binary.

## CLI Plugin Commands

```powershell
.\Scripts\Windows\TimeEngineCLI.bat plugin list
.\Scripts\Windows\TimeEngineCLI.bat plugin validate Plugins/Shipping/MCPPlugin/MCPPlugin.teplugin
.\Scripts\Windows\TimeEngineCLI.bat plugin enable Lighting2DPlugin
.\Scripts\Windows\TimeEngineCLI.bat plugin disable Lighting2DPlugin
.\Scripts\Windows\TimeEngineCLI.bat plugin create MyCustomPlugin
```

## Shipping Plugins (4)

| Plugin | Category | Key Features |
| :--- | :--- | :--- |
| [**SpriteEditorPlugin**](/plugins/shipping/sprite-editor) | Editor | Pixel Paint, Vector Editor, and Procedural TScript Sprite Studio (`SpriteMode`). |
| [**DialogueRunnerPlugin**](/plugins/shipping/dialogue-runner) | Dialogue | Lightweight multi-author FSM dialogue asset, runner, 3-pane editor, and `DialogueUtils` API. |
| [**Lighting2DPlugin**](/plugins/shipping/lighting-2d) | Rendering | 2D dynamic light types, shadow casters, lighting techniques, and project settings. |
| [**MCPPlugin**](/plugins/shipping/mcp) | Editor | HTTP/SSE Model Context Protocol automation server on port `3000` with 16 built-in tools. |

## Active Experimental Plugins (8)

See [Experimental Plugins](/plugins/experimental/) for `Skeletal2DPlugin`, `IKPlugin`, `ParticleFXPlugin`, `RichTextPlugin`, `PCGPlugin`, `GameplayTagPlugin`, `SoundSynthesizerPlugin`, and `TextToAudioPlugin`.
