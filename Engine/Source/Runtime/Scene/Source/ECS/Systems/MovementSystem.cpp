#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "TransformComponent.hpp"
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
    pmQuery.ForEach([&manager, dt](EntityID id, PlayerMovementComponent2D &pm) { pm.UpdateMovement(manager, id, dt); });

    ComponentQuery<ProjectileMovementComponent> projQuery(manager);
    projQuery.ForEach([&manager, dt](EntityID id, ProjectileMovementComponent &proj)
                      { proj.UpdateMovement(manager, id, dt); });

    ComponentQuery<RotationComponent> rotQuery(manager);
    rotQuery.ForEach([&manager, dt](EntityID id, RotationComponent &rot) { rot.UpdateMovement(manager, id, dt); });

    ComponentQuery<RigidBody2DComponent> rb2dQuery(manager);
    rb2dQuery.ForEach([dt](EntityID, RigidBody2DComponent &rb) { rb.Tick(dt); });
}

namespace
{
struct MovementSystemAutoReg
{
    MovementSystemAutoReg()
    {
        SystemDescriptor desc;
        desc.Name = "MovementSystem";
        desc.Phase = ESystemPhase::Logic;
        desc.Func = UpdateMovementSystem;
        desc.Mode = ETickMode::PerFrame;
        desc.Rate = 0.0f;
        desc.bRunOnMainThread = false;
        desc.WriteMask.Set(ComponentTypeID::Get<TransformComponent>());
        desc.WriteMask.Set(ComponentTypeID::Get<CharacterBody2DComponent>());
        desc.WriteMask.Set(ComponentTypeID::Get<PlayerMovementComponent2D>());
        desc.WriteMask.Set(ComponentTypeID::Get<ProjectileMovementComponent>());
        desc.WriteMask.Set(ComponentTypeID::Get<RotationComponent>());
        desc.WriteMask.Set(ComponentTypeID::Get<RigidBody2DComponent>());
        SystemScheduler::RegisterDescriptor(desc);
    }
};
static MovementSystemAutoReg s_MovementSystemAutoReg;
} // namespace
