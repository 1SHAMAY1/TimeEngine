# Gameplay & AI Asset Editors

> Covers **8 core editors**: AnimationStateMachine, StateTree, InputMappingContext, Player, MovementMode, PlayerController, GameManager, and SaveGame.

This page is your map for how TimeEngine's gameplay, input, animation, AI, and save assets fit together. Click any editor name below to open its step-by-step guide.

---

## How Everything Wires Together

Think of a playable game in TimeEngine like a team of specialists. Each asset does one clear job:

- **GameManager** (`.tegamemanager`) is the **referee**. It starts the match, tracks rules (score, timer, time scale), and spawns your Player and PlayerController.
- **PlayerController** (`.tecontroller`) is the **driver**. It reads an **InputMappingContext** and translates button presses into actions (`Jump`, `Move`, `Attack`).
- **InputMappingContext** (`.teimc`) is the **keybinding sheet**. It maps physical keys, mouse buttons, and mouse axes to action names so you never hardcode keys.
- **Player** (`.teplayer`) is the **character**. It holds the sprite/visuals, collider, speed/jump numbers, and links to its AnimationStateMachine and default MovementMode.
- **MovementMode** (`.temovemode`) is a **movement behavior** (like `Walk`, `Fall`, `Dash`, or `Swim`). You can swap between them cleanly without tangling all your physics into one giant script.
- **AnimationStateMachine** (`.teanimstate`, `.teanimstate2d`) is the **animator**. It picks which FlipBook animation (`Idle`, `Run`, `Jump`) to play based on simple variables like `Speed`, `IsGrounded`, and `Jump`.
- **StateTree** (`.testatetree`) is the **AI brain**. It lets enemies or NPCs switch between states (like Patrol, Chase, Attack) using conditions and tasks.
- **SaveGame** (`.tesave`) is the **save slot**. It stores persistent variables (`Int`, `Float`, `String`, `Bool`) and a snapshot of the world state between play sessions.

```mermaid
flowchart LR
    GM["GameManager\n(.tegamemanager)"] -->|spawns| P["Player\n(.teplayer)"]
    GM -->|spawns| PC["PlayerController\n(.tecontroller)"]
    IMC["InputMappingContext\n(.teimc / .teinputmap / .teinput)"] -->|feeds actions| PC
    PC -->|possesses & controls| P
    P -->|uses default mode| MM["MovementMode\n(.temovemode)"]
    P -->|drives params| ASM["AnimationStateMachine\n(.teanimstate / .teanimstate2d)"]
    AI["StateTree\n(.testatetree)"] -->|controls NPCs/AI| WORLD["Scene Entities"]
    GM -->|saves/loads| SG["SaveGame\n(.tesave)"]
    WORLD -->|snapshot| SG
```

---

## Quick Reference & Guides

| Editor | Extension(s) | Base Editor Class | Runtime Header | Guide |
|---|---|---|---|---|
| **AnimationStateMachine** | `.teanimstate`, `.teanimstate2d` | `DualViewAssetEditor` | `AnimationStateMachine.hpp`, `AnimationStateMachine2D.hpp` | [AnimationStateMachineEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/AnimationStateMachineEditor.md) |
| **StateTree** | `.testatetree` | `DataAssetEditor` | `StateTreeAsset.hpp`, `AI/StateTreeGraph.hpp` | [StateTreeAssetEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/StateTreeAssetEditor.md) |
| **InputMappingContext** | `.teimc`, `.teinputmap`, `.teinput` | `DataAssetEditor` | `InputMappingContext.hpp` | [InputMappingContextEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/InputMappingContextEditor.md) |
| **Player** | `.teplayer` | `DualViewAssetEditor` | `PlayerAsset.hpp` | [PlayerEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/PlayerEditor.md) |
| **MovementMode** | `.temovemode` | `DualViewAssetEditor` | `MovementMode.hpp` | [MovementModeEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/MovementModeEditor.md) |
| **PlayerController** | `.tecontroller` | `DualViewAssetEditor` | `PlayerControllerAsset.hpp` | [PlayerControllerEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/PlayerControllerEditor.md) |
| **GameManager** | `.tegamemanager` | `DualViewAssetEditor` | `GameManagerAsset.hpp`, `GameManager.hpp` | [GameManagerEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/GameManagerEditor.md) |
| **SaveGame** | `.tesave` | `DataAssetEditor` | `SaveGame.hpp`, `SaveGameManager.hpp` | [SaveGameEditor.md](file:///e:/TimeEngine/Docs/UserGuides/AssetEditors/GameplayAndAI/SaveGameEditor.md) |

---

## Recommended Setup Order (For a New Game)

If you are building a playable character from scratch, create and wire your assets in this exact order so every dropdown already has something to pick:

1. **Create an InputMappingContext** (`.teimc`) — define `Move`, `Jump`, etc.
2. **Create a MovementMode** (`.temovemode`) — e.g., `Walk` or `Dash`.
3. **Create an AnimationStateMachine** (`.teanimstate`) — add `Idle`, `Run`, `Jump` states and link FlipBooks.
4. **Create a PlayerController** (`.tecontroller`) — assign your InputMappingContext.
5. **Create a Player** (`.teplayer`) — assign your sprite, collider, default MovementMode, AnimationStateMachine, and PlayerController.
6. **Create a GameManager** (`.tegamemanager`) — assign your Player and PlayerController, and leave **Auto Spawn Player** enabled.
7. *(Optional)* **Create a StateTree** (`.testatetree`) for enemy/NPC AI, and a **SaveGame** (`.tesave`) for saving progress.
