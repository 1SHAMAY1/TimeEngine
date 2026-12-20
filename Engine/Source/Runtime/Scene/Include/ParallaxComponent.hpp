#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

class TE_API ParallaxComponent : public TComponent
{
public:
    GENERATED_BODY(ParallaxComponent)

    TE_PROPERTY(TEVector2, ScrollFactor, "Scroll Factor", TEVector2(0.5f, 0.5f))
    TE_PROPERTY(TEVector2, AutoScrollSpeed, "Auto Scroll Speed", TEVector2(0.0f, 0.0f))
    TE_PROPERTY(bool, bInfiniteRepeatX, "Infinite Repeat X", false)
    TE_PROPERTY(bool, bInfiniteRepeatY, "Infinite Repeat Y", false)
    TE_PROPERTY(TEVector2, RepeatBounds, "Repeat Bounds Size", TEVector2(100.0f, 100.0f))

    ParallaxComponent() = default;
    ParallaxComponent(const TEVector2 &scrollFactor) : ScrollFactor(scrollFactor) {}
    virtual ~ParallaxComponent() override = default;

    virtual void Tick(float deltaTime) override
    {
        m_AccumulatedTime += deltaTime;
    }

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

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    float m_AccumulatedTime = 0.0f;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(ParallaxComponent, "Parallax Component")
TE_REGISTER_PROPERTY(ParallaxComponent, TEVector2, ScrollFactor, "Scroll Factor")
TE_REGISTER_PROPERTY(ParallaxComponent, TEVector2, AutoScrollSpeed, "Auto Scroll Speed")
TE_REGISTER_PROPERTY(ParallaxComponent, bool, bInfiniteRepeatX, "Infinite Repeat X")
TE_REGISTER_PROPERTY(ParallaxComponent, bool, bInfiniteRepeatY, "Infinite Repeat Y")
TE_REGISTER_PROPERTY(ParallaxComponent, TEVector2, RepeatBounds, "Repeat Bounds Size")
TE_REGISTER_PRESET(ParallaxComponent, "Parallax Layer", "2D Rendering",
                  [](EntityID id, EntityManager *em) { em->AddComponent<ParallaxComponent>(id); })
#endif
