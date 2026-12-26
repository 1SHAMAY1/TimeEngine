# Physics & Movement Components

Physics body, trigger, and sweep components reside in `Engine/Source/Runtime/Scene/Include/`; geometric colliders reside in `Engine/Source/Runtime/Physics/Include/`.

## Physics Bodies & Triggers

### `RigidBody2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/RigidBody2DComponent.hpp`

Simulates dynamic, kinematic, or static 2D rigid bodies through `PhysicsWorld` (Velox XPBD).

| Property | Type | Default |
| :--- | :--- | :--- |
| `BodyType` | `int` (`ERigidBodyType2D`) | `Dynamic` |
| `Mass` | `float` | `1.0f` |
| `GravityScale` | `float` | `1.0f` |
| `LinearDamping` | `float` | `0.0f` |
| `AngularDamping` | `float` | `0.01f` |
| `Restitution` | `float` | `0.5f` |
| `FixedRotation` | `bool` | `false` |

Runtime queries: `GetLinearVelocity()`, `GetAngularVelocity()`, `IsSleeping()`, `GetRigidBodyType()`.

### `StaticBody2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/StaticBody2DComponent.hpp`
- `Enabled` (`bool`, default `true`) — static immovable collider body for terrain, floors, and walls.

### `Area2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/Area2DComponent.hpp` (inherits `CollisionComponent`)
- `Size` (`TEVector2`, default `(100.0, 100.0)`)
- `MonitoringEnabled` (`bool`, default `true`)
- Runtime query: `HasOverlap(EntityID id)`

### `SweepLine2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/SweepLine2DComponent.hpp`

Casts a directional 2D sweep query across scene colliders (`PerformSweep(Scene* scene)`).

| Property | Type | Default |
| :--- | :--- | :--- |
| `Direction` | `TEVector2` | `(0.0, 1.0)` |
| `Length` | `float` | `100.0f` |
| `Enabled` | `bool` | `true` |
| `DrawDebug` | `bool` | `true` |

## Collider Components (`Engine/Source/Runtime/Physics/Include/`)

| Component | Header | Geometry |
| :--- | :--- | :--- |
| `CollisionComponent` | `Engine/Source/Runtime/Physics/Include/CollisionComponent.hpp` | Base collision filter & shape interface. |
| `BoxColliderComponent` | `Engine/Source/Runtime/Physics/Include/BoxColliderComponent.hpp` | Axis-aligned / oriented 2D box collider. |
| `CircleColliderComponent` | `Engine/Source/Runtime/Physics/Include/CircleColliderComponent.hpp` | Circular 2D collider. |
| `CapsuleColliderComponent` | `Engine/Source/Runtime/Physics/Include/CapsuleColliderComponent.hpp` | Rounded capsule collider for characters. |
| `TriangleColliderComponent` | `Engine/Source/Runtime/Physics/Include/TriangleColliderComponent.hpp` | 3-vertex triangle collider. |
| `PolygonColliderComponent` | `Engine/Source/Runtime/Physics/Include/PolygonColliderComponent.hpp` | Arbitrary convex/polygon vertex hull. |
| `SpriteColliderComponent` | `Engine/Source/Runtime/Physics/Include/SpriteColliderComponent.hpp` | Reads polygon contours authored in `SpriteAssetEditor`. |

## Movement & Navigation Components

### `MovementComponentBase`
Header: `Engine/Source/Runtime/Scene/Include/MovementComponentBase.hpp`
- `Velocity` (`TEVector2`, `(0, 0)`), `MaxSpeed` (`float`, `10.0f`), `bMovementEnabled` (`bool`, `true`).

### `CharacterBody2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/CharacterBody2DComponent.hpp` (inherits `MovementComponentBase`)

Kinematic character movement with slope and step handling (`MoveAndSlide(float dt, PhysicsWorld* physicsWorld)`).

| Property | Type | Default |
| :--- | :--- | :--- |
| `MaxSpeed` | `float` | `300.0f` |
| `Gravity` | `float` | `980.0f` |
| `MaxSlopeAngle` | `float` | `45.0f` |
| `StepHeight` | `float` | `10.0f` |
| `FloorSnapLength` | `float` | `8.0f` |

Contact queries: `IsOnFloor()`, `IsOnWall()`, `IsOnCeiling()`, `GetFloorNormal()`, `GetVelocity()`.

### `PlayerMovementComponent2D`
Header: `Engine/Source/Runtime/Scene/Include/PlayerMovementComponent2D.hpp` (inherits `MovementComponentBase`)

Mode-driven player controller paired with `MovementMode` assets.

| Property | Type | Default |
| :--- | :--- | :--- |
| `DefaultMovementMode` | `TEString` | `"Walk"` |
| `ActiveMovementMode` | `TEString` | `"Walk"` |
| `Acceleration` | `float` | `30.0f` |
| `Friction` | `float` | `12.0f` |
| `JumpForce` | `float` | `10.0f` |
| `bIsGrounded` | `bool` | `false` |

### `ProjectileMovementComponent`
Header: `Engine/Source/Runtime/Scene/Include/ProjectileMovementComponent.hpp` (inherits `MovementComponentBase`)
- `InitialSpeed` (`15.0f`), `GravityScale` (`0.0f`), `Lifespan` (`5.0f`), `bRotationFollowsVelocity` (`true`), `FlightDirection` (`(1.0, 0.0)`).

### `RotationComponent`
Header: `Engine/Source/Runtime/Scene/Include/RotationComponent.hpp` (inherits `MovementComponentBase`)
- `RotationSpeed` (`90.0f` deg/sec), `TargetAngle` (`0.0f`), `bAutoRotate` (`true`).

### `NavigationAgent2DComponent`
Header: `Engine/Source/Runtime/Scene/Include/NavigationAgent2DComponent.hpp` (inherits `MovementComponentBase`)
- `StoppingDistance` (`8.0f`), `PathUpdateInterval` (`0.25f`), `AvoidanceEnabled` (`true`), `TargetPosition` (`(0, 0)`).
- Runtime queries: `IsNavigating()`, `HasReachedTarget()`.
