# Component Reference

TimeEngine ships **40 core Scene component headers** in `Engine/Source/Runtime/Scene/Include/`, **7 collider/body headers** in `Engine/Source/Runtime/Physics/Include/`, **1 Input component** in `Engine/Source/Framework/Input/Include/`, and **2 Network replication components** in `Engine/Source/Runtime/Network/Include/`. All components are **pure-data structs/classes** (zero base class, zero vtable) stored in 16 KB SoA `Archetype` chunks.

## Categories

### [Rendering & Animation](/reference/components/rendering-and-animation)
`TransformComponent` · `WorldTransformComponent` · `SpriteComponent` · `AnimatedSpriteComponent` · `FlipBookComponent` · `AnimationStateMachine2DComponent` · `TilemapComponent` · `BoxComponent` · `CircleComponent` · `TriangleComponent` · `Line2DComponent` · `ParallaxComponent` · `LightComponent` · `AmbientLightComponent`

### [Physics & Movement](/reference/components/physics-and-movement)
`RigidBody2DComponent` · `StaticBody2DComponent` · `CharacterBody2DComponent` · `Area2DComponent` · `SweepLine2DComponent` · `PlayerMovementComponent2D` · `ProjectileMovementComponent` · `RotationComponent` · `NavigationAgent2DComponent` · Physics Colliders (`Box`, `Circle`, `Capsule`, `Triangle`, `Polygon`, `Sprite`)

### [Gameplay, Audio, UI, Scene & Network](/reference/components/gameplay-audio-ui-scene)
`ScriptComponent` · `StateTreeComponent` · `TimerComponent` · `PlayerStartComponent` · `PlayerCameraComponent` · `AudioSource2DComponent` · `AudioListenerComponent` · `CanvasLayerComponent` · `HUDCanvasComponent` · `HUDRectComponent` · `HUDLayoutGroupComponent` · `HUDTextComponent` · `HUDImageComponent` · `HUDGaugeComponent` · `HUDButtonComponent` · `HUDSubWidgetComponent` · `HUDScriptComponent` · `HUDAnimComponent` · `HUDNavComponent` · `HUDDataStoreComponent` · `HUDBindingComponent` · `HUDBindingListComponent` · `HUDSlotComponent` · `HUDSemanticsComponent` · `UIWidgetComponent` · `TagComponent` · `FolderComponent` · `StickyNoteComponent` · `SubSceneComponent` · `DynamicSchemaComponent` · `VisibilityNotifierComponent` · `NetworkObjectComponent` · `NetworkTransformComponent`

## Plugin-Provided Components

Active experimental plugins register additional components when enabled:
- **Skeletal2DPlugin:** `SkeletalMesh2DComponent`, `BoneSocket2DComponent`
- **IKPlugin:** `IKChainComponent`, `IKTargetComponent`
- **RichTextPlugin:** `RichTextComponent`
- **GameplayTagPlugin:** `GameplayTagComponent`
- **TextToAudioPlugin:** `TTSAudioComponent`

See [Plugins](/plugins/) for details.
