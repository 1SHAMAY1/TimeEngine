#pragma once
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_STRUCT()
struct TE_API ProjectPhysicsConfig
{
    GENERATED_BODY(ProjectPhysicsConfig)

    TE_PROPERTY(DisplayName = "Gravity (X, Y)", Category = "2D Simulation Defaults")
    TEVector2 Gravity = TEVector2(0.0f, -9.81f);

    TE_PROPERTY(DisplayName = "Velocity Iterations", Category = "2D Simulation Defaults")
    int32 VelocityIterations = 6;

    TE_PROPERTY(DisplayName = "Position Iterations", Category = "2D Simulation Defaults")
    int32 PositionIterations = 2;

    TE_PROPERTY(DisplayName = "Allow Bodies to Sleep", Category = "2D Simulation Defaults")
    bool AllowSleep = true;

    TE_PROPERTY(DisplayName = "Continuous Collision Detection (CCD)", Category = "2D Simulation Defaults")
    bool ContinuousCollision = false;

    TE_PROPERTY(DisplayName = "Default Friction", Category = "Default Physical Material")
    float32 DefaultFriction = 0.3f;

    TE_PROPERTY(DisplayName = "Default Restitution (Bounciness)", Category = "Default Physical Material")
    float32 DefaultRestitution = 0.0f;

    static ProjectPhysicsConfig &Get();
};
