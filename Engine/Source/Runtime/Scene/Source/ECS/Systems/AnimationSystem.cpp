#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "AnimatedSpriteComponent.hpp"
#include "FlipBookComponent.hpp"
#include "AnimationStateMachine2DComponent.hpp"

void UpdateAnimationSystem(EntityManager &manager, float dt)
{
    ComponentQuery<AnimatedSpriteComponent> animQuery(manager);
    animQuery.ForEach([dt](EntityID, AnimatedSpriteComponent &anim) { anim.Tick(dt); });

    ComponentQuery<FlipBookComponent> flipQuery(manager);
    flipQuery.ForEach([dt](EntityID, FlipBookComponent &fb) { fb.Tick(dt); });

    ComponentQuery<AnimationStateMachine2DComponent> asmQuery(manager);
    asmQuery.ForEach([dt](EntityID, AnimationStateMachine2DComponent &asmComp) { asmComp.Tick(dt); });
}

TE_REGISTER_SYSTEM("AnimationSystem", ESystemPhase::Logic, ETickMode::PerFrame, 0.0f, UpdateAnimationSystem)
