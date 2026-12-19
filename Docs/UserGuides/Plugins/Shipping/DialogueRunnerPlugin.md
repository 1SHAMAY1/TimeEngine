# DialogueRunnerPlugin

> **Tier:** Shipping | **Status:** `Shipping` | **Asset:** `.tedialogue` | **Path:** `Plugins/Shipping/DialogueRunnerPlugin/`

Branching NPC dialogue trees, quest tracking, narrative blackboard variables, localized string substitution, and Ink/Yarn script runners.

---

## For Designers

- **Asset Editor (`DialogueAssetEditor`):** Dual-View editor for `.tedialogue` assets combining:
  - Visual branching node graph (`DialogueGraphCanvas`)
  - Node property editor (`DialogueNodeInspector`)
  - Built-in **Live Simulator** (`DialogueLiveSimulator`) to playtest conversations and variable mutations without launching the game
- **Scene Setup:** Attach `DialogueComponent` to any NPC entity and configure:
  - `StoryAssetPath` (`.tedialogue` or story source)
  - `InitialKnot` (entry node/knot)
  - `SpeakerName`
  - `bAutoTrigger` & `InteractionDistance` (proximity trigger)

---

## For Programmers

| Class / Header (`src/`) | Role |
|---|---|
| `DialogueTreeAsset` (`Asset/DialogueTreeAsset.hpp`) | Runtime `.tedialogue` asset + `DialogueTreeSerializer` |
| `DialogueComponent` (`Components/DialogueComponent.hpp`) | ECS `TComponent` attaching dialogue playback to entities |
| `StoryInstance` (`Runtime/StoryInstance.hpp`) | Active conversation execution session |
| `DialogueGraph` (`Graph/DialogueGraph.hpp`) | Graph model (`NarrativeNodeType`, `PinType`) |
| `InkBytecodeRunner` / `YarnNodeRunner` (`Runtime/`) | Ink & Yarn narrative format runners |
| `NarrativeBlackboard` & `NarrativeValue` (`Runtime/`) | Typed dialogue state variables (`ComparisonOp`, `MutationOp`) |
| `QuestManager` (`Runtime/QuestManager.hpp`) | Quest state machine (`QuestStatus`) |
| `NarrativeStringTable` (`Localization/NarrativeStringTable.hpp`) | Localized dialogue text lookup |

### Asset Format
- Extension: `.tedialogue` (serialized via `DialogueTreeSerializer`; supports dual-view graph/script workflow).
