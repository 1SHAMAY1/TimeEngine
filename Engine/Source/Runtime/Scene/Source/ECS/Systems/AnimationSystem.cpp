#include "PreRequisites.h"
#include "ECS/SystemScheduler.hpp"
#include "ECS/Query.hpp"
#include "AnimatedSpriteComponent.hpp"
#include "FlipBookComponent.hpp"
#include "AnimationStateMachine2DComponent.hpp"

void UpdateAnimationSystem(EntityManager &manager, float dt)
{
    struct AnimChunkSlice
    {
        size_t Count = 0;
        AnimatedSpriteComponent *Data = nullptr;
    };

    TEArray<AnimChunkSlice> slices;
    ComponentQuery<AnimatedSpriteComponent> animQuery(manager);
    animQuery.ForEachChunk(
        [&slices](size_t count, const EntityID *, AnimatedSpriteComponent *anims)
        {
            if (count > 0 && anims)
                slices.Add({count, anims});
        });

    if (slices.IsEmpty())
        return;

    if (slices.Num() == 1)
    {
        AnimChunkSlice &s = slices[0];
        for (size_t i = 0; i < s.Count; ++i)
            s.Data[i].Tick(dt);
        return;
    }

    SystemScheduler::ParallelForChunks(slices.Num(),
                                       [&slices, dt](size_t chunkIdx)
                                       {
                                           AnimChunkSlice &s = slices[chunkIdx];
                                           for (size_t i = 0; i < s.Count; ++i)
                                               s.Data[i].Tick(dt);
                                       });
}

namespace
{
struct AnimationSystemAutoReg
{
    AnimationSystemAutoReg()
    {
        SystemDescriptor desc;
        desc.Name = "AnimationSystem";
        desc.Phase = ESystemPhase::Logic;
        desc.Func = UpdateAnimationSystem;
        desc.Mode = ETickMode::PerFrame;
        desc.Rate = 0.0f;
        desc.bRunOnMainThread = false;
        desc.WriteMask.Set(ComponentTypeID::Get<AnimatedSpriteComponent>());
        SystemScheduler::RegisterDescriptor(desc);
    }
};
static AnimationSystemAutoReg s_AnimationSystemAutoReg;
} // namespace
