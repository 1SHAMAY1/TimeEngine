#pragma once

#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "FlipBookAnimation.hpp"

struct TE_API AnimationStateMachine2D : public AnimationStateMachine
{
    AnimationStateMachine2D() = default;
    explicit AnimationStateMachine2D(const TEString &name) : AnimationStateMachine(name) {}

    void SetStateFlipBook(const TEString &stateName, const TERef<FlipBookAnimation> &flipBook)
    {
        FlipBooks[stateName] = flipBook;
    }

    TERef<FlipBookAnimation> GetStateFlipBook(const TEString &stateName) const
    {
        auto *fb = FlipBooks.Find(stateName);
        return fb ? *fb : nullptr;
    }

    const FlipBookFrame *GetCurrentFrame(const TEString &stateName, float32 stateTime = 0.0f) const
    {
        TERef<FlipBookAnimation> fb = GetStateFlipBook(stateName);
        return fb ? fb->GetFrameAtTime(stateTime) : nullptr;
    }

    const FlipBookFrame *GetCurrentFrame() const { return GetCurrentFrame(GetEntryState(), 0.0f); }

    TEString GetCurrentSprite(const TEString &stateName, float32 stateTime = 0.0f) const
    {
        if (const FlipBookFrame *frame = GetCurrentFrame(stateName, stateTime))
            return frame->TexturePath;
        if (const AnimStateNode *node = GetState(stateName))
            return node->AnimationAssetPath;
        return TEString();
    }

    TEString GetCurrentSprite() const { return GetCurrentSprite(GetEntryState(), 0.0f); }

    TEMap<TEString, TERef<FlipBookAnimation>> FlipBooks;
};
