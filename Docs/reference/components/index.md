# Component Reference

TimeEngine ships **39 core Scene component headers** in `Engine/Source/Runtime/Scene/Include/`, **7 collider headers** in `Engine/Source/Runtime/Physics/Include/`, and **2 Network replication components** in `Engine/Source/Runtime/Network/Include/`. All components derive from `TComponent` (`Engine/Source/Framework/Gameplay/Include/TComponent.hpp`).

## Categories

### [Rendering & Animation](/reference/components/rendering-and-animation)
`TransformComponent` · `SpriteComponent` · `AnimatedSpriteComponent` · `FlipBookComponent` · `AnimationStateMachine2DComponent` · `TilemapComponent` · `ProceduralSpriteComponent` · `BoxComponent` · `CircleComponent` · `TriangleComponent` · `Line2DComponent` · `ParallaxComponent` · `LightComponent` · `AmbientLightComponent`

### [Physics & Movement](/reference/components/physics-and-movement)
`RigidBody2DComponent` · `StaticBody2DComponent` · `CharacterBody2DComponent` · `Area2DComponent` · `SweepLine2DComponent` · `MovementComponentBase` · `PlayerMovementComponent2D` · `ProjectileMovementComponent` · `RotationComponent` · `NavigationAgent2DComponent` · Physics Colliders (`Box`, `Circle`, `Capsule`, `Triangle`, `Polygon`, `Sprite`)

### [Gameplay, Audio, UI, Scene & Network](/reference/components/gameplay-audio-ui-scene)
`ScriptComponent` · `StateTreeComponent` · `TimerComponent` · `PlayerStartComponent` · `PlayerCameraComponent` · `AudioSource2DComponent` · `AudioListenerComponent` · `CanvasLayerComponent` · `UIComponent` (`UICanvasComponent`, `UIImageComponent`) · `UIWidgetComponent` · `TagComponent` · `FolderComponent` · `StickyNoteComponent` · `SubSceneComponent` · `DynamicSchemaComponent` · `VisibilityNotifierComponent` · `NetworkObjectComponent` · `NetworkTransformComponent`

## Plugin-Provided Components

Active experimental plugins register additional components when enabled:
- **Skeletal2DPlugin:** `SkeletalMesh2DComponent`, `BoneSocket2DComponent`
- **IKPlugin:** `IKChainComponent`, `IKTargetComponent`
- **RichTextPlugin:** `RichTextComponent`
- **GameplayTagPlugin:** `GameplayTagComponent`
- **TextToAudioPlugin:** `TTSAudioComponent`

See [Plugins](/plugins/) for details.
