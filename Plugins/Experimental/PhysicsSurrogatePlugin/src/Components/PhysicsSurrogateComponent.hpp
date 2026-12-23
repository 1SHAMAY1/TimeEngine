#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Physics Surrogate Component")
class PhysicsSurrogateComponent : public TComponent
{
public:
    GENERATED_BODY(PhysicsSurrogateComponent)

    TE_PROPERTY(float, Damping, "Damping", 0.95f)
    TE_PROPERTY(float, Elasticity, "Elasticity", 0.8f)

    virtual TEString GetClassName() const override { return StaticClassName; }

    void OnUpdate(float dt);
};


