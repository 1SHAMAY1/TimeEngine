# Gameplay & AI Asset Editors

> Covers **8 core editors**: AnimationStateMachine, StateTree, InputMappingContext, Player, MovementMode, PlayerController, GameManager, and SaveGame.

---

## Quick Reference

| Editor | Extension(s) | Base Class | Runtime Header |
|---|---|---|---|
| **AnimationStateMachine** | `.teanimstate`, `.teanimstate2d` | `DualViewAssetEditor` | `AnimationStateMachine2D.hpp` |
| **StateTree** | `.testatetree` | `AssetEditor` | `AI/StateTreeGraph.hpp`, `StateTreeAsset.hpp` |
| **InputMappingContext** | `.teimc`, `.teinputmap`, `.teinput` | `AssetEditor` | `InputMappingContext.hpp`, `Input.hpp` |
| **Player** | `.teplayer` | `DualViewAssetEditor` | `PlayerAsset.hpp` |
| **MovementMode** | `.temovemode` | `DualViewAssetEditor` | `MovementMode.hpp` |
| **PlayerController** | `.tecontroller` | `DualViewAssetEditor` | `PlayerControllerAsset.hpp` |
| **GameManager** | `.tegamemanager` | `DualViewAssetEditor` | `GameManager.hpp` |
| **SaveGame** | `.tesave` | `DualViewAssetEditor` | `SaveGame.hpp`, `SaveGameManager.hpp` |

---

## 1. AnimationStateMachine (`AnimationStateMachineAssetEditor`)
- **Designer:** Build 2D/3D animation state graphs linking `.teflipbook` clips with boolean/float/trigger transition rules; switch between visual graph and script view.
- **Programmer:** `AnimationStateMachineAssetEditor.hpp` | Runtime `AnimationStateMachine2D`.

## 2. StateTree (`StateTreeAssetEditor`)
- **Designer:** Author hierarchical AI decision trees (states, transitions, conditions, and tasks) with visual tree/node editing. Save with `Ctrl+S`.
- **Programmer:** `StateTreeAssetEditor.hpp` | Runtime `StateTreeAsset`, `AI/StateTreeGraph.hpp`, `AI/StateTreeConditions.hpp`, `AI/StateTreeTasks.hpp`. Custom tasks (e.g., from plugins like `NeuralAIPlugin`) extend the task registry.

## 3. InputMappingContext (`InputMappingContextAssetEditor`)
- **Designer:** Map abstract input actions and axes (e.g., `Move`, `Jump`, `Attack`) to keyboard, mouse, or gamepad bindings without hardcoding keys.
- **Programmer:** `InputMappingContextAssetEditor.hpp` | Runtime `InputMappingContext` + `InputSystem`.

## 4. Player (`PlayerAssetEditor`)
- **Designer:** Configure player visuals (sprite/texture preview), physics attributes, and attached movement modes in a Dual-View editor.
- **Programmer:** `PlayerAssetEditor.hpp` | Runtime `PlayerAsset`.

## 5. MovementMode (`MovementModeAssetEditor`)
- **Designer:** Author UE5 Mover-style modular movement behaviors (e.g., Walking, Falling, Swimming, Dashing) in `.temovemode` assets via Dual-View graph/TScript.
- **Programmer:** `MovementModeAssetEditor.hpp` | Runtime `MovementMode`, integrated with `TScriptParser` and `TEReflection`.

## 6. PlayerController (`PlayerControllerAssetEditor`)
- **Designer:** Wire `InputMappingContext` assets to `ControllableGameObject` possession and TScript action handlers.
- **Programmer:** `PlayerControllerAssetEditor.hpp` | Runtime `PlayerControllerAsset`.

## 7. GameManager (`GameManagerAssetEditor`)
- **Designer:** Define match/level rules, default player spawning, and game flow logic in Dual-View (graph + TScript).
- **Programmer:** `GameManagerAssetEditor.hpp` | Runtime `GameManager`.

## 8. SaveGame (`SaveGameAssetEditor`)
- **Designer:** Configure save slot metadata, persistent variables, and TScript save/load hooks.
- **Programmer:** `SaveGameAssetEditor.hpp` | Runtime `SaveGame` + `SaveGameManager`.
