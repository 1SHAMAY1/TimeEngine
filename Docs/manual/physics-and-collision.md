# Physics & Collision

TimeEngine's 2D physics subsystem (`Engine/Source/Runtime/Physics/`) wraps the **Velox** XPBD (Extended Position-Based Dynamics) physics engine behind `PhysicsWorld` and ECS components so gameplay code never touches vendor physics headers directly.

![2D Physics Arena Showcase](../../Resources/Media/Screenshots/Showcase_2D_Physics.png)

## Body Components

| Component | Header | Role |
| :--- | :--- | :--- |
| **`RigidBody2DComponent`** | `Engine/Source/Runtime/Scene/Include/RigidBody2DComponent.hpp` | Simulated physics body (`ERigidBodyType2D::Dynamic`, `Kinematic`, or `Static`) with `Mass`, `GravityScale`, `LinearDamping`, `AngularDamping`, `Restitution`, and `FixedRotation`. |
| **`StaticBody2DComponent`** | `Engine/Source/Runtime/Scene/Include/StaticBody2DComponent.hpp` | Immovable world geometry (floors, walls, platforms) with an `Enabled` toggle. |
| **`CharacterBody2DComponent`** | `Engine/Source/Runtime/Scene/Include/CharacterBody2DComponent.hpp` | Kinematic character controller supporting `MoveAndSlide(dt, physicsWorld)`, `MaxSpeed`, `Gravity`, `MaxSlopeAngle`, `StepHeight`, `FloorSnapLength`, and contact queries (`IsOnFloor()`, `IsOnWall()`, `IsOnCeiling()`, `GetFloorNormal()`). |
| **`Area2DComponent`** | `Engine/Source/Runtime/Scene/Include/Area2DComponent.hpp` | Non-blocking overlap/trigger zone (`Size`, `MonitoringEnabled`, `HasOverlap(entityID)`). |

## Collider Shapes

Collider components in `Engine/Source/Runtime/Physics/Include/` define the collision geometry attached to bodies and areas:

- `BoxColliderComponent` (`BoxColliderComponent.hpp`)
- `CircleColliderComponent` (`CircleColliderComponent.hpp`)
- `CapsuleColliderComponent` (`CapsuleColliderComponent.hpp`)
- `TriangleColliderComponent` (`TriangleColliderComponent.hpp`)
- `PolygonColliderComponent` (`PolygonColliderComponent.hpp`)
- `SpriteColliderComponent` (`SpriteColliderComponent.hpp`) — binds custom polygon contours authored in the [Sprite Editor](/reference/asset-editors/visual-2d#sprite)

`TilemapComponent` also supports `AutoColliders = true` to generate collision bounds for collidable tile layers automatically.

## Ray / Sweep Queries

Use **`SweepLine2DComponent`** (`Engine/Source/Runtime/Scene/Include/SweepLine2DComponent.hpp`) to run directional 2D line sweeps (`Direction`, `Length`, `Enabled`, `DrawDebug`, `PerformSweep(scene)`) for line-of-sight, ground checks, or laser hit tests.

## Movement Helpers

Additional movement components derive from `MovementComponentBase` (`Velocity`, `MaxSpeed`, `bMovementEnabled`):
- **`PlayerMovementComponent2D`** — mode-driven player controller (`DefaultMovementMode`, `ActiveMovementMode`, `Acceleration`, `Friction`, `JumpForce`, `bIsGrounded`).
- **`ProjectileMovementComponent`** — ballistic flight (`InitialSpeed`, `GravityScale`, `Lifespan`, `bRotationFollowsVelocity`, `FlightDirection`).
- **`RotationComponent`** — continuous or target-angle rotation (`RotationSpeed`, `TargetAngle`, `bAutoRotate`).
- **`NavigationAgent2DComponent`** — 2D waypoint steering (`StoppingDistance`, `PathUpdateInterval`, `AvoidanceEnabled`, `TargetPosition`).

## Determinism & Simulation Stepping

`PhysicsWorld` steps at a fixed simulation delta inside the scene's fixed-update phase so collision resolution and sleep-island behavior remain stable across varying render frame rates. Configure gravity, substeps, and solver settings under **Project Settings -> Physics**.

## Related Documentation

- [Physics & Movement Components Reference](/reference/components/physics-and-movement)
- [Scene (ECS) & Physics Architecture](/architecture/runtime/scene-and-physics)
