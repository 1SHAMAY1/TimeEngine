#pragma once
#include "PreRequisites.h"
#include "MathUtils.hpp"

// Normalized screen / parent space anchor bounds
struct UIAnchor
{
    TEVector2 Minimum = {0.0f, 0.0f}; // 0.0 = Top/Left, 1.0 = Bottom/Right
    TEVector2 Maximum = {0.0f, 0.0f};

    static UIAnchor TopLeft()      { return {{0.0f, 0.0f}, {0.0f, 0.0f}}; }
    static UIAnchor TopCenter()    { return {{0.5f, 0.0f}, {0.5f, 0.0f}}; }
    static UIAnchor TopRight()     { return {{1.0f, 0.0f}, {1.0f, 0.0f}}; }
    static UIAnchor CenterLeft()   { return {{0.0f, 0.5f}, {0.0f, 0.5f}}; }
    static UIAnchor Center()       { return {{0.5f, 0.5f}, {0.5f, 0.5f}}; }
    static UIAnchor CenterRight()  { return {{1.0f, 0.5f}, {1.0f, 0.5f}}; }
    static UIAnchor BottomLeft()   { return {{0.0f, 1.0f}, {0.0f, 1.0f}}; }
    static UIAnchor BottomCenter() { return {{0.5f, 1.0f}, {0.5f, 1.0f}}; }
    static UIAnchor BottomRight()  { return {{1.0f, 1.0f}, {1.0f, 1.0f}}; }
    static UIAnchor StretchFull()  { return {{0.0f, 0.0f}, {1.0f, 1.0f}}; }
    static UIAnchor StretchHoriz() { return {{0.0f, 0.0f}, {1.0f, 0.0f}}; }
    static UIAnchor StretchVert()  { return {{0.0f, 0.0f}, {0.0f, 1.0f}}; }
};

// Offsets or Margins relative to anchor points
struct UIMargin
{
    float Left = 0.0f;
    float Top = 0.0f;
    float Right = 0.0f;
    float Bottom = 0.0f;

    UIMargin() = default;
    UIMargin(float l, float t, float r, float b) : Left(l), Top(t), Right(r), Bottom(b) {}
    UIMargin(float all) : Left(all), Top(all), Right(all), Bottom(all) {}
};

// Full Canvas Slot definition (UMG-compatible)
struct UICanvasSlot
{
    UIAnchor Anchors = UIAnchor::TopLeft();
    UIMargin Offsets = {0.0f, 0.0f, 100.0f, 40.0f}; // If pinned: (PosX, PosY, Width, Height); If stretched: (Left, Top, Right, Bottom)
    TEVector2 Alignment = {0.0f, 0.0f};             // Pivot point (0..1, e.g. {0.5, 0.5} for center pivot)
    int ZOrder = 0;
    bool bAutoSize = false;

    // Resolves actual screen / parent-local rectangle (X, Y, Width, Height)
    TEVector4 ResolveRect(const TEVector2 &parentSize) const
    {
        float x0 = Anchors.Minimum.x * parentSize.x + Offsets.Left;
        float y0 = Anchors.Minimum.y * parentSize.y + Offsets.Top;
        float x1 = Anchors.Maximum.x * parentSize.x - Offsets.Right;
        float y1 = Anchors.Maximum.y * parentSize.y - Offsets.Bottom;

        bool isHorizPinned = (Anchors.Minimum.x == Anchors.Maximum.x);
        bool isVertPinned  = (Anchors.Minimum.y == Anchors.Maximum.y);

        float finalX = 0.0f;
        float finalY = 0.0f;
        float finalW = 0.0f;
        float finalH = 0.0f;

        if (isHorizPinned)
        {
            finalW = Offsets.Right; // Width
            finalX = x0 - Alignment.x * finalW;
        }
        else
        {
            finalW = Max(0.0f, x1 - x0);
            finalX = x0;
        }

        if (isVertPinned)
        {
            finalH = Offsets.Bottom; // Height
            finalY = y0 - Alignment.y * finalH;
        }
        else
        {
            finalH = Max(0.0f, y1 - y0);
            finalY = y0;
        }

        return TEVector4(finalX, finalY, finalW, finalH);
    }
};
