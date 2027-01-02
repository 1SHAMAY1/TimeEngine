#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "ParallaxComponent.hpp"
#include "PlayerCameraComponent.hpp"
#include "TilemapComponent.hpp"
#include "VisibilityNotifierComponent.hpp"

void UpdateGameplayLogicSystem(EntityManager &manager, float dt)
{
    ComponentQuery<PlayerCameraComponent> camQuery(manager);
    camQuery.ForEach([&manager, dt](EntityID id, PlayerCameraComponent &cam) { cam.Tick(dt, &manager, id); });

    ComponentQuery<VisibilityNotifierComponent> visQuery(manager);
    visQuery.ForEach([&manager, dt](EntityID id, VisibilityNotifierComponent &vis) { vis.Tick(dt, &manager, id); });

    ComponentQuery<ParallaxComponent> parallaxQuery(manager);
    parallaxQuery.ForEach([dt](EntityID, ParallaxComponent &parallax) { parallax.Tick(dt); });

    ComponentQuery<TilemapComponent> tilemapQuery(manager);
    tilemapQuery.ForEach([&manager, dt](EntityID id, TilemapComponent &tilemap) { tilemap.Tick(dt, &manager, id); });
}

TE_REGISTER_SYSTEM("GameplayLogicSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateGameplayLogicSystem)
