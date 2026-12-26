#pragma once
#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Parallax Component", Category = "2D Rendering")
class TE_API ParallaxComponent
{
public:
    GENERATED_BODY(ParallaxComponent)

    TE_PROPERTY(DisplayName = "Scroll Factor")
    TEVector2 ScrollFactor = TEVector2(0.5f, 0.5f);
    TE_PROPERTY(DisplayName = "Auto Scroll Speed")
    TEVector2 AutoScrollSpeed = TEVector2(0.0f, 0.0f);
    TE_PROPERTY(DisplayName = "Infinite Repeat X")
    bool bInfiniteRepeatX = false;
    TE_PROPERTY(DisplayName = "Infinite Repeat Y")
    bool bInfiniteRepeatY = false;
    TE_PROPERTY(DisplayName = "Repeat Bounds Size")
    TEVector2 RepeatBounds = TEVector2(100.0f, 100.0f);

    ParallaxComponent() = default;
    ParallaxComponent(const TEVector2 &scrollFactor) : ScrollFactor(scrollFactor) {}
    ~ParallaxComponent() = default;

    void Tick(float deltaTime) { m_AccumulatedTime += deltaTime; }

    // Calculates the effective offset for this parallax layer given primary camera position
    TEVector2 CalculateLayerPosition(const TEVector2 &cameraPos) const
    {
        // P_layer = P_cam * (1 - Factor) + AutoScroll * time
        TEVector2 offset;
        offset.x = cameraPos.x * (1.0f - ScrollFactor.x) + AutoScrollSpeed.x * m_AccumulatedTime;
        offset.y = cameraPos.y * (1.0f - ScrollFactor.y) + AutoScrollSpeed.y * m_AccumulatedTime;

        if (bInfiniteRepeatX && RepeatBounds.x > 0.0001f)
        {
            offset.x = Mod(offset.x, RepeatBounds.x);
        }

        if (bInfiniteRepeatY && RepeatBounds.y > 0.0001f)
        {
            offset.y = Mod(offset.y, RepeatBounds.y);
        }

        return offset;
    }

private:
    float m_AccumulatedTime = 0.0f;
};

