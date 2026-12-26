#pragma once

#include "ComponentRegistry.hpp"
#include "MathUtils.hpp"

TE_CLASS(Component, DisplayName = "Physics Surrogate Component")
class PhysicsSurrogateComponent
{
public:
    GENERATED_BODY(PhysicsSurrogateComponent)

    TE_PROPERTY(DisplayName = "Damping")
    float Damping = 0.95f;
    TE_PROPERTY(DisplayName = "Elasticity")
    float Elasticity = 0.8f;

    void OnUpdate(float dt);
};
