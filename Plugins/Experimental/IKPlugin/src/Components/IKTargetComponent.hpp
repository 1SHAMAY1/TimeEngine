#pragma once

#include "PreRequisites.h"
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

class IKTarget2DComponent : public TComponent
{
public:
    GENERATED_BODY(IKTarget2DComponent)

    TE_PROPERTY(bool, Enabled, "Enabled", true)
    TE_PROPERTY(TEString, TargetTag, "Target Tag", "PlayerHandTarget")
    TE_PROPERTY(TEVector2, TargetPositionOffset, "Offset", TEVector2(0.0f, 0.0f))

    virtual ~IKTarget2DComponent() override = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    void OnUpdate(float dt);
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(IKTarget2DComponent, "IK Target 2D")
TE_REGISTER_PROPERTY(IKTarget2DComponent, bool, Enabled, "Enabled")
TE_REGISTER_PROPERTY(IKTarget2DComponent, TEString, TargetTag, "Target Tag")
TE_REGISTER_PROPERTY(IKTarget2DComponent, TEVector2, TargetPositionOffset, "Offset")
#endif
