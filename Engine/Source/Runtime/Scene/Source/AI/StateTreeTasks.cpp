#include "PreRequisites.h"
#include "AI/StateTreeTasks.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "AnimatedSpriteComponent.hpp"
#include "AudioSource2DComponent.hpp"
#include "EntityManager.hpp"
#include "NavigationAgent2DComponent.hpp"
#include "TagComponent.hpp"

#if defined(TE_HAS_PLUGIN_GAMEPLAYTAGPLUGIN) || defined(TE_PLUGIN_GAMEPLAYTAGPLUGIN)
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTag.hpp"
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTagComponent.hpp"
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTagContainer.hpp"
#include "../../../../../../Plugins/Experimental/GameplayTagPlugin/src/GameplayTagManager.hpp"
#endif

// =============================================================================
// 1. STMoveToPositionTask
// =============================================================================
static void STMoveToPosition_Enter(STMoveToPositionTask &p, Entity agent)
{
    if (!agent.IsValid())
        return;
    if (auto *nav = agent.GetComponent<NavigationAgent2DComponent>())
        nav->SetTarget(p.TargetPosition);
}

static StateTaskStatus STMoveToPosition_Tick(STMoveToPositionTask &, Entity agent, float)
{
    if (!agent.IsValid())
        return StateTaskStatus::Failed;
    auto *nav = agent.GetComponent<NavigationAgent2DComponent>();
    if (!nav)
        return StateTaskStatus::Failed;
    return nav->HasReachedTarget() ? StateTaskStatus::Succeeded : StateTaskStatus::Running;
}

static void STMoveToPosition_Exit(STMoveToPositionTask &, Entity agent)
{
    if (agent.IsValid())
    {
        if (auto *nav = agent.GetComponent<NavigationAgent2DComponent>())
            nav->StopNavigation();
    }
}

TE_REGISTER_STATETREE_TASK(STMoveToPositionTask,
                           MakeStateTreeTaskDesc<STMoveToPositionTask>("STMoveToPositionTask", "Move To Position",
                                                                       "Navigation", "STMoveToPositionTask",
                                                                       &STMoveToPosition_Enter, &STMoveToPosition_Tick,
                                                                       &STMoveToPosition_Exit))

// =============================================================================
// 2. STMoveToEntityTask
// =============================================================================
static void STMoveToEntity_Enter(STMoveToEntityTask &p, Entity agent)
{
    if (!agent.IsValid())
        return;
    auto *nav = agent.GetComponent<NavigationAgent2DComponent>();
    if (!nav)
        return;

    if (p.TargetEntityID != 0)
    {
        nav->SetTargetEntity(p.TargetEntityID);
    }
    else if (!p.TargetEntityName.IsEmpty())
    {
        if (auto *em = agent.GetEntityManager())
        {
            bool found = false;
            ComponentQuery<TagComponent> tagQuery(*em);
            tagQuery.ForEach(
                [&](EntityID id, TagComponent &tagComp)
                {
                    if (!found && tagComp.Tag == p.TargetEntityName)
                    {
                        p.TargetEntityID = id;
                        nav->SetTargetEntity(id);
                        found = true;
                    }
                });
        }
    }
}

static StateTaskStatus STMoveToEntity_Tick(STMoveToEntityTask &, Entity agent, float)
{
    if (!agent.IsValid())
        return StateTaskStatus::Failed;
    auto *nav = agent.GetComponent<NavigationAgent2DComponent>();
    if (!nav)
        return StateTaskStatus::Failed;
    return nav->HasReachedTarget() ? StateTaskStatus::Succeeded : StateTaskStatus::Running;
}

static void STMoveToEntity_Exit(STMoveToEntityTask &, Entity agent)
{
    if (agent.IsValid())
    {
        if (auto *nav = agent.GetComponent<NavigationAgent2DComponent>())
            nav->StopNavigation();
    }
}

TE_REGISTER_STATETREE_TASK(STMoveToEntityTask,
                           MakeStateTreeTaskDesc<STMoveToEntityTask>("STMoveToEntityTask", "Move To Entity",
                                                                     "Navigation", "STMoveToEntityTask",
                                                                     &STMoveToEntity_Enter, &STMoveToEntity_Tick,
                                                                     &STMoveToEntity_Exit))

// =============================================================================
// 3. STPlayAnimationTask
// =============================================================================
static void STPlayAnimation_Enter(STPlayAnimationTask &p, Entity agent)
{
    if (!agent.IsValid())
        return;
    if (auto *anim = agent.GetComponent<AnimatedSpriteComponent>())
        anim->Play(p.ClipName);
}

static StateTaskStatus STPlayAnimation_Tick(STPlayAnimationTask &, Entity, float) { return StateTaskStatus::Running; }

TE_REGISTER_STATETREE_TASK(STPlayAnimationTask,
                           MakeStateTreeTaskDesc<STPlayAnimationTask>("STPlayAnimationTask", "Play Animation",
                                                                      "Animation", "STPlayAnimationTask",
                                                                      &STPlayAnimation_Enter, &STPlayAnimation_Tick,
                                                                      nullptr))

// =============================================================================
// 4. STWaitTask
// =============================================================================
static void STWait_Enter(STWaitTask &p, Entity) { p.Elapsed = 0.0f; }

static StateTaskStatus STWait_Tick(STWaitTask &p, Entity, float dt)
{
    p.Elapsed += dt;
    return (p.Elapsed >= p.Duration) ? StateTaskStatus::Succeeded : StateTaskStatus::Running;
}

static void STWait_Exit(STWaitTask &p, Entity) { p.Elapsed = 0.0f; }

TE_REGISTER_STATETREE_TASK(STWaitTask,
                           MakeStateTreeTaskDesc<STWaitTask>("STWaitTask", "Wait", "Timing", "STWaitTask",
                                                             &STWait_Enter, &STWait_Tick, &STWait_Exit))

// =============================================================================
// 5. STLookAtTask
// =============================================================================
static StateTaskStatus STLookAt_Tick(STLookAtTask &p, Entity agent, float)
{
    if (!agent.IsValid() || p.TargetEntityID == 0)
        return StateTaskStatus::Failed;

    Entity target(p.TargetEntityID, agent.GetEntityManager());
    if (!target.IsValid())
        return StateTaskStatus::Failed;

    const auto &agentT = agent.GetTransform();
    const auto &targetT = target.GetTransform();
    float dx = targetT.Position.x - agentT.Position.x;
    float dy = targetT.Position.y - agentT.Position.y;
    float angle = Atan2(dy, dx) * (180.0f / 3.14159265f);
    agent.GetTransform().Rotation.Yaw = angle;
    return StateTaskStatus::Running;
}

TE_REGISTER_STATETREE_TASK(STLookAtTask,
                           MakeStateTreeTaskDesc<STLookAtTask>("STLookAtTask", "Look At Entity", "Transform",
                                                               "STLookAtTask", nullptr, &STLookAt_Tick, nullptr))

// =============================================================================
// 6. STPlaySoundTask
// =============================================================================
static void STPlaySound_Enter(STPlaySoundTask &p, Entity agent)
{
    if (!agent.IsValid() || p.SoundClip.IsEmpty())
        return;
    if (auto *audio = agent.GetComponent<AudioSource2DComponent>())
        audio->Play();
}

static StateTaskStatus STPlaySound_Tick(STPlaySoundTask &, Entity, float) { return StateTaskStatus::Succeeded; }

TE_REGISTER_STATETREE_TASK(STPlaySoundTask,
                           MakeStateTreeTaskDesc<STPlaySoundTask>("STPlaySoundTask", "Play Sound", "Audio",
                                                                  "STPlaySoundTask", &STPlaySound_Enter,
                                                                  &STPlaySound_Tick, nullptr))

// =============================================================================
// 7. STExecuteTScriptTask
// =============================================================================
static void STExecuteTScript_Enter(STExecuteTScriptTask &, Entity agent)
{
    if (agent.IsValid())
    {
        for (auto &script : agent.GetScripts())
            script.DispatchTimer("on_state_enter");
    }
}

static StateTaskStatus STExecuteTScript_Tick(STExecuteTScriptTask &p, Entity agent, float)
{
    if (agent.IsValid())
    {
        for (auto &script : agent.GetScripts())
            script.DispatchTimer(p.FunctionName);
    }
    return StateTaskStatus::Running;
}

static void STExecuteTScript_Exit(STExecuteTScriptTask &, Entity agent)
{
    if (agent.IsValid())
    {
        for (auto &script : agent.GetScripts())
            script.DispatchTimer("on_state_exit");
    }
}

TE_REGISTER_STATETREE_TASK(STExecuteTScriptTask,
                           MakeStateTreeTaskDesc<STExecuteTScriptTask>("STExecuteTScriptTask", "Execute TScript",
                                                                       "Scripting", "STExecuteTScriptTask",
                                                                       &STExecuteTScript_Enter, &STExecuteTScript_Tick,
                                                                       &STExecuteTScript_Exit))

// =============================================================================
// 8. STSetTagTask
// =============================================================================
static void STSetTag_Enter(STSetTagTask &p, Entity agent)
{
    (void)p;
    (void)agent;
#if defined(TE_HAS_PLUGIN_GAMEPLAYTAGPLUGIN) || defined(TE_PLUGIN_GAMEPLAYTAGPLUGIN)
    if (agent.IsValid())
    {
        if (auto *tagComp = agent.GetComponent<GameplayTagComponent>())
        {
            if (!p.AddTag.IsEmpty())
                tagComp->has_tag(p.AddTag.c_str());
        }
    }
#endif
}

static StateTaskStatus STSetTag_Tick(STSetTagTask &, Entity, float) { return StateTaskStatus::Succeeded; }

static void STSetTag_Exit(STSetTagTask &, Entity agent)
{
    (void)agent;
#if defined(TE_HAS_PLUGIN_GAMEPLAYTAGPLUGIN) || defined(TE_PLUGIN_GAMEPLAYTAGPLUGIN)
    if (agent.IsValid())
    {
        if (auto *tagComp = agent.GetComponent<GameplayTagComponent>())
        {
            (void)tagComp;
        }
    }
#endif
}

TE_REGISTER_STATETREE_TASK(STSetTagTask,
                           MakeStateTreeTaskDesc<STSetTagTask>("STSetTagTask", "Set Gameplay Tag", "Tags",
                                                               "STSetTagTask", &STSetTag_Enter, &STSetTag_Tick,
                                                               &STSetTag_Exit))

// =============================================================================
// 9. STDebugLogTask
// =============================================================================
static void STDebugLog_Enter(STDebugLogTask &p, Entity) { TE_CORE_INFO("[StateTree] {0}", p.Message.c_str()); }

static StateTaskStatus STDebugLog_Tick(STDebugLogTask &, Entity, float) { return StateTaskStatus::Succeeded; }

TE_REGISTER_STATETREE_TASK(STDebugLogTask,
                           MakeStateTreeTaskDesc<STDebugLogTask>("STDebugLogTask", "Debug Log", "Debug",
                                                                 "STDebugLogTask", &STDebugLog_Enter, &STDebugLog_Tick,
                                                                 nullptr))

// =============================================================================
// Zero-Hardcode Table-Driven Wrappers
// =============================================================================
TEArray<TEString> GetRegisteredStateTaskTypes() { return StateTreeNodeRegistry::GetRegisteredTaskTypes(); }

StateTreeTaskInstance CreateStateTaskByType(const TEString &typeName)
{
    return StateTreeNodeRegistry::CreateTaskInstance(typeName);
}
