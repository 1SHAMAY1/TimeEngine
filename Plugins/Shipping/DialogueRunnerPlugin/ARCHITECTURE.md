# DialogueRunnerPlugin Architecture

## Overview

`DialogueRunnerPlugin` is a lightweight, decoupled TimeEngine Shipping plugin for multi-author branching dialogues built around a **Finite State Machine (FSM)**.

- **No graph view** — structured 3-pane `TimeGUI` Asset Editor with an isolated **Preview / Simulation panel**.
- **Strict Editor/Asset separation** — `DialogueAssetEditor` is **UI only**; `DialogueAsset` holds all authoritative data (authors, states, branches, input mappings, TScript hooks).
- **Unified `.teasset` format** — `Type: Dialogue` header, serialized via TimeEngine's **key-value + `|` pipe** text format using `TEFileSystem`.
- **Dual `TEFunction` surfaces** — asset-level lifecycle/comms API (`DialogueAssetFunctions`) and global cross-dialogue library (`DialogueFunctionLibrary`).

---

## Architecture Diagram

```mermaid
flowchart TD
    subgraph Plugin ["DialogueRunnerPlugin (IPlugin)"]
        Entry["DialogueRunnerPlugin\n(TE_REGISTER_PLUGIN)"]
        MacroReg["TE_REGISTER_ASSET_EDITOR(DialogueAssetEditor)"]
    end

    subgraph Core ["Lightweight FSM Core"]
        Asset["DialogueAsset (.teasset, Type: Dialogue)"]
        State["DialogueState\n(StateID, AuthorID, Text, OnEnter/OnExit TScript, Branches)"]
        Branch["DialogueBranch\n(BranchID, Label, InputAction, TargetStateID, TScript hooks)"]
        FSM["DialogueFSMRunner\n(Execute, Stop, Restart, Advance, SelectBranch, HandleInput)"]
        Asset --> State
        State --> Branch
        FSM --> Asset
    end

    subgraph API ["TEFunction Surfaces"]
        AssetAPI["DialogueAssetFunctions\n(Execute, Stop, Restart, Lifecycle, Asset-Only Comms)"]
        GlobalLib["DialogueFunctionLibrary\n(Registry, Targeted Messages, Global Broadcasts)"]
        AssetAPI --> FSM
        GlobalLib --> FSM
    end

    subgraph Editor ["Editor (UI Only — TimeGUI)"]
        Ed["DialogueAssetEditor"]
        Left["Left Pane: Authors + States Lists"]
        Center["Center Pane: State Inspector & Branches"]
        Preview["Right Pane: Isolated Preview Simulator"]
        Ed --> Left
        Ed --> Center
        Ed --> Preview
        Preview --> FSM
    end
```

---

## File Structure

```text
Plugins/Shipping/DialogueRunnerPlugin/
├── DialogueRunnerPlugin.teplugin
├── ARCHITECTURE.md
└── src/
    ├── DialoguePluginEntry.cpp              # IPlugin, TE_REGISTER_PLUGIN, RegisterTests
    ├── Core/
    │   ├── DialogueTypes.hpp                # EDialogueLifecycleState, Author, Branch, State
    │   ├── DialogueAsset.hpp/.cpp           # .teasset data owner + key-value '|' serializer
    │   └── DialogueFSMRunner.hpp/.cpp       # Lightweight FSM runner & callbacks
    ├── Scripting/
    │   ├── DialogueAssetFunctions.hpp/.cpp  # Asset-level TEFunction lifecycle & comms API
    │   └── DialogueFunctionLibrary.hpp/.cpp # Global TEFunction helper & cross-comms library
    └── Editor/
        └── DialogueAssetEditor.hpp/.cpp     # UI-only TimeGUI 3-pane editor + preview panel
```
