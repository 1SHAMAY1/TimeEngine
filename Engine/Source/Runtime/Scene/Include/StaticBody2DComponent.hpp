#pragma once

#include "ComponentRegistry.hpp"
#include "RigidBody2DComponent.hpp"

TE_CLASS(Component, DisplayName = "StaticBody 2D Component", Category = "Physics & Collisions")
class TE_API StaticBody2DComponent
{
public:
    GENERATED_BODY(StaticBody2DComponent)

    TE_PROPERTY(DisplayName = "Enabled")
    bool Enabled = true;
};

