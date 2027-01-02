#pragma once
#include "IWindow.hpp"
#include "PreRequisites.h"
#include "Reflection/TEReflection.hpp"

TE_STRUCT()
struct TE_API ProjectPerformanceConfig
{
    GENERATED_BODY(ProjectPerformanceConfig)

    TE_PROPERTY(DisplayName = "Target FPS", Category = "Frame Rate & Sync",
                Tooltip = "Target simulation/render frame rate (15 - 360 FPS)", ClampMin = 15.0, ClampMax = 360.0,
                Slider = Overlay, Thumb = Circle)
    float32 TargetFrameRate = 60.0f;

    TE_PROPERTY(DisplayName = "Unlimited Frame Rate", Category = "Frame Rate & Sync",
                Tooltip = "Disable the software upper FPS frame pacer")
    bool UnlimitedFrameRate = true;

    TE_PROPERTY(
        DisplayName = "VSync Mode", Category = "Frame Rate & Sync",
        Tooltip = "Presentation sync mode (Off = uncapped, On = 1x monitor refresh, Half = 1/2x monitor refresh)")
    EVSyncMode VSyncMode = EVSyncMode::Off;

    TE_PROPERTY(DisplayName = "Max FPS Cap (0 = Unlimited)", Category = "Frame Rate & Sync",
                Tooltip = "Upper FPS cap enforced by the precision frame pacer when Unlimited Frame Rate is off",
                EditCondition = "!UnlimitedFrameRate", ClampMin = 0.0, ClampMax = 1000.0)
    float32 MaxFrameRate = 240.0f;

    TE_PROPERTY(DisplayName = "Min FPS Floor (dt clamp)", Category = "Frame Rate & Sync",
                Tooltip = "Lower FPS floor clamping simulation delta time (5 - 60 FPS)", ClampMin = 5.0,
                ClampMax = 60.0, Slider = Overlay, Thumb = Pill)
    float32 MinFrameRate = 15.0f;

    TE_PROPERTY(DisplayName = "Max Draw Calls", Category = "Runtime Budgets & Thresholds", ClampMin = 100,
                ClampMax = 100000)
    int32 MaxDrawCalls = 10000;

    TE_PROPERTY(DisplayName = "Max Triangles", Category = "Runtime Budgets & Thresholds")
    int32 MaxTriangles = 1000000;

    TE_PROPERTY(DisplayName = "Max Vertices", Category = "Runtime Budgets & Thresholds")
    int32 MaxVertices = 2000000;

    TE_PROPERTY(DisplayName = "Max Loaded Textures", Category = "Runtime Budgets & Thresholds")
    int32 MaxTextures = 1000;

    TE_PROPERTY(DisplayName = "Show FPS Counter", Category = "Debug & Overlays")
    bool ShowFPS = true;

    TE_PROPERTY(DisplayName = "Show Performance Metrics", Category = "Debug & Overlays")
    bool ShowPerformanceMetrics = true;

    TE_PROPERTY(DisplayName = "Show Wireframe Overlay", Category = "Debug & Overlays")
    bool ShowWireframe = false;

    TE_PROPERTY(DisplayName = "Show Bounding Boxes", Category = "Debug & Overlays")
    bool ShowBoundingBoxes = false;

    static ProjectPerformanceConfig &Get();
    static void SyncFromEngine();
    static void ApplyToEngine();
};
