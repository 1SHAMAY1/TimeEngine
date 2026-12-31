#pragma once

#include "AssetWorld.hpp"
#include "ComponentRegistry.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"

struct AnimationClip
{
    TEString Name = "Idle";
    AssetHandle AtlasHandle = 0;
    TEArray<int> FrameIndices;
    float FrameDuration = 0.1f;
    bool Loop = true;
    bool PingPong = false;
};

TE_CLASS(Component, DisplayName = "Animated Sprite Component", Category = "2D Rendering", IconKey = "Assets/2D/SpriteSheetIcon")
class TE_API AnimatedSpriteComponent
{
public:
    GENERATED_BODY(AnimatedSpriteComponent)

    TE_PROPERTY(DisplayName = "Current Clip")
    TEString CurrentClipName = "Idle";
    TE_PROPERTY(DisplayName = "Sprite Sheet Path")
    TEString SpriteSheetPath = "";
    TE_PROPERTY(DisplayName = "Sprite Sheet")
    AssetHandle SpriteSheetHandle = 0;
    TE_PROPERTY(DisplayName = "Color")
    TEColor Color = TEColor::White();
    TE_PROPERTY(DisplayName = "Playback Speed")
    float PlaybackSpeed = 1.0f;
    TE_PROPERTY(DisplayName = "Auto Play")
    bool AutoPlay = true;
    TE_PROPERTY(DisplayName = "Flip X")
    bool FlipX = false;
    TE_PROPERTY(DisplayName = "Flip Y")
    bool FlipY = false;

    AnimatedSpriteComponent();
    ~AnimatedSpriteComponent() = default;

    void OnAttach();
    void Tick(float deltaTime);
    void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                  const TERef<class Material> &material) const;

    void Play(const TEString &clipName);
    void Pause();
    void Resume();
    void Stop();
    bool IsPlaying() const { return m_IsPlaying; }

    void AddClip(const AnimationClip &clip);
    const AnimationClip *GetClip(const TEString &name) const;

    int GetCurrentFrameIndex() const { return m_CurrentFrameIndex; }
    TEVector4 GetCurrentUVRect() const;

private:
    TEMap<TEString, AnimationClip> m_Clips;
    float m_FrameTimer = 0.0f;
    int m_CurrentFrameIndex = 0;
    bool m_IsPlaying = true;
    bool m_IsReversing = false;
};

