#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Visibility Notifier Component")
class TE_API VisibilityNotifierComponent : public TComponent
{
public:
    GENERATED_BODY(VisibilityNotifierComponent)

    TE_PROPERTY()
    TEVector2 BoundsSize = {32.0f, 32.0f};

    VisibilityNotifierComponent() = default;
    virtual ~VisibilityNotifierComponent() override = default;

    bool IsOnScreen() const { return m_bIsOnScreen; }

    virtual void Tick(float deltaTime) override;

    virtual TEString GetClassName() const override { return StaticClassName; }

private:
    bool m_bIsOnScreen = false;
};

#ifdef TE_EDITOR
TE_REGISTER_PRESET(VisibilityNotifierPreset, "Visibility Notifier", "Utility",
                   [](EntityID id, EntityManager *em) { em->AddComponent<VisibilityNotifierComponent>(id); })
#endif
