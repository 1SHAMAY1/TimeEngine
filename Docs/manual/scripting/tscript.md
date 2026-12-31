# TScript Language Guide

**TScript** (`Engine/Source/Runtime/Scripting/`) is TimeEngine's native, zero-dependency scripting language. It follows TimeEngine's True-ECS model—public flat data with `TE_PROPERTY` reflection and stateless handlers—using concise, indentation- and brace-friendly gameplay scripting.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/TScript.png" alt="TScript Editor Code View" />
    <p><strong>TScript Code View</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/TScript_Graph.png" alt="TScript Editor Graph View" />
    <p><strong>TScript Visual Graph View</strong> — Event nodes, variables, syntax validation, and Class Defaults.</p>
  </div>
</div>

## File Format & Asset Header

TScript files use the unified `.teasset` extension and declare their asset type on Line 1 with `// AssetType: TScript`:

```tscript
// AssetType: TScript
class PlatformerController2D

    TE_PROPERTY(float, move_speed, 8.0)
    TE_PROPERTY(float, jump_force, 14.5)
    TE_PROPERTY(float, gravity, -28.0)
    TE_PROPERTY(bool, enable_double_jump, true)

    float m_vel_y = 0.0
    bool m_grounded = false
    int m_jumps_used = 0

    on_ready() {
        TE_CORE_INFO("PlatformerController2D initialized.")
    }

    on_update(float dt) {
        if (!m_grounded) {
            m_vel_y += gravity * dt
        }
        transform.position.y += m_vel_y * dt
    }

    on_collision(other) {
        m_grounded = true
        m_vel_y = 0.0
        m_jumps_used = 0
    }
```

Browse ten production starter scripts in `Resources/Scripts/` (covering platformer/top-down controllers, smooth camera follow, collectibles, health, bounce pads, patrol AI, lighting pulse, and audio triggers).

## Property Registration (`TE_PROPERTY`)

Expose script fields to the **Properties** panel, scene serialization, and C++ header generation (`TScriptHeaderGen`) using `TE_PROPERTY(Type, Name, DefaultValue)`:

```tscript
TE_PROPERTY(float, move_speed, 250.0)
TE_PROPERTY(int, max_ammo, 30)
TE_PROPERTY(bool, loop_animation, true)
TE_PROPERTY(string, default_state, "Idle")
TE_PROPERTY(TEVector2, spawn_point, {0.0, 0.0})
```

## Public-Only True-ECS Model

In TimeEngine's True-ECS architecture, reflected script data and handlers are always public (`public:` is accepted as an optional region label). `private:` and `protected:` regions are rejected by `TScriptParser` with a diagnostic—keep per-call temporary state in function local variables (`var tmp = ...`) instead.

## Built-in Context Identifiers

| Identifier | Description |
| :--- | :--- |
| `self` | The current TScript / bound reflected object instance. Call `self.Method(...)` to invoke local or reflected methods. |
| `transform` | Direct accessor for the bound entity's `TransformComponent` (e.g., `transform.position.x`, `transform.position.y`). |
| `IsA(typeName)` | Checks runtime inheritance against reflected base classes (`TScriptInterpreter::IsA`). |

## Lifecycle Callbacks

`TScriptInterpreter` (`Engine/Source/Runtime/Scripting/Include/TScriptInterpreter.hpp`) dispatches the following lifecycle events automatically when declared on a script class:

| Event | Signature | When Dispatched |
| :--- | :--- | :--- |
| `on_ready` | `on_ready()` | Entity initialization when Play mode begins or the entity spawns. |
| `on_update` | `on_update(float dt)` | Every simulation tick with delta time in seconds. |
| `on_collision` | `on_collision(other)` | Physics / collider overlap with another entity ID. |
| `on_input` | `on_input(bindings)` | Active frame `InputActionBinding` list (`actionName`, `isTriggered`, `axisValue`). |
| `on_action` | `on_action(actionName, axisValue)` | Direct trigger for a named `InputAction`. |
| `on_timer` | `on_timer(string name)` | Expiration of a named `TimerComponent` entry. |
| `on_destroy` | `on_destroy()` | Entity teardown or Play mode exit. |

## Control Flow & Concurrency

The TScript AST (`Engine/Source/Runtime/Scripting/Include/TScriptAST.hpp`) and interpreter support:
- Conditionals: `if (...) { ... } else { ... }` and `switch` / `case`
- Loops: `while (...)`, C-style `for (...)`, and range-based `for`
- Operators: arithmetic (`+`, `-`, `*`, `/`), comparisons (`==`, `!=`, `<`, `>`, `<=`, `>=`), logical (`&&`, `||`, `!` / `not`)
- `parallel` blocks: executes independent branches via an internal `ThreadPool` with static write-conflict checking (`CollectAssignedVars`) and a deterministic sequential fallback (`SetForceSequentialParallel(true)`).

## Calling Reflected C++ Functions & Libraries

Any global function or static `TFunctionLibrary` method registered in `TEReflectionRegistry` (including logging helpers `TE_CORE_INFO`, `TE_CORE_WARN`, `TE_CORE_ERROR`, math helpers `min`, `max`, `abs`, `sqrt`, `lerp`, and plugin libraries such as `DialogueFunctionLibrary` or `IKGameplayLib`) can be called directly:

```tscript
// Global reflected call
TE_CORE_INFO("Distance: " + sqrt(dx * dx + dy * dy))

// Static class / TFunctionLibrary call
DialogueFunctionLibrary.BroadcastDialogueEvent("Quest", "Started")
```

## Headless Syntax Validation

Validate one script or an entire folder without launching the editor:

```powershell
.\Scripts\Windows\TimeEngineCLI.bat tscript check Resources/Scripts
.\Scripts\Windows\TimeEngineCLI.bat tscript check Resources/Scripts/Player/PlatformerController2D.teasset --json
```

## Determinism & Snapshotting

`TScriptInterpreter` exposes `SnapshotSlots()` and `RestoreSlots(...)` to capture and restore flat `TEArray<TScriptValue>` variable slots cleanly for deterministic replay and future time-reversal states.

## Related Documentation

- [C++ & Hybrid Workflow](/manual/scripting/cpp-and-hybrid) — Bidirectional `TScriptHeaderGen` & `TEHT` interop.
- [Scripting & Network Architecture](/architecture/runtime/scripting-and-network) — Lexer, Pratt parser, AST, and interpreter internals.
