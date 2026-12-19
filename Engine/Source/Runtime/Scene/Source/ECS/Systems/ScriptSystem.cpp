#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "EntityManager.hpp"
#include "TComponent.hpp"

void UpdateScriptSystem(EntityManager &manager, float dt)
{
    // Dispatch scripts across all entity components exactly once per frame
    const auto &aliveEntities = manager.GetAliveEntities();
    for (EntityID id : aliveEntities)
    {
        auto comps = manager.GetAllComponents(id);
        for (auto *comp : comps)
        {
            if (comp)
            {
                comp->DispatchScriptUpdate(dt);
            }
        }
    }
}

TE_REGISTER_SYSTEM("ScriptSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateScriptSystem)
