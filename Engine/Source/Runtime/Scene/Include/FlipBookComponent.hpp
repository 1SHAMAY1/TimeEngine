#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "FlipBookAnimation.hpp"
#include "AnimationStateMachine2D.hpp"

class TE_API FlipBookComponent : public TComponent
{
public:
    GENERATED_BODY(FlipBookComponent)

    TE_PROPERTY(TEString, AnimationAssetPath, "Animation Asset", "")
    TE_PROPERTY(float, PlaybackRate, "Playback Rate", 1.0f)
    TE_PROPERTY(bool, AutoPlay, "Auto Play", true)
    TE_PROPERTY(bool, FlipX, "Flip X", false)
    TE_PROPERTY(bool, FlipY, "Flip Y", false)

    FlipBookComponent() = default;
    virtual ~FlipBookComponent() override = default;

    void SetAnimation(const TERef<FlipBookAnimation> &anim) { m_Animation = anim; }
    TERef<FlipBookAnimation> GetAnimation() const { return m_Animation; }

    void Play() { m_IsPlaying = true; }
    void Pause() { m_IsPlaying = false; }
    void Resume() { m_IsPlaying = true; }
    void Stop() { m_IsPlaying = false; m_CurrentTime = 0.0f; m_CurrentFrame = 0; }
    bool IsPlaying() const { return m_IsPlaying; }

    size_t GetCurrentFrame() const { return m_CurrentFrame; }
    void SetCurrentFrame(size_t frame) { m_CurrentFrame = frame; }

    float GetCurrentTime() const { return m_CurrentTime; }
    void SetCurrentTime(float time) { m_CurrentTime = time; }

    const TEVector4 &GetCurrentUVRect() const { return m_CurrentUVRect; }
    void SetCurrentUVRect(const TEVector4 &uv) { m_CurrentUVRect = uv; }

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    TERef<FlipBookAnimation> m_Animation;
    float m_CurrentTime = 0.0f;
    size_t m_CurrentFrame = 0;
    TEVector4 m_CurrentUVRect = {0.0f, 0.0f, 1.0f, 1.0f};
    bool m_IsPlaying = true;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(FlipBookComponent, "FlipBook Component")
TE_REGISTER_PROPERTY(FlipBookComponent, TEString, AnimationAssetPath, "Animation Asset")
TE_REGISTER_PROPERTY(FlipBookComponent, float, PlaybackRate, "Playback Rate")
TE_REGISTER_PROPERTY(FlipBookComponent, bool, AutoPlay, "Auto Play")
TE_REGISTER_PROPERTY(FlipBookComponent, bool, FlipX, "Flip X")
TE_REGISTER_PROPERTY(FlipBookComponent, bool, FlipY, "Flip Y")
TE_REGISTER_PRESET(FlipBookComponent, "FlipBook 2D", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<FlipBookComponent>(id); })
#endif
