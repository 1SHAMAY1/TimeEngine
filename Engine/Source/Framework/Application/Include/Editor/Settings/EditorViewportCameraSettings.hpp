#pragma once
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_STRUCT()
struct TE_API EditorViewportCameraConfig
{
    GENERATED_BODY(EditorViewportCameraConfig)

    TE_PROPERTY(DisplayName = "Camera Pan Speed", Category = "Viewport Camera Controls", ClampMin = 0.5,
                ClampMax = 50.0, Slider = Overlay, Thumb = Circle)
    float32 CameraMoveSpeed = 5.0f;

    TE_PROPERTY(DisplayName = "Camera Zoom Speed", Category = "Viewport Camera Controls", ClampMin = 0.05,
                ClampMax = 2.0, Slider = Overlay, Thumb = Pill)
    float32 CameraZoomSpeed = 0.25f;

    TE_PROPERTY(DisplayName = "Mouse Sensitivity", Category = "Viewport Camera Controls", ClampMin = 0.1,
                ClampMax = 5.0, Slider = Overlay, Thumb = Circle)
    float32 MouseSensitivity = 1.0f;

    TE_PROPERTY(DisplayName = "Invert Scroll Wheel Zoom", Category = "Navigation Dynamics", Checkbox)
    bool InvertZoomDirection = false;

    TE_PROPERTY(DisplayName = "Enable Smooth Camera Panning", Category = "Navigation Dynamics")
    bool SmoothPan = true;

    TE_PROPERTY(DisplayName = "Pan Inertia / Damping", Category = "Navigation Dynamics", EditCondition = "SmoothPan",
                EditConditionHides, ClampMin = 0.0, ClampMax = 1.0, Slider = LabelLeft, Thumb = Circle)
    float32 PanDamping = 0.85f;

    static EditorViewportCameraConfig &Get();
};
