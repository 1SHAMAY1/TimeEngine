# Core CLI Registry Architecture (`Engine/Source/Runtime/Core/Include/CLI`)

The **Core CLI Registry** provides a single, decentralized, OOP command and flag system shared across **all** TimeEngine executables (`TimeEngineCLI`, `TimeEditor`, `AssetEditorHost`, and game runtimes).

> [!NOTE]
> In short, `CLIRegistry` eliminates hardcoded `if/else` flag switches and plugin DLL lookups from every `Main.cpp`. Engine modules, editor tools, and plugins self-register commands (`ICLICommand`) and custom startup flags (`CLIFlagDesc` + callback) for any target executable via `ECLITargetApp`.

---

## Key Files

| File | Responsibility |
|---|---|
| `CLITypes.hpp` | `ECLITargetApp` bitmask (`CLI`, `Editor`, `AssetHost`, `Runtime`, `All`), `ECLIFlagType` (`Bool`, `Int`, `Float`, `String`, `StringList`), `ECLIExitCode`, `CLIFlagDesc`, `CLIParsedArgs`. |
| `ICLICommand.hpp` | Abstract interface for subcommands (`GetName()`, `GetCategory()`, `GetSummary()`, `GetTargetMask()`, `GetFlags()`, `Execute()`). |
| `CLIRegistry.hpp/.cpp` | `TE_API` singleton managing command registration/dispatch, custom flag registration/callbacks, `RegisterCommonFlags()`, `argc/argv` parsing (`--k v`, `--k=v`, `-k`, repeatable flags), and auto-generated `--help` output. |

---

## Target App Bitmask (`ECLITargetApp`)

| Flag | Executable / Scope |
|---|---|
| `ECLITargetApp::CLI` | `TimeEngineCLI.exe` headless subcommands and flags |
| `ECLITargetApp::Editor` | `TimeEditor.exe` launch flags (including plugin-added flags) |
| `ECLITargetApp::AssetHost` | `AssetEditorHost.exe` launch flags |
| `ECLITargetApp::Runtime` | Shipped game executables (`LaunchArgs`) |
| `ECLITargetApp::All` | Shared flags across every executable (`--help`/`-h`, `--api`, `--ui` via `RegisterCommonFlags()`) |

---

## Extending From Any Plugin or Module

### 1. Registering a Custom Flag (Zero Edits to `Main.cpp`)
```cpp
CLIRegistry::Get().RegisterFlag(
    {"my-flag", "m", "Custom plugin flag description", "", ECLIFlagType::String,
     TECast<uint32>(ECLITargetApp::Editor)},
    [](const CLIParsedArgs &args, const TEString &value) {
        // Executed via InvokeFlagHandlers() after PluginManager::LoadAllDiscoveredPlugins()
    });
```

### 2. Registering a CLI Subcommand (`ICLICommand`)
```cpp
// In IPlugin::OnLoad():
CLIRegistry::Get().RegisterCommand(CreateScope<MyPluginCLICommand>());

// In IPlugin::OnUnload():
CLIRegistry::Get().UnregisterCommand("my-cmd");
```

`TimeEngineCLI` loads discovered plugins via `PluginManager::LoadAllDiscoveredPlugins()` and dispatches matching commands through `CLIRegistry::Get().Dispatch(...)` with no hardcoded plugin paths.

---

## Related Documentation

- [TimeEditor Source Architecture](../../../../../TimeEditor/Source/ARCHITECTURE.md)
- [SpriteEditorPlugin Architecture](../../../../../Plugins/Shipping/SpriteEditorPlugin/ARCHITECTURE.md)
- [Plugin Architecture](../Plugin/ARCHITECTURE.md)
