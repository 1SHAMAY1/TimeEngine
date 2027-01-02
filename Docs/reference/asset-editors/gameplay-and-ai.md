# Gameplay & AI Asset Editors

Screenshots captured directly from `Resources/Media/EditorScreenshots/`. Sample serialized gameplay and animation assets live under `Samples/SampleShowcase/TScript/Assets/Gameplay/` and `Samples/SampleShowcase/TScript/Assets/Animation/`.

## Animation State Machine

`AnimationStateMachineAssetEditor` pairs a **Code View** with a visual **Graph View**, **Variables**, **State Manager**, **FlipBook Preview**, and **Output Log** diagnostics for `AnimationStateMachine2DComponent` (for example `ASM_SideScroller_Male.teasset`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/AnimationStateMachine.png" alt="Animation State Machine Code View" />
    <p><strong>AnimationStateMachine</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/AnimationStateMachine_Graph.png" alt="Animation State Machine Graph View" />
    <p><strong>AnimationStateMachine</strong> (Graph View + Preview)</p>
  </div>
</div>

## State Tree

`StateTreeAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/StateTreeAssetEditor.cpp`) authors hierarchical AI decision trees referenced by `StateTreeComponent` (`NewStateTreeAsset.teasset`).

![State Tree Asset Editor](../../../Resources/Media/EditorScreenshots/StateTreeAsset.png)

## Input Mapping Context

`InputMappingContextAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/InputMappingContextAssetEditor.cpp`) defines named `InputAction` mappings, modifiers, deadzones, and axis bindings for `InputRouting` (`NewInputMappingContext.teasset`).

![Input Mapping Context Editor](../../../Resources/Media/EditorScreenshots/InputMappingContext.png)

## Player

`PlayerAssetEditor` is a dual-view editor for player pawn definitions, component hierarchies, and scripted behavior graphs (`NewPlayer.teasset`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/Player.png" alt="Player Asset Editor Code View" />
    <p><strong>Player</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/Player_Graph.png" alt="Player Asset Editor Graph View" />
    <p><strong>Player</strong> (Graph View)</p>
  </div>
</div>

## Movement Mode

`MovementModeAssetEditor` is a dual-view editor for custom movement behaviors referenced by `PlayerMovementComponent2D` (`NewMovementMode.teasset`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/MovementMode.png" alt="Movement Mode Code View" />
    <p><strong>MovementMode</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/MovementMode_Graph.png" alt="Movement Mode Graph View" />
    <p><strong>MovementMode</strong> (Graph View)</p>
  </div>
</div>

## Player Controller

`PlayerControllerAssetEditor` is a dual-view editor binding player input ownership, camera targeting, and possession rules (`NewPlayerController.teasset`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/PlayerController.png" alt="Player Controller Code View" />
    <p><strong>PlayerController</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/PlayerController_Graph.png" alt="Player Controller Graph View" />
    <p><strong>PlayerController</strong> (Graph View)</p>
  </div>
</div>

## Game Manager

`GameManagerAssetEditor` is a dual-view editor defining scene rules, spawning logic, and match lifecycle hooks (`NewGameManager.teasset`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/GameManager.png" alt="Game Manager Code View" />
    <p><strong>GameManager</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/GameManager_Graph.png" alt="Game Manager Graph View" />
    <p><strong>GameManager</strong> (Graph View)</p>
  </div>
</div>

## Save Game

`SaveGameAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/SaveGameAssetEditor.cpp`) defines serializable save-slot schemas used by `SaveGameManager` (`NewSaveGame.teasset`).

![Save Game Asset Editor](../../../Resources/Media/EditorScreenshots/SaveGame.png)
