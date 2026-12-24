#pragma once

#include "../SpriteEditorTypes.hpp"
#include "../SpriteEditorUtils.hpp"
#include "../SpriteGizmoHelper.hpp"
#include "ISubmode.hpp"

class VectorEditorSubmode : public ISubmode
{
public:
    virtual ~VectorEditorSubmode() = default;

    virtual void OnEnter(SpriteMode *mode) override;
    virtual void OnUpdate(float dt, SpriteMode *mode) override;
    virtual void OnTimeGUIRender(SpriteEditorLayer *layer, SpriteMode *mode) override;
    virtual void OnExit(SpriteMode *mode) override;
    virtual bool OnShortcut(const TEString &shortcutId, SpriteMode *mode) override;

    virtual TEString GetName() const override { return "Vector Editor"; }
    virtual TEString GetIcon() const override { return "V"; }

    // Public CPU rasterization helper reused by SpriteExportLayer
    static void RasterizeFrameToBuffer(const SpriteMode *mode, int frameIndex, int width, int height,
                                       TEArray<TEVector4> &outPixels, int onlyGroupIdx = -1);

private:
    enum class AnchorHandlePart
    {
        None = 0,
        Position = 1,
        HandleIn = 2,
        HandleOut = 3
    };

    void DrawToolSidebar(SpriteMode *mode);
    void DrawAnimationFrameStrip(SpriteMode *mode);
    void DrawVectorCanvas(SpriteMode *mode);
    void DrawPropertiesSidebar(SpriteMode *mode);
    void DrawIconPreviewStrip(SpriteMode *mode, TimeGUI::TimeGUIDrawList &dl);
    void DrawSelectedShapeInspector(SpriteMode *mode, VectorFrame *frame, VectorElement &elem);
    void DrawGroupsAndHierarchy(SpriteMode *mode, VectorFrame *frame);
    void DrawPartPresetsSection(SpriteMode *mode, VectorFrame *frame);

    // Geometry, Hit-Test, Vertex & Line-Insert Helpers
    static void EnsureDefaultGroup(VectorFrame &frame);
    static void EnsureElementAnchors(VectorElement &elem);
    static void ComputeElementBounds(const VectorElement &elem, TEVector2 &outMin, TEVector2 &outMax);
    static bool HitTestElement(const VectorElement &elem, const TEVector2 &normPos, float tolerance);
    static bool FindClosestEdgePoint(const VectorElement &elem, const TEVector2 &normPos, float maxDist,
                                     int &outSegIndex, float &outT, TEVector2 &outPos);
    static void InsertVertexOnEdge(VectorElement &elem, int segIndex, const TEVector2 &pos);
    static void TransformElement(VectorElement &elem, const TEVector2 &deltaNorm, float deltaAngleDeg,
                                 const TEVector2 &scaleFactor, const TEVector2 &pivotNorm);
    TEVector2 SnapPoint(const TEVector2 &normPos) const;

    // Boolean & Vector->Pixel Bridge Helpers
    static void RasterizeElementMask(const VectorElement &elem, int width, int height, TEArray<bool> &outMask);
    static void BakeBooleanWithPrevious(VectorFrame &frame, int selectedIdx, int gridSize = 96);
    void StampFrameToPixelLayer(SpriteMode *mode);

private:
    // Interactive Drawing State
    bool m_IsInteracting = false;
    bool m_IsDraggingShape = false;
    bool m_DraggingBezierHandle = false;
    TEVector2 m_StartNormPos = TEVector2(0, 0);
    TEVector2 m_LastDragNormPos = TEVector2(0, 0);
    TEArray<VectorAnchor> m_BezierCurrentAnchors;
    int m_ArcStage = 0; // 0: start->end, 1: adjust control point
    TEVector2 m_ArcStart = TEVector2(0, 0);
    TEVector2 m_ArcEnd = TEVector2(0, 0);
    TEVector2 m_ArcControl = TEVector2(0, 0);

    // Node / Vertex Edit State
    int m_ActiveAnchorIdx = -1;
    AnchorHandlePart m_DraggingHandlePart = AnchorHandlePart::None;
    int m_HoveredEdgeSeg = -1;
    float m_HoveredEdgeT = 0.0f;
    TEVector2 m_HoveredEdgePos = TEVector2(0, 0);

    // Gizmo & Precision Guides
    SpriteGizmoState m_GizmoState;
    bool m_SnapToGrid = false;
    int m_GridSubdivisions = 16; // 4, 8, 16, 32, 64
    bool m_ShowGrid = true;
    bool m_ShowNineSliceGuides = true;
    SpriteNineSliceMargins m_NineSliceMargins = SpriteEditorUtils::ComputeDefaultNineSlice(32, 32, 4);
    bool m_MirrorX = false;
    bool m_MirrorY = false;

    // Creation Defaults
    int m_DefaultPolygonSides = 6;
    bool m_DefaultClosePath = false;
    PixelBooleanOp m_StampBoolOp = PixelBooleanOp::Add;

    // Part Preset Naming (standalone TEString, zero raw char[])
    TEString m_NewPresetName = "CustomPart";
    TEString m_NewGroupName = "Group";

    // Animation / Playback
    bool m_IsPlayingPreview = true;
    int m_PreviewFPS = 8;
    float m_AnimationTimer = 0.0f;
    int m_PreviewFrameIndex = 0;

    // Vector Onion Skinning State
    bool m_EnableOnionSkin = true;
    int m_OnionPastFrames = 1;
    int m_OnionFutureFrames = 1;
    float m_OnionOpacity = 0.35f;
};
