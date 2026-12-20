#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

TE_CLASS()
class TE_API VisibilityNotifierComponent : public TComponent
{
public:
    TE_PROPERTY()
    TEVector2 BoundsSize = {32.0f, 32.0f};

    VisibilityNotifierComponent() = default;
    virtual ~VisibilityNotifierComponent() override = default;

    bool IsOnScreen() const { return m_bIsOnScreen; }

    virtual void Tick(float deltaTime) override;

    inline static const TEString StaticClassName = "VisibilityNotifierComponent";
    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    bool m_bIsOnScreen = false;
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(VisibilityNotifierComponent, "Visibility Notifier Component")
TE_REGISTER_PROPERTY(VisibilityNotifierComponent, TEVector2, BoundsSize, "Bounds Size")
TE_REGISTER_PRESET(VisibilityNotifierPreset, "Visibility Notifier", "Utility",
                  [](EntityID id, EntityManager *em) { em->AddComponent<VisibilityNotifierComponent>(id); })
#endif
