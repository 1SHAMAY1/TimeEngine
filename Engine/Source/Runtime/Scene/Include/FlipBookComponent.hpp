#pragma once
#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "FlipBookAnimation.hpp"
#include "AnimationStateMachine2D.hpp"

TE_CLASS(Component, DisplayName = "FlipBook Component", Category = "2D Rendering", IconKey = "Assets/2D/FlipBookIcon")
class TE_API FlipBookComponent
{
public:
    GENERATED_BODY(FlipBookComponent)

    TE_PROPERTY(DisplayName = "Animation Asset")
    TEString AnimationAssetPath = "";
    TE_PROPERTY(DisplayName = "Playback Rate")
    float PlaybackRate = 1.0f;
    TE_PROPERTY(DisplayName = "Auto Play")
    bool AutoPlay = true;
    TE_PROPERTY(DisplayName = "Flip X")
    bool FlipX = false;
    TE_PROPERTY(DisplayName = "Flip Y")
    bool FlipY = false;

    FlipBookComponent() = default;
    ~FlipBookComponent() = default;

    void SetAnimation(const TERef<FlipBookAnimation> &anim) { m_Animation = anim; }
    TERef<FlipBookAnimation> GetAnimation() const { return m_Animation; }

    void Play() { m_IsPlaying = true; }
    void Pause() { m_IsPlaying = false; }
    void Resume() { m_IsPlaying = true; }
    void Stop()
    {
        m_IsPlaying = false;
        m_CurrentTime = 0.0f;
        m_CurrentFrame = 0;
    }
    bool IsPlaying() const { return m_IsPlaying; }

    size_t GetCurrentFrame() const { return m_CurrentFrame; }
    void SetCurrentFrame(size_t frame) { m_CurrentFrame = frame; }

    float GetCurrentTime() const { return m_CurrentTime; }
    void SetCurrentTime(float time) { m_CurrentTime = time; }

    const TEVector4 &GetCurrentUVRect() const { return m_CurrentUVRect; }
    void SetCurrentUVRect(const TEVector4 &uv) { m_CurrentUVRect = uv; }

private:
    TERef<FlipBookAnimation> m_Animation;
    float m_CurrentTime = 0.0f;
    size_t m_CurrentFrame = 0;
    TEVector4 m_CurrentUVRect = {0.0f, 0.0f, 1.0f, 1.0f};
    bool m_IsPlaying = true;
};

