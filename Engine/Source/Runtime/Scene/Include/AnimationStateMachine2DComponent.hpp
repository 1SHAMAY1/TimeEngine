#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"

TE_CLASS(Component, DisplayName = "Animation State Machine 2D", Category = "2D Rendering",
         IconKey = "Assets/Gameplay/AnimationStateMachineIcon")
class TE_API AnimationStateMachine2DComponent
{
public:
    GENERATED_BODY(AnimationStateMachine2DComponent)

    TE_PROPERTY(DisplayName = "State Machine Asset")
    TEString StateMachineAssetPath = "";
    TE_PROPERTY(DisplayName = "Current State")
    TEString CurrentState = "Idle";
    TE_PROPERTY(DisplayName = "Playback Speed")
    float PlaybackSpeed = 1.0f;
    TE_PROPERTY(DisplayName = "Auto Play")
    bool AutoPlay = true;

    AnimationStateMachine2DComponent() = default;
    ~AnimationStateMachine2DComponent() = default;

    void SetStateMachine(const TERef<AnimationStateMachine2D> &sm)
    {
        m_StateMachine = sm;
        if (sm)
        {
            CurrentState = sm->GetEntryState();
            m_CurrentTime = 0.0f;
        }
    }

    TERef<AnimationStateMachine2D> GetStateMachine() const { return m_StateMachine; }

    void SetFloat(const TEString &param, float val)
    {
        if (m_StateMachine)
            m_StateMachine->SetFloat(param, val);
    }

    void SetInt(const TEString &param, int val)
    {
        if (m_StateMachine)
            m_StateMachine->SetInt(param, val);
    }

    void SetBool(const TEString &param, bool val)
    {
        if (m_StateMachine)
            m_StateMachine->SetBool(param, val);
    }

    void SetTrigger(const TEString &param)
    {
        if (m_StateMachine)
            m_StateMachine->SetTrigger(param);
    }

    float GetCurrentTime() const { return m_CurrentTime; }
    void SetCurrentTime(float time) { m_CurrentTime = time; }

    size_t GetCurrentFrame() const { return m_CurrentFrame; }
    void SetCurrentFrame(size_t frame) { m_CurrentFrame = frame; }

    const TEVector4 &GetCurrentUVRect() const { return m_CurrentUVRect; }
    void SetCurrentUVRect(const TEVector4 &uv) { m_CurrentUVRect = uv; }

private:
    TERef<AnimationStateMachine2D> m_StateMachine;
    float m_CurrentTime = 0.0f;
    size_t m_CurrentFrame = 0;
    TEVector4 m_CurrentUVRect = {0.0f, 0.0f, 1.0f, 1.0f};
};
