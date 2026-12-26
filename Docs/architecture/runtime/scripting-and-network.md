# Scripting & Network Architecture

## TScript Subsystem (`Engine/Source/Runtime/Scripting/`)

TScript is an embedded, zero-dependency scripting pipeline with bidirectional C++ reflection and compile-time header generation.

```mermaid
flowchart LR
    Src["TScript .teasset\n(// AssetType: TScript)"] --> Lex["TScriptLexer"]
    Lex --> Parse["TScriptParser\n(AST)"]
    Parse --> Prog["TScriptAST / TScriptAsset"]
    Prog --> Interp["TScriptInterpreter"]
    Prog --> Gen["TScriptHeaderGen\n(*.generated.hpp)"]
    Interp <--> Refl["TEReflectionRegistry\n& TScriptReflectionSync"]
```

### Headers (`Engine/Source/Runtime/Scripting/Include/`)

| Header | Responsibility |
| :--- | :--- |
| `TScriptLexer.hpp` | Tokenizes TScript source into identifiers, literals, operators, access regions, and keywords. |
| `TScriptParser.hpp` | Parses tokens into `TScriptProgram` AST nodes. |
| `TScriptAST.hpp` | Defines AST statements (`VarDecl`, `Assign`, `If`, `Switch`, `While`, `ForCStyle`, `ForRange`, `Parallel`, `Block`) and expressions. |
| `TScriptValue.hpp` | Tagged runtime value (`Nil`, `Bool`, `Number`, `String`, `Entity`, etc.). |
| `TScriptAsset.hpp` & `TScriptInstance.hpp` | Loaded script asset wrapper and per-entity runtime instance. |
| `TScriptInterpreter.hpp` | Executes AST nodes, dispatches lifecycle events (`on_ready`, `on_update`, `on_collision`, `on_input`, `on_action`, `on_timer`, `on_destroy`), enforces `private` access rules (`IsPrivate()`), executes conflict-checked `parallel` blocks via an internal `ThreadPool`, and exposes `SnapshotVariables()` / `RestoreVariables(...)`. |
| `TScriptReflectionSync.hpp` | Synchronizes script properties and delegates with `TEReflectionRegistry`. |
| `TScriptHeaderGen.hpp` | Hash-gated (`HashContent` / `WriteIfChanged`) C++ header generator emitting standalone `*.generated.hpp` wrappers and `GeneratedIndex.hpp` for TScript classes, `UserEnum`, and `UserStruct` assets. |
| `TScriptMacros.hpp` | Shared registration macros. |

---

## Network Subsystem (`Engine/Source/Runtime/Network/`)

The multiplayer subsystem provides transport abstraction, bit-packed serialization, filtered property replication, client-side prediction, spatial relevancy culling, and multi-instance Play-in-Editor launching.

### Headers (`Engine/Source/Runtime/Network/Include/`)

| Header | Responsibility |
| :--- | :--- |
| `BitStream.hpp` | `BitStreamWriter` and `BitStreamReader` with quantized vector packing (`WriteQuantizedVector2`, `WriteQuantizedVector3`). |
| `ITransport.hpp` | Abstract packet transport interface. |
| `UdpTransport.hpp` & `LoopbackTransport.hpp` | Live UDP socket transport and in-process loopback transport for single-process testing. |
| `NetworkManager.hpp` | Connection lifecycle, server/client roles, and tick dispatch. |
| `NetworkRegistry.hpp` | Tracks replicated property metadata per reflected class name (`GetReplicatedProperties`, `FindPropertyBySlot`). |
| `TEReplicatedProperty.hpp` & `TEFastArraySerializer.hpp` | Delta-tracked replicated properties and fast array replication helpers. |
| `NetworkObjectComponent.hpp` | Per-entity ownership, `ENetworkRole` (`None`, `Authority`, `AutonomousProxy`, `SimulatedProxy`), `TEInlineBitset` dirty masks, and ownership-filtered baseline/delta serialization. |
| `NetworkTransformComponent.hpp` | Quantized 2D/3D transform sync with a 16-entry `TransformSnapshot` interpolation buffer. |
| `PredictionSubsystem.hpp` | Client-side prediction and reconciliation support. |
| `SpatialHashGrid.hpp` | Spatial interest grid culling replication updates by `RelevancyCellRadius`. |
| `MultiplayerPIELauncher.hpp` | Launches coordinated listen-server/client PIE processes using `--listen`, `--connect`, `--port`, and simulated lag flags (`--simping`, `--simjitter`, `--simloss`). |
