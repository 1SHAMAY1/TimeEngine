#pragma once

#include "EditorUtils.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"
#include "SkeletalEditorTypes.hpp"
#include "TimeGUI.hpp"

struct SkeletalIcons
{
    // Newly created skeletal-specific icons (Resources/Editor/Icons/SkeletalTools/*.png)
    inline static constexpr const char *SetupMode = "SkeletalTools/SetupModeIcon";
    inline static constexpr const char *CreateBone = "SkeletalTools/CreateBoneIcon";
    inline static constexpr const char *IKConstraint = "SkeletalTools/IKConstraintIcon";
    inline static constexpr const char *Socket = "SkeletalTools/SocketIcon";
    inline static constexpr const char *AutoKey = "SkeletalTools/AutoKeyIcon";
    inline static constexpr const char *Keyframe = "SkeletalTools/KeyframeIcon";

    // Reused engine icons (Resources/Editor/Icons/)
    inline static constexpr const char *AnimateMode = "Assets/Gameplay/AnimationStateMachineIcon";
    inline static constexpr const char *NewRig = "UI/AddIcon";
    inline static constexpr const char *Open = "Assets/Core/FolderIcon";
    inline static constexpr const char *Save = "UI/SaveIcon";
    inline static constexpr const char *Export = "UI/PackageIcon";
    inline static constexpr const char *Undo = "UI/LeftArrowIcon";
    inline static constexpr const char *Redo = "UI/RightArrowIcon";
    inline static constexpr const char *Delete = "UI/DeleteIcon";
    inline static constexpr const char *Select = "Transform/SelectIcon";
    inline static constexpr const char *Translate = "Transform/TranslateIcon";
    inline static constexpr const char *Rotate = "Transform/RotateIcon";
    inline static constexpr const char *Scale = "Transform/ScaleIcon";
    inline static constexpr const char *Texture = "Assets/2D/TextureIcon";
    inline static constexpr const char *Play = "Playback/PlayButtonIcon";
    inline static constexpr const char *Pause = "Playback/PauseIcon";
    inline static constexpr const char *Stop = "Playback/StopIcon";
    inline static constexpr const char *Rewind = "Playback/RewindIcon";
    inline static constexpr const char *Loop = "Playback/RestartIcon";
    inline static constexpr const char *Expand = "UI/DownArrowIcon";
    inline static constexpr const char *Collapse = "UI/RightArrowIcon";
};

struct SkeletalGizmoHelper
{
    inline static const TEColor ActiveBorderCol = TEColor::FromRGBA8(56, 189, 248, 255);
    inline static const TEColor ActiveFillOverlay = TEColor::FromRGBA8(56, 189, 248, 42);
    inline static const TEVector4 ActiveTint = TEVector4(0.14f, 0.36f, 0.58f, 1.0f);
    inline static const TEVector4 AutoKeyActiveTint = TEVector4(0.68f, 0.16f, 0.18f, 1.0f);
    inline static const TEVector4 InactiveTint = TEVector4(0.0f, 0.0f, 0.0f, 0.0f);

    static bool DrawHighlightIconButton(const TEString &label, const TEVector2 &size, bool isActive,
                                        const TEString &iconKey, const TEVector4 &activeTint = ActiveTint)
    {
        bool clicked = EditorUtils::ButtonWithIcon(label, iconKey, isActive ? activeTint : InactiveTint, size,
                                                   TEColor::White());
        if (isActive)
        {
            TEVector4 r = TimeGUI::GetItemRect();
            TEVector2 rMin(r.x, r.y);
            TEVector2 rMax(r.x + r.z, r.y + r.w);
            TimeGUIDrawList dl = TimeGUI::GetDrawList();
            dl.AddRectFilled(rMin, rMax, ActiveFillOverlay, 4.0f);
            dl.AddRect(rMin, rMax, ActiveBorderCol, 4.0f, 1.8f);
        }
        return clicked;
    }

    static float PointToSegmentDist(const TEVector2 &p, const TEVector2 &a, const TEVector2 &b, float *outT = nullptr)
    {
        TEVector2 ab(b.x - a.x, b.y - a.y);
        float lenSq = ab.x * ab.x + ab.y * ab.y;
        float t = 0.0f;
        if (lenSq > 1e-6f)
        {
            t = Clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq, 0.0f, 1.0f);
        }
        if (outT)
            *outT = t;
        TEVector2 proj(a.x + ab.x * t, a.y + ab.y * t);
        return Hypot(p.x - proj.x, p.y - proj.y);
    }

    static SkeletalGizmoAxis HitTestGizmo(const SkeletalGizmoState &state, const TEVector2 &screenCenter,
                                          const TEVector2 &mousePos)
    {
        if (state.Mode == SkeletalGizmoMode::None)
            return SkeletalGizmoAxis::None;

        constexpr float armLen = 48.0f;
        constexpr float hitPad = 12.0f;

        if (state.Mode == SkeletalGizmoMode::Translate)
        {
            if (Hypot(mousePos.x - screenCenter.x, mousePos.y - screenCenter.y) <= hitPad)
                return SkeletalGizmoAxis::XY;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x + armLen + 8.0f, screenCenter.y)) <=
                hitPad)
                return SkeletalGizmoAxis::X;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x, screenCenter.y - armLen - 8.0f)) <=
                hitPad)
                return SkeletalGizmoAxis::Y;
        }
        else if (state.Mode == SkeletalGizmoMode::Rotate)
        {
            float ringR = armLen * 0.8f;
            float dist = Hypot(mousePos.x - screenCenter.x, mousePos.y - screenCenter.y);
            if (Abs(dist - ringR) <= hitPad)
                return SkeletalGizmoAxis::Ring;
        }
        else if (state.Mode == SkeletalGizmoMode::Scale)
        {
            if (Hypot(mousePos.x - screenCenter.x, mousePos.y - screenCenter.y) <= hitPad)
                return SkeletalGizmoAxis::ScaleXY;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x + armLen + 6.0f, screenCenter.y)) <=
                hitPad)
                return SkeletalGizmoAxis::ScaleX;
            if (PointToSegmentDist(mousePos, screenCenter, TEVector2(screenCenter.x, screenCenter.y - armLen - 6.0f)) <=
                hitPad)
                return SkeletalGizmoAxis::ScaleY;
        }
        return SkeletalGizmoAxis::None;
    }

    static bool DrawAndHandleGizmo(TimeGUIDrawList &dl, SkeletalGizmoState &state,
                                   const TEVector2 &screenCenter, const TEVector2 &mousePos, bool isLeftClicked,
                                   bool isLeftDown, bool isLeftReleased, bool shiftSnap,
                                   TEVector2 &outDeltaTranslateScreen, float &outDeltaAngleDeg,
                                   TEVector2 &outScaleFactor, bool &outDragEnded)
    {
        outDeltaTranslateScreen = TEVector2(0.0f, 0.0f);
        outDeltaAngleDeg = 0.0f;
        outScaleFactor = TEVector2(1.0f, 1.0f);
        outDragEnded = false;

        if (state.Mode == SkeletalGizmoMode::None)
            return false;

        if (!state.IsDragging)
        {
            state.HoveredAxis = HitTestGizmo(state, screenCenter, mousePos);
            if (isLeftClicked && state.HoveredAxis != SkeletalGizmoAxis::None)
            {
                state.IsDragging = true;
                state.ActiveAxis = state.HoveredAxis;
                state.DragStartMouse = mousePos;
                state.LastMouse = mousePos;
                state.PivotScreen = screenCenter;
                state.AccumulatedScale = TEVector2(1.0f, 1.0f);
                if (state.Mode == SkeletalGizmoMode::Rotate)
                {
                    float a = Atan2(mousePos.y - screenCenter.y, mousePos.x - screenCenter.x) * (180.0f / 3.14159265f);
                    state.StartAngleDeg = a;
                    state.CurrentAngleDeg = a;
                    state.LastAngleDeg = a;
                }
            }
        }

        EditorUtils::DrawTransformGizmo(dl, screenCenter, TECast<int>(state.Mode),
                                        state.HoveredAxis != SkeletalGizmoAxis::None, state.IsDragging);

        if (state.IsDragging)
        {
            if (isLeftDown)
            {
                if (state.Mode == SkeletalGizmoMode::Translate)
                {
                    TEVector2 step(mousePos.x - state.LastMouse.x, mousePos.y - state.LastMouse.y);
                    if (state.ActiveAxis == SkeletalGizmoAxis::X)
                        step.y = 0.0f;
                    else if (state.ActiveAxis == SkeletalGizmoAxis::Y)
                        step.x = 0.0f;
                    outDeltaTranslateScreen = step;
                    state.LastMouse = mousePos;

                    TEVector2 total(mousePos.x - state.DragStartMouse.x, mousePos.y - state.DragStartMouse.y);
                    if (state.ActiveAxis == SkeletalGizmoAxis::X)
                        total.y = 0.0f;
                    else if (state.ActiveAxis == SkeletalGizmoAxis::Y)
                        total.x = 0.0f;
                    TEString badge = "dx:" + TEString::FromInt(TECast<int>(total.x)) +
                                     " dy:" + TEString::FromInt(TECast<int>(total.y));
                    EditorUtils::DrawDeltaBadge(dl, TEVector2(mousePos.x + 14.0f, mousePos.y - 26.0f), badge);
                }
                else if (state.Mode == SkeletalGizmoMode::Rotate)
                {
                    float rawAngle = Atan2(mousePos.y - state.PivotScreen.y, mousePos.x - state.PivotScreen.x) *
                                     (180.0f / 3.14159265f);
                    float totalDelta = rawAngle - state.StartAngleDeg;
                    float snapStep = shiftSnap ? 15.0f : 0.0f;
                    if (shiftSnap)
                        totalDelta = Floor((totalDelta + 7.5f) / 15.0f) * 15.0f;

                    float newAngle = state.StartAngleDeg + totalDelta;
                    outDeltaAngleDeg = newAngle - state.LastAngleDeg;
                    state.LastAngleDeg = newAngle;
                    state.CurrentAngleDeg = newAngle;

                    EditorUtils::DrawProtractorGizmo(dl, state.PivotScreen, 58.0f, state.StartAngleDeg,
                                                     state.CurrentAngleDeg, snapStep);
                    TEString badge = TEString::FromInt(TECast<int>(totalDelta)) + " deg";
                    EditorUtils::DrawDeltaBadge(dl, TEVector2(mousePos.x + 14.0f, mousePos.y - 26.0f), badge);
                }
                else if (state.Mode == SkeletalGizmoMode::Scale)
                {
                    float dx = mousePos.x - state.LastMouse.x;
                    float dy = mousePos.y - state.LastMouse.y;
                    float sx = 1.0f;
                    float sy = 1.0f;
                    if (state.ActiveAxis == SkeletalGizmoAxis::ScaleX)
                        sx = Clamp(1.0f + dx * 0.01f, 0.2f, 4.0f);
                    else if (state.ActiveAxis == SkeletalGizmoAxis::ScaleY)
                        sy = Clamp(1.0f - dy * 0.01f, 0.2f, 4.0f);
                    else
                    {
                        float uni = Clamp(1.0f + (dx - dy) * 0.008f, 0.2f, 4.0f);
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
                state.ActiveAxis = SkeletalGizmoAxis::None;
                outDragEnded = true;
            }
            return true;
        }
        return false;
    }
};
