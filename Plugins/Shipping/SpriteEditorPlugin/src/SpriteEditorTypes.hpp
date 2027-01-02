#pragma once

#include "AssetManager.hpp"
#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "Framebuffer.hpp"
#include "RenderCommand.hpp"
#include "MathUtils.hpp"

enum class SpriteCreationMode
{
    Vector,
    PixelPaint,
    TScript
};

enum class VectorShapeType
{
    Selection,
    Pen,
    Rectangle,
    Circle,
    Triangle,
    Semicircle,
    CurveArc,
    Polygon,
    NodeEdit,
    AddVertex
};

enum class VectorFillMode
{
    Solid = 0,
    LinearGradient = 1,
    RadialGradient = 2
};

enum class VectorStrokeCap
{
    Butt = 0,
    Round = 1,
    Square = 2
};

enum class VectorStrokeJoin
{
    Miter = 0,
    Round = 1,
    Bevel = 2
};

enum class PixelBlendMode
{
    Normal = 0,
    Multiply = 1,
    Add = 2,
    Overlay = 3
};

enum class VectorBooleanOp
{
    None = 0,
    Union = 1,
    Subtract = 2,
    Intersect = 3,
    Exclude = 4
};

enum class PixelBooleanOp
{
    Replace = 0,
    Add = 1, // Union
    Subtract = 2,
    Intersect = 3
};

struct VectorAnchor
{
    TEVector2 Position = TEVector2(0.0f, 0.0f);
    TEVector2 HandleIn = TEVector2(0.0f, 0.0f);  // Relative offset from Position
    TEVector2 HandleOut = TEVector2(0.0f, 0.0f); // Relative offset from Position
    bool Smooth = false;
};

struct VectorElement
{
    VectorShapeType Type = VectorShapeType::Rectangle;
    TEString Name = "";
    int GroupIndex = 0;
    bool Visible = true;
    bool Locked = false;
    TEArray<TEVector2> Points;
    TEArray<TEArray<TEVector2>> SubPaths;
    TEArray<VectorAnchor> Anchors;
    float Radius = 0.0f;
    float RadiusY = 0.0f;
    float RotationDeg = 0.0f;
    float Opacity = 1.0f;
    bool Closed = false;
    int PolygonSides = 6;
    TEVector4 FillColor = TEVector4(0.25f, 0.55f, 0.95f, 1.0f);
    VectorFillMode FillMode = VectorFillMode::Solid;
    TEVector4 GradientEndColor = TEVector4(0.12f, 0.25f, 0.65f, 1.0f);
    float GradientAngleDeg = 90.0f;
    TEVector4 StrokeColor = TEVector4(1.0f, 1.0f, 1.0f, 1.0f);
    float StrokeThickness = 2.0f;
    VectorStrokeCap StrokeCap = VectorStrokeCap::Round;
    VectorStrokeJoin StrokeJoin = VectorStrokeJoin::Round;
    float StrokeRounding = 0.0f;
    float FillRounding = 0.0f;
    bool EnableShadow = false;
    TEVector4 ShadowColor = TEVector4(0.0f, 0.0f, 0.0f, 0.5f);
    TEVector2 ShadowOffset = TEVector2(0.015f, 0.015f);
    bool EnableGlow = false;
    TEVector4 GlowColor = TEVector4(0.4f, 0.75f, 1.0f, 0.6f);
    float GlowRadius = 6.0f;
    VectorBooleanOp BooleanOp = VectorBooleanOp::None;
    bool Subtract = false;
    bool Selected = false;
};

struct VectorGroup
{
    TEString Name = "Layer 1";
    bool Visible = true;
    bool Locked = false;
    bool Expanded = true;
    TEVector2 Pivot = TEVector2(0.5f, 0.5f);
};

struct VectorPartPreset
{
    TEString Name = "Part";
    TEString Category = "General";
    TEArray<VectorElement> Elements;
};

enum class KeyType
{
    Float,
    Bool,
    Color,
    Vec2
};

struct CustomKeyword
{
    TEString Name;
    KeyType Type = KeyType::Float;
    float ValFloat = 0.0f;
    bool ValBool = false;
    float ValColor[4] = {1, 1, 1, 1};
    float ValVec2[2] = {0, 0};
};

struct PixelLayer
{
    TEString Name = "Layer 1";
    TEArray<TEVector4> Pixels; // GridWidth * GridHeight
    float Opacity = 1.0f;
    PixelBlendMode BlendMode = PixelBlendMode::Normal;
    bool Visible = true;
    bool Locked = false;
};

struct PixelFrame
{
    TEArray<PixelLayer> Layers;
    float Duration = 0.1f; // in seconds (for animation timing)
};

struct VectorFrame
{
    TEArray<VectorElement> Elements;
    TEArray<VectorGroup> Groups;
    float Duration = 0.1f;
};

struct SpriteModeState
{
    TEArray<VectorElement> VectorElements;
    TEArray<VectorFrame> VectorFrames;
    int ActiveVectorFrameIndex = 0;
    TEArray<PixelFrame> PixelFrames;
    int ActiveFrameIndex = 0;
    int ActiveLayerIndex = 0;
    int PixelGridWidth = 32;
    int PixelGridHeight = 32;
};

inline bool EqualsIgnoreCase(const TEString &a, const TEString &b)
{
    if (a.length() != b.length())
        return false;
    for (size_t i = 0; i < a.length(); i++)
    {
        if (tolower(a[i]) != tolower(b[i]))
            return false;
    }
    return true;
}

inline bool StartsWithIgnoreCase(const TEString &str, const TEString &prefix)
{
    if (str.length() < prefix.length())
        return false;
    for (size_t i = 0; i < prefix.length(); i++)
    {
        if (tolower(str[i]) != tolower(prefix[i]))
            return false;
    }
    return true;
}

inline size_t FindIgnoreCase(const TEString &str, const TEString &target)
{
    if (str.length() < target.length())
        return TEString::npos;
    for (size_t i = 0; i <= str.length() - target.length(); i++)
    {
        bool match = true;
        for (size_t j = 0; j < target.length(); j++)
        {
            if (tolower(str[i + j]) != tolower(target[j]))
            {
                match = false;
                break;
            }
        }
        if (match)
            return i;
    }
    return TEString::npos;
}
