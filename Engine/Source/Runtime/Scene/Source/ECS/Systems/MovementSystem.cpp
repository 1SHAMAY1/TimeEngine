#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "CharacterBody2DComponent.hpp"
#include "PlayerMovementComponent2D.hpp"
#include "ProjectileMovementComponent.hpp"
#include "RotationComponent.hpp"
#include "RigidBody2DComponent.hpp"

void UpdateMovementSystem(EntityManager &manager, float dt)
{
    ComponentQuery<CharacterBody2DComponent> cbQuery(manager);
    cbQuery.ForEach([dt](EntityID, CharacterBody2DComponent &cb) { cb.Tick(dt); });

    ComponentQuery<PlayerMovementComponent2D> pmQuery(manager);
    pmQuery.ForEach([dt](EntityID, PlayerMovementComponent2D &pm) { pm.Tick(dt); });

    ComponentQuery<ProjectileMovementComponent> projQuery(manager);
    projQuery.ForEach([dt](EntityID, ProjectileMovementComponent &proj) { proj.Tick(dt); });

    ComponentQuery<RotationComponent> rotQuery(manager);
    rotQuery.ForEach([dt](EntityID, RotationComponent &rot) { rot.Tick(dt); });

    ComponentQuery<RigidBody2DComponent> rb2dQuery(manager);
    rb2dQuery.ForEach([dt](EntityID, RigidBody2DComponent &rb) { rb.Tick(dt); });
}

TE_REGISTER_SYSTEM("MovementSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateMovementSystem)
