#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"

TE_ENUM()
enum class EUIDPIScaleRule : uint8
{
    ShortestSide = 0,
    LongestSide = 1,
    Horizontal = 2,
    Vertical = 3,
    Custom = 4
};

TE_STRUCT()
struct TE_API UIDPIScaleSettings
{
    GENERATED_STRUCT_BODY(UIDPIScaleSettings)

    TE_PROPERTY(DisplayName = "Reference Resolution", Category = "DPI Scale")
    TEVector2 ReferenceResolution = TEVector2(1920.0f, 1080.0f);

    TE_PROPERTY(DisplayName = "Scale Rule", Category = "DPI Scale")
    EUIDPIScaleRule ScaleRule = EUIDPIScaleRule::ShortestSide;

    TE_PROPERTY(DisplayName = "Min Scale", Category = "DPI Scale")
    float32 MinScale = 0.25f;

    TE_PROPERTY(DisplayName = "Max Scale", Category = "DPI Scale")
    float32 MaxScale = 4.0f;

    TE_PROPERTY(DisplayName = "Custom Scale", Category = "DPI Scale")
    float32 CustomScale = 1.0f;
};

TE_CLASS()
class TE_API UIDPIScaler
{
public:
    TE_FUNCTION(Static, Public)
    static float32 ComputeScale(float32 viewportW, float32 viewportH, const UIDPIScaleSettings &settings);

    TE_FUNCTION(Static, Public)
    static TEVector2 ToVirtualSpace(const TEVector2 &screenPos, float32 dpiScale);

    TE_FUNCTION(Static, Public)
    static TEVector2 ToScreenSpace(const TEVector2 &virtualPos, float32 dpiScale);
};
