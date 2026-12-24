#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "NavigationAgent2DComponent.hpp"

void UpdateNavigationSystem(EntityManager &manager, float dt)
{
    ComponentQuery<NavigationAgent2DComponent> navQuery(manager);
    navQuery.ForEach([dt](EntityID, NavigationAgent2DComponent &nav) { nav.Tick(dt); });
}

// Rate-limited to 10 Hz via Ticker for clean, low-overhead pathfinding updates
TE_REGISTER_SYSTEM("NavigationSystem", ESystemPhase::Logic, ETickMode::RateLimited, 0.1f, UpdateNavigationSystem)
