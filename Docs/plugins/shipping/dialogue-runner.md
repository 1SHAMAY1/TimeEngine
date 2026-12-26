<div class="te-plugin-header">
  <img src="../../../Plugins/Shipping/DialogueRunnerPlugin/Resources/Icons/PluginIcon.png" alt="DialogueRunnerPlugin Icon" />
  <div>
    <strong>Shipping Plugin</strong> · <code>Plugins/Shipping/DialogueRunnerPlugin/</code>
  </div>
</div>

# DialogueRunnerPlugin

`DialogueRunnerPlugin` provides a lightweight, multi-author Finite State Machine (FSM) dialogue system with input-action branching, TScript lifecycle hooks, an isolated preview simulator, and cross-dialogue communication APIs.

![Dialogue Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/Dialogue.png)

## Core Types

| Class / File | Path | Responsibility |
| :--- | :--- | :--- |
| **`DialogueAsset`** | `Plugins/Shipping/DialogueRunnerPlugin/src/Core/DialogueAsset.hpp` | `DataAsset` type registered via `TE_REGISTER_ASSET_TYPE(Dialogue, ...)` storing `DialogueName`, `EntryStateID`, `Authors` (`TEArray<DialogueAuthor>`), and `States` (`TEArray<DialogueState>`). |
| **`DialogueFSMRunner`** | `Plugins/Shipping/DialogueRunnerPlugin/src/Core/DialogueFSMRunner.hpp` | Executes dialogue state transitions, branch selection, and input-action handling. |
| **`DialogueAssetEditor`** | `Plugins/Shipping/DialogueRunnerPlugin/src/Editor/DialogueAssetEditor.hpp` | 3-pane `TimeGUI` editor (authors/states list, state inspector, and isolated preview simulator). |
| **`DialogueUtils`** | `Plugins/Shipping/DialogueRunnerPlugin/src/Scripting/DialogueUtils.hpp` | Global `TE_FUNCTION` library for active-dialogue registration, cross-dialogue messaging, and event broadcasts. |

## Asset Format

Dialogue assets use the unified `.teasset` extension with header `Type: Dialogue` (key-value serialization).

## Editor Workflow

1. **Top Toolbar:** Save, `+ Author`, `+ State`, and toggle preview simulator.
2. **Left Pane:** Multi-author speaker list and ordered FSM state list (with entry state marker).
3. **Center Pane:** State ID, `Set Entry`, author, dialogue text, `OnEnter`/`OnExit` TScript hooks, and branch rows (`Label`, `InputAction`, `TargetStateID`).
4. **Right Pane (Preview Simulator):** Runs an isolated `DialogueFSMRunner` (`Execute`, `Stop`, `Restart`, and clickable branch triggers) with zero side effects on gameplay scenes.

## Reflected API (`TE_FUNCTION`)

### `DialogueAsset` Methods
- Lifecycle: `Execute(startStateID = 0)`, `Stop()`, `Restart()`
- Flow & Input: `Advance()`, `SelectBranch(branchID)`, `HandleInput(inputAction)`
- Queries: `GetCurrentStateID()`, `GetLifecycleState()`, `IsRunning()`

### Global Library (`DialogueUtils`)
- Registry: `RegisterActiveDialogue(dialogueID, runner)`, `UnregisterActiveDialogue(dialogueID)`, `ClearRegistry()`
- Messaging: `SendDialogueMessage(targetDialogueID, message, payload = "")`, `BroadcastDialogueEvent(channel, payload = "")`, `AddGlobalEventListener(listener)`
- Queries: `IsAnyDialogueRunning()`, `GetActiveDialogueIDs()`
