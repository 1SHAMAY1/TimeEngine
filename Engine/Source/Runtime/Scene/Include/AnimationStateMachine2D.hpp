#pragma once
#include "PreRequisites.h"
#include "AnimationStateMachine.hpp"
#include "FlipBookAnimation.hpp"

class TE_API AnimationStateMachine2D : public AnimationStateMachine
{
public:
    AnimationStateMachine2D() = default;
    AnimationStateMachine2D(const TEString &name) : AnimationStateMachine(name) {}
    virtual ~AnimationStateMachine2D() override = default;

    virtual const TEString &GetType() const override { return s_AssetType2D; }
    virtual TEString GetDefaultExtension() const override { return ".teanimstate2d"; }

    void SetStateFlipBook(const TEString &stateName, const TERef<FlipBookAnimation> &flipBook)
    {
        m_FlipBooks[stateName] = flipBook;
    }

    TERef<FlipBookAnimation> GetStateFlipBook(const TEString &stateName) const
    {
        auto *fb = m_FlipBooks.Find(stateName);
        return fb ? *fb : nullptr;
    }

    const FlipBookFrame *GetCurrentFrame(const TEString &stateName, float stateTime = 0.0f) const
    {
        TERef<FlipBookAnimation> fb = GetStateFlipBook(stateName);
        return fb ? fb->GetFrameAtTime(stateTime) : nullptr;
    }

    const FlipBookFrame *GetCurrentFrame() const
    {
        return GetCurrentFrame(GetEntryState(), 0.0f);
    }

    TEString GetCurrentSprite(const TEString &stateName, float stateTime = 0.0f) const
    {
        if (const FlipBookFrame *frame = GetCurrentFrame(stateName, stateTime))
            return frame->TexturePath;
        if (const AnimStateNode *node = GetState(stateName))
            return node->AnimationAssetPath;
        return TEString();
    }

    TEString GetCurrentSprite() const
    {
        return GetCurrentSprite(GetEntryState(), 0.0f);
    }

private:
    inline static const TEString s_AssetType2D = "AnimationStateMachine2D";
    TEMap<TEString, TERef<FlipBookAnimation>> m_FlipBooks;
};
