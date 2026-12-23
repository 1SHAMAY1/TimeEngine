#pragma once

#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"
#include "TimeGUI.hpp"

struct SpriteIcons
{
    // New SpriteTools icons (Resources/Editor/Icons/SpriteTools/*.png)
    static inline constexpr const char *Pen = "SpriteTools/PenIcon";
    static inline constexpr const char *MirrorPen = "SpriteTools/MirrorPenIcon";
    static inline constexpr const char *Bucket = "SpriteTools/BucketIcon";
    static inline constexpr const char *ColorReplace = "SpriteTools/ColorReplaceIcon";
    static inline constexpr const char *Eraser = "SpriteTools/EraserIcon";
    static inline constexpr const char *Dither = "SpriteTools/DitherIcon";
    static inline constexpr const char *ColorPicker = "SpriteTools/ColorPickerIcon";
    static inline constexpr const char *Marquee = "SpriteTools/MarqueeIcon";
    static inline constexpr const char *MagicWand = "SpriteTools/MagicWandIcon";

    static inline constexpr const char *BezierPen = "SpriteTools/BezierPenIcon";
    static inline constexpr const char *NodeEdit = "SpriteTools/NodeEditIcon";
    static inline constexpr const char *AddVertex = "SpriteTools/AddVertexIcon";
    static inline constexpr const char *Line = "SpriteTools/LineIcon";
    static inline constexpr const char *CurveArc = "SpriteTools/CurveArcIcon";
    static inline constexpr const char *Rect = "SpriteTools/RectIcon";
    static inline constexpr const char *Circle = "SpriteTools/CircleIcon";
    static inline constexpr const char *Triangle = "SpriteTools/TriangleIcon";
    static inline constexpr const char *Polygon = "SpriteTools/PolygonIcon";

    static inline constexpr const char *BoolUnion = "SpriteTools/BoolUnionIcon";
    static inline constexpr const char *BoolSubtract = "SpriteTools/BoolSubtractIcon";
    static inline constexpr const char *BoolIntersect = "SpriteTools/BoolIntersectIcon";
    static inline constexpr const char *BoolExclude = "SpriteTools/BoolExcludeIcon";

    // Reused engine icons
    static inline constexpr const char *Select = "Transform/SelectIcon";
    static inline constexpr const char *Translate = "Transform/TranslateIcon";
    static inline constexpr const char *Rotate = "Transform/RotateIcon";
    static inline constexpr const char *Scale = "Transform/ScaleIcon";
    static inline constexpr const char *Add = "UI/AddIcon";
    static inline constexpr const char *Delete = "UI/DeleteIcon";
    static inline constexpr const char *UpArrow = "UI/UpArrowIcon";
    static inline constexpr const char *DownArrow = "UI/DownArrowIcon";
    static inline constexpr const char *Save = "UI/SaveIcon";
    static inline constexpr const char *Package = "UI/PackageIcon";
    static inline constexpr const char *Import = "UI/ImportIcon";
    static inline constexpr const char *Play = "Playback/PlayButtonIcon";
    static inline constexpr const char *Pause = "Playback/PauseIcon";
    static inline constexpr const char *Restart = "Playback/RestartIcon";
    static inline constexpr const char *SubPixel = "Assets/2D/SpriteIcon";
    static inline constexpr const char *SubVector = "Assets/2D/UIAssetIcon";
    static inline constexpr const char *SubCode = "Assets/Data/TScriptIcon";
};

enum class SpriteGizmoMode
{
    None = 0,
    Translate = 1,
    Rotate = 2,
    Scale = 3
};

enum class SpriteGizmoAxis
{
    None = 0,
    X = 1,
    Y = 2,
    XY = 3,
    Ring = 4,
    ScaleX = 5,
    ScaleY = 6,
    ScaleXY = 7
};

struct SpriteGizmoState
{
    SpriteGizmoMode Mode = SpriteGizmoMode::Translate;
    SpriteGizmoAxis HoveredAxis = SpriteGizmoAxis::None;
    SpriteGizmoAxis ActiveAxis = SpriteGizmoAxis::None;
    bool IsDragging = false;
    TEVector2 DragStartMouse = TEVector2(0.0f, 0.0f);
    TEVector2 LastMouse = TEVector2(0.0f, 0.0f);
    TEVector2 PivotScreen = TEVector2(0.0f, 0.0f);
    float StartAngleDeg = 0.0f;
    float CurrentAngleDeg = 0.0f;
    float LastAngleDeg = 0.0f;
    TEVector2 AccumulatedScale = TEVector2(1.0f, 1.0f);
};

struct SpriteGizmoHelper
{
    static inline constexpr unsigned int ActiveBorderCol = TIMEGUI_COL32(56, 189, 248, 255); // #38BDF8
    static inline constexpr unsigned int ActiveFillOverlay = TIMEGUI_COL32(56, 189, 248, 42);
    static inline constexpr TEVector4 ActiveTint = TEVector4(0.14f, 0.36f, 0.58f, 1.0f);
    static inline constexpr TEVector4 InactiveTint = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);

    /// Button with crisp cyan active highlight ring (works identically across backends).
    static inline bool DrawHighlightButton(const TEString &label, const TEVector2 &size, bool isActive,
                                           const TEString &iconKey = "", unsigned int iconTint = 0xFFFFFFFF)
    {
        bool clicked = false;
        if (!iconKey.IsEmpty())
        {
            clicked = EditorUtils::ButtonWithIcon(label, iconKey, isActive ? ActiveTint : InactiveTint, size,
                                                  isActive ? 0xFFFFFFFF : iconTint);
        }
        else
        {
            if (isActive)
                TimeGUI::PushButtonTint(ActiveTint);
            clicked = TimeGUI::Button(label, size);
            if (isActive)
                TimeGUI::PopButtonTint();
        }

        if (isActive)
        {
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            dl.AddRectFilled(rMin, rMax, ActiveFillOverlay, 4.0f);
            dl.AddRect(rMin, rMax, ActiveBorderCol, 4.0f, 0, 2.0f);
        }
        return clicked;
    }

    /// Alternating high-contrast dotted selection rectangle using EditorUtils::DrawDottedLine.
    static inline void DrawSelectionBox(TimeGUI::TimeGUIDrawList &dl, const TEVector2 &minP, const TEVector2 &maxP,
                                        unsigned int colA = TIMEGUI_COL32(56, 189, 248, 255),
                                        unsigned int colB = TIMEGUI_COL32(15, 23, 42, 255), float segLen = 6.0f,
                                        float thickness = 1.6f)
    {
        TEVector2 tr(maxP.x, minP.y);
        TEVector2 bl(minP.x, maxP.y);
        EditorUtils::DrawDottedLine(dl, minP, tr, colA, colB, segLen, thickness);
        EditorUtils::DrawDottedLine(dl, tr, maxP, colA, colB, segLen, thickness);
        EditorUtils::DrawDottedLine(dl, maxP, bl, colA, colB, segLen, thickness);
        EditorUtils::DrawDottedLine(dl, bl, minP, colA, colB, segLen, thickness);
    }

    static inline float PointToSegmentDist(const TEVector2 &p, const TEVector2 &a, const TEVector2 &b,
                                           float *outT = nullptr)
    {
        TEVector2 ab(b.x - a.x, b.y - a.y);
        float lenSq = ab.x * ab.x + ab.y * ab.y;
        float t = 0.0f;
        if (lenSq > 1e-6f)
        {
            t = ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq;
            t = Clamp(t, 0.0f, 1.0f);
        }
        if (outT)
            *outT = t;
        TEVector2 proj(a.x + ab.x * t, a.y + ab.y * t);
        return Hypot(p.x - proj.x, p.y - proj.y);
    }

    static inline SpriteGizmoAxis HitTestGizmo(const SpriteGizmoState &state, const TEVector2 &screenCenter,
                                               const TEVector2 &mousePos)
    {
        if (state.Mode == SpriteGizmoMode::None)
            return SpriteGizmoAxis::None;

        constexpr float armLen = 48.0f;
        constexpr float hitPad = 12.0f;

        if (state.Mode == SpriteGizmoMode::Translate)
        {
            if (Hypot(mousePos.x - screenCenter.x, mousePos.y - screenCenter.y) <= hitPad)
                return SpriteGizmoAxis::XY;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x + armLen + 8.0f, screenCenter.y)) <=
                hitPad)
                return SpriteGizmoAxis::X;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x, screenCenter.y - armLen - 8.0f)) <=
                hitPad)
                return SpriteGizmoAxis::Y;
        }
        else if (state.Mode == SpriteGizmoMode::Rotate)
        {
            float ringR = armLen * 0.8f;
            float dist = Hypot(mousePos.x - screenCenter.x, mousePos.y - screenCenter.y);
            if (Abs(dist - ringR) <= hitPad)
                return SpriteGizmoAxis::Ring;
        }
        else if (state.Mode == SpriteGizmoMode::Scale)
        {
            if (Hypot(mousePos.x - screenCenter.x, mousePos.y - screenCenter.y) <= hitPad)
                return SpriteGizmoAxis::ScaleXY;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x + armLen + 6.0f, screenCenter.y)) <=
                hitPad)
                return SpriteGizmoAxis::ScaleX;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x, screenCenter.y - armLen - 6.0f)) <=
                hitPad)
                return SpriteGizmoAxis::ScaleY;
        }
        return SpriteGizmoAxis::None;
    }

    /// Draws the EditorUtils transform gizmo, optional protractor, and delta badge,
    /// returning true while actively dragging (or on release).
    static inline bool DrawAndHandleGizmo(TimeGUI::TimeGUIDrawList &dl, SpriteGizmoState &state,
                                          const TEVector2 &screenCenter, const TEVector2 &mousePos, bool isLeftClicked,
                                          bool isLeftDown, bool isLeftReleased, bool shiftSnap,
                                          TEVector2 &outDeltaTranslateScreen, float &outDeltaAngleDeg,
                                          TEVector2 &outScaleFactor)
    {
        outDeltaTranslateScreen = TEVector2(0.0f, 0.0f);
        outDeltaAngleDeg = 0.0f;
        outScaleFactor = TEVector2(1.0f, 1.0f);

        if (state.Mode == SpriteGizmoMode::None)
            return false;

        if (!state.IsDragging)
        {
            state.HoveredAxis = HitTestGizmo(state, screenCenter, mousePos);
            if (isLeftClicked && state.HoveredAxis != SpriteGizmoAxis::None)
            {
                state.IsDragging = true;
                state.ActiveAxis = state.HoveredAxis;
                state.DragStartMouse = mousePos;
                state.LastMouse = mousePos;
                state.PivotScreen = screenCenter;
                state.AccumulatedScale = TEVector2(1.0f, 1.0f);
                if (state.Mode == SpriteGizmoMode::Rotate)
                {
                    float a = Atan2(mousePos.y - screenCenter.y, mousePos.x - screenCenter.x) * (180.0f / 3.14159265f);
                    state.StartAngleDeg = a;
                    state.CurrentAngleDeg = a;
                    state.LastAngleDeg = a;
                }
            }
        }

        // Render EditorUtils transform gizmo
        EditorUtils::DrawTransformGizmo(dl, screenCenter, TECast<int>(state.Mode),
                                        state.HoveredAxis != SpriteGizmoAxis::None, state.IsDragging);

        if (state.IsDragging)
        {
            if (isLeftDown)
            {
                if (state.Mode == SpriteGizmoMode::Translate)
                {
                    TEVector2 step(mousePos.x - state.LastMouse.x, mousePos.y - state.LastMouse.y);
                    if (state.ActiveAxis == SpriteGizmoAxis::X)
                        step.y = 0.0f;
                    else if (state.ActiveAxis == SpriteGizmoAxis::Y)
                        step.x = 0.0f;
                    outDeltaTranslateScreen = step;
                    state.LastMouse = mousePos;

                    TEVector2 total(mousePos.x - state.DragStartMouse.x, mousePos.y - state.DragStartMouse.y);
                    if (state.ActiveAxis == SpriteGizmoAxis::X)
                        total.y = 0.0f;
                    else if (state.ActiveAxis == SpriteGizmoAxis::Y)
                        total.x = 0.0f;
                    TEString badge = "dx:" + TEString::FromInt(TECast<int>(total.x)) +
                                     " dy:" + TEString::FromInt(TECast<int>(total.y));
                    EditorUtils::DrawDeltaBadge(dl, TEVector2(mousePos.x + 14.0f, mousePos.y - 26.0f), badge);
                }
                else if (state.Mode == SpriteGizmoMode::Rotate)
                {
                    float rawAngle = Atan2(mousePos.y - state.PivotScreen.y, mousePos.x - state.PivotScreen.x) *
                                     (180.0f / 3.14159265f);
                    float totalDelta = rawAngle - state.StartAngleDeg;
                    float snapStep = shiftSnap ? 15.0f : 0.0f;
                    if (shiftSnap)
                    {
                        totalDelta = Floor((totalDelta + 7.5f) / 15.0f) * 15.0f;
                    }
                    float newAngle = state.StartAngleDeg + totalDelta;
                    outDeltaAngleDeg = newAngle - state.LastAngleDeg;
                    state.LastAngleDeg = newAngle;
                    state.CurrentAngleDeg = newAngle;

                    EditorUtils::DrawProtractorGizmo(dl, state.PivotScreen, 58.0f, state.StartAngleDeg,
                                                     state.CurrentAngleDeg, snapStep);
                    TEString badge = TEString::FromInt(TECast<int>(totalDelta)) + " deg";
                    EditorUtils::DrawDeltaBadge(dl, TEVector2(mousePos.x + 14.0f, mousePos.y - 26.0f), badge);
                }
                else if (state.Mode == SpriteGizmoMode::Scale)
                {
                    float dx = mousePos.x - state.LastMouse.x;
                    float dy = mousePos.y - state.LastMouse.y;
                    float sx = 1.0f;
                    float sy = 1.0f;
                    if (state.ActiveAxis == SpriteGizmoAxis::ScaleX)
                        sx = Clamp(1.0f + dx * 0.01f, 0.25f, 4.0f);
                    else if (state.ActiveAxis == SpriteGizmoAxis::ScaleY)
                        sy = Clamp(1.0f - dy * 0.01f, 0.25f, 4.0f);
                    else
                    {
                        float uni = Clamp(1.0f + (dx - dy) * 0.008f, 0.25f, 4.0f);
                        sx = uni;
                        sy = uni;
                    }
                    outScaleFactor = TEVector2(sx, sy);
                    state.AccumulatedScale.x *= sx;
                    state.AccumulatedScale.y *= sy;
                    state.LastMouse = mousePos;

                    TEString badge = "x" + TEString::FromFloat(state.AccumulatedScale.x, 2) + " y" +
                                     TEString::FromFloat(state.AccumulatedScale.y, 2);
                    EditorUtils::DrawDeltaBadge(dl, TEVector2(mousePos.x + 14.0f, mousePos.y - 26.0f), badge);
                }
            }
            if (isLeftReleased || !isLeftDown)
            {
                state.IsDragging = false;
                state.ActiveAxis = SpriteGizmoAxis::None;
            }
            return true;
        }
        return false;
    }

    /// Compact W/E/R gizmo toolbar using EditorUtils icons.
    static inline void DrawGizmoModeBar(SpriteGizmoState &state, float availW, const char *idPrefix = "##gz_")
    {
        float gap = 4.0f;
        float btnW = Max(28.0f, (availW - gap * 3.0f) * 0.25f);
        auto GzBtn = [&](const char *tipSuffix, const char *iconKey, SpriteGizmoMode mode)
        {
            TEString id = TEString(idPrefix) + tipSuffix;
            if (DrawHighlightButton(id, TEVector2(btnW, 28.0f), state.Mode == mode, iconKey))
                state.Mode = mode;
        };
        GzBtn("none", SpriteIcons::Select, SpriteGizmoMode::None);
        TimeGUI::SameLine(0.0f, gap);
        GzBtn("move", SpriteIcons::Translate, SpriteGizmoMode::Translate);
        TimeGUI::SameLine(0.0f, gap);
        GzBtn("rot", SpriteIcons::Rotate, SpriteGizmoMode::Rotate);
        TimeGUI::SameLine(0.0f, gap);
        GzBtn("scl", SpriteIcons::Scale, SpriteGizmoMode::Scale);
    }

    /// Evaluates a cubic Bézier curve at parameter t in [0, 1].
    static inline TEVector2 EvalCubicBezier(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2,
                                            const TEVector2 &p3, float t)
    {
        float u = 1.0f - t;
        float tt = t * t;
        float uu = u * u;
        float uuu = uu * u;
        float ttt = tt * t;
        return TEVector2(uuu * p0.x + 3.0f * uu * t * p1.x + 3.0f * u * tt * p2.x + ttt * p3.x,
                         uuu * p0.y + 3.0f * uu * t * p1.y + 3.0f * u * tt * p2.y + ttt * p3.y);
    }

    /// Evaluates a quadratic Bézier curve at parameter t in [0, 1].
    static inline TEVector2 EvalQuadBezier(const TEVector2 &p0, const TEVector2 &p1, const TEVector2 &p2, float t)
    {
        float u = 1.0f - t;
        return TEVector2(u * u * p0.x + 2.0f * u * t * p1.x + t * t * p2.x,
                         u * u * p0.y + 2.0f * u * t * p1.y + t * t * p2.y);
    }
};
