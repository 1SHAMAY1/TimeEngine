#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "MathUtils.hpp"

class PhysicsSurrogateComponent : public TComponent
{
public:
    GENERATED_BODY(PhysicsSurrogateComponent)

    TE_PROPERTY(float, Damping, "Damping", 0.95f)
    TE_PROPERTY(float, Elasticity, "Elasticity", 0.8f)

    virtual TEString GetClassName() const override { return StaticClassName; }

    void OnUpdate(float dt);
};

#ifdef TE_EDITOR
TE_REGISTER_COMPONENT(PhysicsSurrogateComponent, "Physics Surrogate Component")
TE_REGISTER_PROPERTY(PhysicsSurrogateComponent, float, Damping, "Damping")
TE_REGISTER_PROPERTY(PhysicsSurrogateComponent, float, Elasticity, "Elasticity")
#endif
