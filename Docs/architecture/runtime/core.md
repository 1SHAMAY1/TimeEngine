# Core Runtime (`Engine/Source/Runtime/Core/`)

`Core` is the foundational runtime layer upon which every other module depends. It exposes **13 subdirectories** under `Engine/Source/Runtime/Core/Include/` plus `Log.h` and `PreRequisites.h`.

## Subsystem Breakdown

| Subdirectory | Key Headers | Responsibility |
| :--- | :--- | :--- |
| **`EngineTypes/`** | `SmartPointers.hpp`, `TEString.hpp`, `TEArray.hpp`, `TEMap.hpp`, `TESet.hpp`, `TEBitSet.hpp`, `TEOption.hpp`, `TEResult.hpp`, `TESpan.hpp`, `TEFunction.hpp`, `TEDelegate.hpp`, `TEAlgorithm.hpp`, `TENumeric.hpp`, `TEEnum.hpp`, `TEPlumbing.hpp`, `TEThreading.hpp`, `TETime.hpp` | Complete standalone replacements for standard library types, smart pointers, delegates, and numeric primitives (`TEString` stores optional `TELocalizedMeta` lazily behind `TEScope` so non-localized strings incur zero extra overhead). |
| **`Memory/`** | `TEArenaAllocator.hpp`, `TEPoolAllocator.hpp` | Deterministic linear arena and fixed-block pool allocators. |
| **`Reflection/`** | `TEReflection.hpp`, `TETypeIds.hpp` | Runtime type registry (`TEReflectionRegistry`), 64-bit FNV-1a property hashing, 1-byte `TEMemberModifiers` (public-only True-ECS reflected members with `static` tracking), `TEPropScalarTag` zero-string `ReadAt`/`WriteAt` accessors, hot/cold `TEProperty` & `TEFunctionDesc` with lazy `RareMeta`, inline `TECompiledCondition`, `TEValidatePropertySpec`/`TEValidateFunctionSpec`, `TENetAuthorityHook`, and owner-scoped unregistration. |
| **`Events/`** | `Event.h`, `ApplicationEvent.h`, `KeyEvent.h`, `MouseEvent.h` | Blocking, category-filtered event hierarchy and type-safe `EventDispatcher`. |
| **`Threading/`** | `ThreadPool.hpp`, `TaskSystem.hpp`, `TaskSystem.inl`, `Threading.hpp` | Worker thread pools and task submission queues. |
| **`Time/`** | `Timestep.hpp`, `Ticker.hpp`, `Timer.hpp`, `Instrumentor.hpp` | Frame delta wrappers, fixed-rate tickers, delayed timers, and profiling instrumentation. |
| **`Plugin/`** | `IPlugin.hpp`, `PluginManager.hpp`, `GameplayMessageBus.hpp` | Dynamic OS module loading (`LoadLibraryW` / `dlopen`), `.teplugin` parsing, `.hot/` shadow-copy hot-reload, and cross-plugin message bus. |
| **`Audio/`** | `AudioEngine.hpp`, `AudioWorld.hpp`, `AudioBusAsset.hpp`, `TEAudioClipAsset.hpp` | `miniaudio`-backed audio mixing, spatial attenuation, and bus hierarchy. |
| **`CLI/`** | `CLIRegistry.hpp`, `CLITypes.hpp`, `ICLICommand.hpp`, `ProfileCLICommand.hpp` | Declarative flag & subcommand registry shared by `TimeEditor`, `AssetEditorHost`, and `TimeEngineCLI`. |
| **`Settings/`** | `EngineSettings.hpp`, `EngineSettingsRegistry.hpp`, `Editor*Settings.hpp`, `Project*Settings.hpp` | Unified Editor (Appearance, Gizmo/Grid, Logging, Viewport Camera) and Project (General, Rendering, Physics, Audio, UI, Math, Network, Performance) settings schemas. |
| **`StateMachine/`** | `TEStateMachine.hpp` | Reusable generic state machine utility. |
| **`Utils/`** | `TEFileSystem.hpp`, `PlatformUtils.hpp` | Cross-platform file I/O, path helpers, and OS root/directory discovery. |
| **`Math/`** | Core math forwarding helpers | Bridges core types with `Engine/Source/Runtime/Math/`. |

## Event Dispatch Pipeline

```mermaid
flowchart LR
    OS["OS / GLFW Callback"] --> Ev["Event Subclass\n(KeyPressedEvent, WindowResizeEvent, ...)"]
    Ev --> Stack["LayerStack (Top -> Bottom)\nLayer::OnEvent(Event& e)"]
    Stack --> Disp["EventDispatcher::Dispatch<T>(fn)"]
    Disp --> Handled["e.m_Handled |= fn(event)\nStops propagation if consumed"]
```

Using global TimeEngine types (no `TE::` prefix):

```cpp
#pragma once
#include "Events/Event.h"
#include "Events/ApplicationEvent.h"

void OnEvent(Event &e)
{
    EventDispatcher dispatcher(e);
    dispatcher.Dispatch<WindowResizeEvent>(
        [this](WindowResizeEvent &event) -> bool
        {
            return OnWindowResize(event);
        });
}
```

If a top-priority overlay (such as the UI layer) sets `m_Handled = true`, lower game/viewport layers skip the event.

## Plugin Loading & Isolation (`PluginManager`)

`PluginManager` discovers `.teplugin` manifests across `Plugins/Shipping/`, `Plugins/Experimental/`, and `<ProjectDir>/Plugins/`:
1. Copies the native library into a unique `.hot/<Name>_<counter>.<ext>` shadow file so OS file locks never block rebuilds.
2. Resolves and invokes the plugin's factory symbol to instantiate `IPlugin`.
3. Calls `OnLoad()`, allowing the plugin to register components, asset editors, editor modes, settings panels, tests, and MCP tools.
4. On unload, invokes `OnUnload()`, calls `TEHT_UnregisterModule_<Name>()` (if exported), and calls `TEReflectionRegistry::Get().UnregisterByOwner(name)`.
