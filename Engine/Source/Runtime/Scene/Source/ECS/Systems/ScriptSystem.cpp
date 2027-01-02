#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/ScriptComponent.hpp"
#include "EntityManager.hpp"

void UpdateScriptSystem(EntityManager &manager, float dt)
{
    ComponentQuery<ScriptComponent> query(manager);
    query.ForEach([dt](EntityID, ScriptComponent &sc) { sc.DispatchUpdate(dt); });
}

TE_REGISTER_SYSTEM("ScriptSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateScriptSystem)
