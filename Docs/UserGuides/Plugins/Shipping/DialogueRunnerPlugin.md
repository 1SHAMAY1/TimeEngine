# DialogueRunnerPlugin User Guide

**Location:** `Plugins/Shipping/DialogueRunnerPlugin/`  
**Category:** Shipping Plugin (Dialogue)  
**Asset Format:** Unified `.teasset` with `Type: Dialogue` header (key-value + `|` pipe serialization)

---

## 1. Plain-English Overview

`DialogueRunnerPlugin` provides a **lightweight Finite State Machine (FSM)** dialogue system for multi-author branching conversations with input action mapping and TScript hooks.

- **No node graph canvas** — dialogues are authored in a clean 3-pane `TimeGUI` Asset Editor.
- **UI-only editor** — `DialogueAssetEditor` edits the `DialogueAsset` directly; it stores no authoritative dialogue data.
- **Isolated Preview Simulator** — test `Execute`, `Stop`, `Restart`, and branch input triggers right inside the editor with zero side effects on gameplay.

---

## 2. Asset Editor Layout

1. **Top Toolbar:** Asset name, `Save`, `+ Author`, `+ State`, `Show/Hide Preview`.
2. **Left Pane:** Multi-author speaker list and ordered FSM state list (`[ENTRY]` marker).
3. **Center Pane (State Inspector):** State ID, `Set Entry`, author, text, `OnEnter`/`OnExit` TScript hooks, and branch rows (`Label`, `InputAction`, `TargetStateID`).
4. **Right Pane (Preview Simulator):** Runs an isolated `DialogueFSMRunner` with `Execute`, `Stop`, `Restart`, live speaker readout, and clickable branch buttons showing `[InputAction]` badges.

---

## 3. Scripting API (`TEFunction` Surfaces)

### Asset-Level API (`DialogueAssetFunctions`)
- `Execute(runner, asset, startStateID = 0)`
- `Stop(runner)`
- `Restart(runner)`
- `Advance(runner)` / `SelectBranch(runner, branchID)` / `HandleInput(runner, inputAction)`
- `GetCurrentStateID(runner)` / `GetLifecycleState(runner)` / `IsRunning(runner)`
- `SendAssetMessage(runner, message, payload)`

### Global Library (`DialogueFunctionLibrary`)
- `RegisterActiveDialogue(dialogueID, runner)` / `UnregisterActiveDialogue(dialogueID)`
- `SendDialogueMessage(targetDialogueID, message, payload)`
- `BroadcastDialogueEvent(channel, payload)` / `AddGlobalEventListener(listener)`
- `IsAnyDialogueRunning()` / `GetActiveDialogueIDs()`
