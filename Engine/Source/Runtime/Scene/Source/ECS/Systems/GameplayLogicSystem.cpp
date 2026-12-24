#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "PlayerCameraComponent.hpp"
#include "VisibilityNotifierComponent.hpp"

void UpdateGameplayLogicSystem(EntityManager &manager, float dt)
{
    ComponentQuery<PlayerCameraComponent> camQuery(manager);
    camQuery.ForEach([dt](EntityID, PlayerCameraComponent &cam) { cam.Tick(dt); });

    ComponentQuery<VisibilityNotifierComponent> visQuery(manager);
    visQuery.ForEach([dt](EntityID, VisibilityNotifierComponent &vis) { vis.Tick(dt); });
}

TE_REGISTER_SYSTEM("GameplayLogicSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateGameplayLogicSystem)
