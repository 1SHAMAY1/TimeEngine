#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "StateTreeComponent.hpp"

void UpdateStateTreeSystem(EntityManager &manager, float dt)
{
    ComponentQuery<StateTreeComponent> stQuery(manager);
    stQuery.ForEach([&manager, dt](EntityID id, StateTreeComponent &st) { st.Tick(dt, &manager, id); });
}

// Rate-limited to 10 Hz via Ticker for deterministic AI evaluation
TE_REGISTER_SYSTEM("StateTreeSystem", ESystemPhase::Logic, ETickMode::RateLimited, 0.1f, UpdateStateTreeSystem)
