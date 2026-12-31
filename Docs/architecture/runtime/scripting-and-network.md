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
| `TScriptLexer.hpp` | Tokenizes TScript source into identifiers, literals, operators, and keywords (public-only True-ECS model). |
| `TScriptParser.hpp` | Parses tokens into `TScriptProgram` AST nodes with recursion-depth guards (`kMaxParseDepth`). |
| `TScriptAST.hpp` | Defines AST statements (`VarDecl`, `Assign`, `If`, `Switch`, `While`, `ForCStyle`, `ForRange`, `Parallel`, `Block`) and expressions (including typed `EventFuncNode::returnType`). |
| `TScriptValue.hpp` | Compact 40-byte tagged runtime value (`Nil`, `Bool`, `Number`, `String`, `Vec2`/`Vec3`/`Vec4`, `Color`, `Entity`, `AssetRef`, `ObjectRef`, containers) with lazy `TScriptComplexPayload` for strings, arrays, maps, sets, and structs. |
| `TScriptAsset.hpp` & `TScriptInstance.hpp` | Loaded script asset wrapper storing a single shared `TERef<const TScriptProgram>` (`GetSharedAST()`), editor section stripping (`StripEditorSections`), and per-entity runtime instance. |
| `TScriptInterpreter.hpp` | Executes shared read-only AST programs over flat `TEArray<TScriptValue>` variable slots, dispatches cached lifecycle events (`on_ready`, `on_update`, `on_collision`, `on_input`, `on_action`, `on_timer`, `on_destroy`), uses generation-checked reflection caches and zero-string `ReadAt`/`WriteAt`, enforces instruction/call-depth/AST-depth guards, exposes `SetExecutionHook(...)`, runs conflict-checked `parallel` blocks via an internal `ThreadPool`, and provides `SnapshotSlots()` / `RestoreSlots(...)` plus `TryGetPropertyValue(...)`. |
| `TScriptReflectionSync.hpp` | Synchronizes script properties and delegates with `TEReflectionRegistry`. |
| `TScriptHeaderGen.hpp` | Hash-gated (`HashContent` / `WriteIfChanged`) C++ header generator emitting standalone `*.generated.hpp` wrappers (`<Stem>HandlersView` for flat top-level ECS handlers, `<Class>View`, typed `Call_<fn>` thunks, zero-string static `ReadAt`/`WriteAt` accessors) and `GeneratedIndex.hpp` across all 16 `DualViewTrait` asset types, `UserEnum`, and `UserStruct` assets. |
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
