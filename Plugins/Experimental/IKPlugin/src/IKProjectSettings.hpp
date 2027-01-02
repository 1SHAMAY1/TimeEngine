#pragma once
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_STRUCT()
struct IKPluginSettingsConfig
{
    GENERATED_BODY(IKPluginSettingsConfig)

    TE_PROPERTY(DisplayName = "Max Solver Iterations", Category = "IK Solver Parameters")
    int32 MaxSolverIterations = 15;

    TE_PROPERTY(DisplayName = "Convergence Tolerance", Category = "IK Solver Parameters")
    float32 ConvergenceTolerance = 0.001f;

    TE_PROPERTY(DisplayName = "Enforce Joint Angle Limits", Category = "IK Solver Parameters")
    bool EnforceAngleConstraints = true;

    TE_PROPERTY(DisplayName = "Foot Placement Ray Distance", Category = "Foot Grounder & Debugging")
    float32 FootRaycastDistance = 1.5f;

    TE_PROPERTY(DisplayName = "Draw Runtime Debug Skeleton", Category = "Foot Grounder & Debugging")
    bool DrawDebugBones = false;

    static IKPluginSettingsConfig &Get();
};
