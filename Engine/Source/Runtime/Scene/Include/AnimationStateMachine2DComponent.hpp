#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "AnimationStateMachine2D.hpp"
#include "FlipBookAnimation.hpp"

class TE_API AnimationStateMachine2DComponent : public TComponent
{
public:
    GENERATED_BODY(AnimationStateMachine2DComponent)

    TE_PROPERTY(TEString, StateMachineAssetPath, "State Machine Asset", "")
    TE_PROPERTY(TEString, CurrentState, "Current State", "Idle")
    TE_PROPERTY(float, PlaybackSpeed, "Playback Speed", 1.0f)
    TE_PROPERTY(bool, AutoPlay, "Auto Play", true)

    AnimationStateMachine2DComponent() = default;
    virtual ~AnimationStateMachine2DComponent() override = default;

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
        if (m_StateMachine) m_StateMachine->SetFloat(param, val);
    }

    void SetInt(const TEString &param, int val)
    {
        if (m_StateMachine) m_StateMachine->SetInt(param, val);
    }

    void SetBool(const TEString &param, bool val)
    {
        if (m_StateMachine) m_StateMachine->SetBool(param, val);
    }

    void SetTrigger(const TEString &param)
    {
        if (m_StateMachine) m_StateMachine->SetTrigger(param);
    }

    float GetCurrentTime() const { return m_CurrentTime; }
    void SetCurrentTime(float time) { m_CurrentTime = time; }

    size_t GetCurrentFrame() const { return m_CurrentFrame; }
    void SetCurrentFrame(size_t frame) { m_CurrentFrame = frame; }

    const TEVector4 &GetCurrentUVRect() const { return m_CurrentUVRect; }
    void SetCurrentUVRect(const TEVector4 &uv) { m_CurrentUVRect = uv; }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TERef<AnimationStateMachine2D> m_StateMachine;
    float m_CurrentTime = 0.0f;
    size_t m_CurrentFrame = 0;
    TEVector4 m_CurrentUVRect = {0.0f, 0.0f, 1.0f, 1.0f};
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(AnimationStateMachine2DComponent, "Animation State Machine 2D")
TE_REGISTER_PROPERTY(AnimationStateMachine2DComponent, TEString, StateMachineAssetPath, "State Machine Asset")
TE_REGISTER_PROPERTY(AnimationStateMachine2DComponent, TEString, CurrentState, "Current State")
TE_REGISTER_PROPERTY(AnimationStateMachine2DComponent, float, PlaybackSpeed, "Playback Speed")
TE_REGISTER_PROPERTY(AnimationStateMachine2DComponent, bool, AutoPlay, "Auto Play")
TE_REGISTER_PRESET(AnimationStateMachine2DComponent, "Animation State Machine 2D", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<AnimationStateMachine2DComponent>(id); })
#endif
