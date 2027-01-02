#pragma once
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_STRUCT()
struct TE_API EditorGizmoGridConfig
{
    GENERATED_BODY(EditorGizmoGridConfig)

    TE_PROPERTY(DisplayName = "Gizmo Scale", Category = "Transform Gizmo",
                Tooltip = "Uniform scale multiplier for viewport gizmos")
    float32 GizmoScale = 1.0f;

    TE_PROPERTY(DisplayName = "Enable Translation Snap", Category = "Snapping Increments")
    bool SnapTranslation = false;

    TE_PROPERTY(DisplayName = "Translate Step", Category = "Snapping Increments", EditCondition = "SnapTranslation",
                EditConditionHides)
    float32 SnapTranslationValue = 0.5f;

    TE_PROPERTY(DisplayName = "Enable Rotation Snap", Category = "Snapping Increments")
    bool SnapRotation = false;

    TE_PROPERTY(DisplayName = "Rotate Step (deg)", Category = "Snapping Increments", EditCondition = "SnapRotation",
                EditConditionHides)
    float32 SnapRotationValue = 15.0f;

    TE_PROPERTY(DisplayName = "Enable Scale Snap", Category = "Snapping Increments")
    bool SnapScale = false;

    TE_PROPERTY(DisplayName = "Scale Step", Category = "Snapping Increments", EditCondition = "SnapScale",
                EditConditionHides)
    float32 SnapScaleValue = 0.1f;

    TE_PROPERTY(DisplayName = "Show Viewport Grid", Category = "Viewport Grid")
    bool ShowGrid = true;

    TE_PROPERTY(DisplayName = "Grid Cell Size", Category = "Viewport Grid", EditCondition = "ShowGrid",
                EditConditionHides)
    float32 GridCellSize = 1.0f;

    TE_PROPERTY(DisplayName = "Major Grid Subdivisions", Category = "Viewport Grid", EditCondition = "ShowGrid",
                EditConditionHides)
    int32 GridDivisions = 10;

    static EditorGizmoGridConfig &Get();
};
