#pragma once

#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Visibility Notifier Component", Category = "Utility")
class TE_API VisibilityNotifierComponent
{
public:
    GENERATED_BODY(VisibilityNotifierComponent)

    TE_PROPERTY()
    TEVector2 BoundsSize = {32.0f, 32.0f};

    VisibilityNotifierComponent() = default;
    ~VisibilityNotifierComponent() = default;

    bool IsOnScreen() const { return m_bIsOnScreen; }

    void Tick(float deltaTime, EntityManager *em = nullptr, EntityID ownerID = NullEntity);

private:
    bool m_bIsOnScreen = false;
};

