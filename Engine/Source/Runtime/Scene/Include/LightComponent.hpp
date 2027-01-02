#pragma once
#include "ComponentRegistry.hpp"
#include "Renderer2D.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

TE_ENUM()
enum class TELightType
{
    Point = 0,
    Spot = 1,
    Line = 2
};

TE_CLASS(Component, DisplayName = "Light Component", Category = "Lights")
class TE_API LightComponent
{
public:
    GENERATED_BODY(LightComponent)

    TE_PROPERTY(DisplayName = "Intensity")
    float Intensity = 1.0f;
    TE_PROPERTY(DisplayName = "Color")
    TEColor Color = TEColor::White();
    TE_PROPERTY(DisplayName = "Radius")
    float Radius = 5.0f;
    TE_PROPERTY(DisplayName = "Inner Angle")
    float InnerAngle = 15.0f;
    TE_PROPERTY(DisplayName = "Outer Angle")
    float OuterAngle = 30.0f;
    TE_PROPERTY(DisplayName = "Direction")
    TEVector2 Direction = TEVector2(0.0f, -1.0f);
    TE_PROPERTY(DisplayName = "Line Offset")
    TEVector2 LineOffset = TEVector2(0.0f, 2.0f);
    TE_PROPERTY(DisplayName = "Width")
    float Width = 0.5f;
    TE_PROPERTY(DisplayName = "Falloff Exponent")
    float FalloffExponent = 2.0f;

    TELightType Type = TELightType::Point;

    LightComponent() = default;
    ~LightComponent() = default;

    bool ContainsPoint(const TEMatrix4 &worldModel, const TEVector2 &point) const
    {
        TEVector2 pos = {worldModel.m[3][0], worldModel.m[3][1]};
        float clickRadius = 0.5f;
        float dx = point.x - pos.x, dy = point.y - pos.y;
        return (dx * dx + dy * dy) <= clickRadius * clickRadius;
    }
};
