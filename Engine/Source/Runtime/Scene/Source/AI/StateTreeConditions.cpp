#include "PreRequisites.h"
#include "AI/StateTreeConditions.hpp"
#include "Log.h"
#include "EntityManager.hpp"
#include "TagComponent.hpp"

#if defined(TE_HAS_PLUGIN_GAMEPLAYTAGPLUGIN) || defined(TE_PLUGIN_GAMEPLAYTAGPLUGIN)
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTag.hpp"
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTagComponent.hpp"
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTagContainer.hpp"
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTagManager.hpp"
#endif

// =============================================================================
// 1. STDistanceCondition
// =============================================================================
static bool STDistance_Evaluate(const STDistanceCondition &p, Entity agent)
{
    if (!agent.IsValid())
        return false;

    Entity target;
    if (p.TargetEntityID != 0)
    {
        target = Entity(p.TargetEntityID, agent.GetEntityManager());
    }
    else if (!p.TargetEntityName.IsEmpty())
    {
        if (auto *em = agent.GetEntityManager())
        {
            ComponentQuery<TagComponent> tagQuery(*em);
            tagQuery.ForEach(
                [&](EntityID id, TagComponent &tagComp)
                {
                    if (!target.IsValid() && tagComp.Tag == p.TargetEntityName)
                        target = Entity(id, em);
                });
        }
    }

    if (!target.IsValid())
        return false;

    const auto &aT = agent.GetTransform();
    const auto &tT = target.GetTransform();
    float dx = tT.Position.x - aT.Position.x;
    float dy = tT.Position.y - aT.Position.y;
    float dist = Sqrt(dx * dx + dy * dy);
    return (dist >= p.MinDistance && dist <= p.MaxDistance);
}

TE_REGISTER_STATETREE_CONDITION(STDistanceCondition,
                                MakeStateTreeConditionDesc<STDistanceCondition>("STDistanceCondition", "Distance Check",
                                                                                "Spatial", "STDistanceCondition",
                                                                                &STDistance_Evaluate))

// =============================================================================
// 2. STHealthCondition
// =============================================================================
static bool STHealth_Evaluate(const STHealthCondition &, Entity) { return true; }

TE_REGISTER_STATETREE_CONDITION(STHealthCondition,
                                MakeStateTreeConditionDesc<STHealthCondition>("STHealthCondition", "Health Range",
                                                                              "Gameplay", "STHealthCondition",
                                                                              &STHealth_Evaluate))

// =============================================================================
// 3. STHasTagCondition
// =============================================================================
static bool STHasTag_Evaluate(const STHasTagCondition &p, Entity agent)
{
    (void)p;
    (void)agent;
#if defined(TE_HAS_PLUGIN_GAMEPLAYTAGPLUGIN) || defined(TE_PLUGIN_GAMEPLAYTAGPLUGIN)
    if (!agent.IsValid())
        return false;
    if (auto *tagComp = agent.GetComponent<GameplayTagComponent>())
        return tagComp->has_tag(p.TagPath.c_str());
#endif
    return false;
}

TE_REGISTER_STATETREE_CONDITION(STHasTagCondition,
                                MakeStateTreeConditionDesc<STHasTagCondition>("STHasTagCondition", "Has Gameplay Tag",
                                                                              "Tags", "STHasTagCondition",
                                                                              &STHasTag_Evaluate))

// =============================================================================
// 4. STHasLineOfSightCondition
// =============================================================================
static bool STHasLineOfSight_Evaluate(const STHasLineOfSightCondition &, Entity agent) { return agent.IsValid(); }

TE_REGISTER_STATETREE_CONDITION(STHasLineOfSightCondition,
                                MakeStateTreeConditionDesc<STHasLineOfSightCondition>("STHasLineOfSightCondition",
                                                                                      "Has Line of Sight", "Perception",
                                                                                      "STHasLineOfSightCondition",
                                                                                      &STHasLineOfSight_Evaluate))

// =============================================================================
// 5. STTimerCondition
// =============================================================================
static bool STTimer_Evaluate(const STTimerCondition &, Entity) { return true; }

TE_REGISTER_STATETREE_CONDITION(STTimerCondition,
                                MakeStateTreeConditionDesc<STTimerCondition>("STTimerCondition", "Timer Elapsed",
                                                                             "Timing", "STTimerCondition",
                                                                             &STTimer_Evaluate))

// =============================================================================
// 6. STTScriptCondition
// =============================================================================
static bool STTScript_Evaluate(const STTScriptCondition &, Entity) { return true; }

TE_REGISTER_STATETREE_CONDITION(STTScriptCondition,
                                MakeStateTreeConditionDesc<STTScriptCondition>("STTScriptCondition", "TScript Predicate",
                                                                               "Scripting", "STTScriptCondition",
                                                                               &STTScript_Evaluate))

// =============================================================================
// Zero-Hardcode Table-Driven Wrappers
// =============================================================================
TEArray<TEString> GetRegisteredStateConditionTypes() { return StateTreeNodeRegistry::GetRegisteredConditionTypes(); }

StateTreeConditionInstance CreateStateConditionByType(const TEString &typeName)
{
    return StateTreeNodeRegistry::CreateConditionInstance(typeName);
}
