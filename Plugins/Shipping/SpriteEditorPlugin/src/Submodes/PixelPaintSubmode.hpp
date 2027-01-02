#pragma once

#include "../SpriteEditorTypes.hpp"
#include "../SpriteEditorUtils.hpp"
#include "../SpriteGizmoHelper.hpp"
#include "ISubmode.hpp"

enum class PixelToolType
{
    Pencil = 0,
    MirrorPen = 1,
    PaintBucket = 2,
    ColorReplaceBucket = 3,
    Eraser = 4,
    Line = 5,
    Rectangle = 6,
    Circle = 7,
    DitheringPen = 8,
    LightenDarken = 9,
    ColorPicker = 10,
    MarqueeSelect = 11,
    MagicWand = 12,
    MoveSelection = 13
};

struct PixelSelection
{
    bool Active = false;
    bool HasFloating = false;
    int OriginX = 0;
    int OriginY = 0;
    int Width = 0;
    int Height = 0;
    TEArray<bool> Mask;        // Width * Height
    TEArray<TEVector4> Pixels; // Lifted buffer (Width * Height)
    float OffsetX = 0.0f;
    float OffsetY = 0.0f;
    float RotationDeg = 0.0f;
    TEVector2 Scale = TEVector2(1.0f, 1.0f);

    void Clear()
    {
        Active = false;
        HasFloating = false;
        OriginX = 0;
        OriginY = 0;
        Width = 0;
        Height = 0;
        Mask.Clear();
        Pixels.Clear();
        OffsetX = 0.0f;
        OffsetY = 0.0f;
        RotationDeg = 0.0f;
        Scale = TEVector2(1.0f, 1.0f);
    }
};

class PixelPaintSubmode : public ISubmode
{
public:
    PixelPaintSubmode();
    virtual ~PixelPaintSubmode() = default;

    virtual void OnEnter(SpriteMode *mode) override;
    virtual void OnUpdate(float dt, SpriteMode *mode) override;
    virtual void OnTimeGUIRender(SpriteEditorLayer *layer, SpriteMode *mode) override;
    virtual void OnExit(SpriteMode *mode) override;
    virtual bool OnShortcut(const TEString &shortcutId, SpriteMode *mode) override;

    virtual TEString GetName() const override { return "Pixel Paint"; }
    virtual TEString GetIcon() const override { return "P"; }

    bool IsResizeModalOpen() const { return m_ShowResizeDialog; }
    void OpenResizeModal(SpriteMode *mode);
    void CloseResizeModal() { m_ShowResizeDialog = false; }
    void DrawResizeModal(SpriteMode *mode);

private:
    // Piskel-Style Panels
    void DrawToolPalette(SpriteMode *mode);
    void DrawAnimationFrameStrip(SpriteMode *mode);
    void DrawCanvasViewport(SpriteMode *mode);
    void DrawLiveAnimatedPreview(SpriteMode *mode);
    void DrawLayersPanel(SpriteMode *mode);
    void DrawTransformPanel(SpriteMode *mode);
    void DrawPalettesPanel(SpriteMode *mode);

    // Canvas Resize Helper
    void ResizeCanvasGrid(SpriteMode *mode, int newW, int newH, int anchorIdx, bool canvasOnly);

    // Pixel Manipulation Algorithms
    void FloodFill(TEArray<TEVector4> &pixels, int width, int height, int startX, int startY,
                   const TEVector4 &targetCol, const TEVector4 &fillCol);
    void ReplaceColor(TEArray<TEVector4> &pixels, int width, int height, const TEVector4 &targetCol,
                      const TEVector4 &fillCol);
    void DrawBrushPixel(TEArray<TEVector4> &pixels, int width, int height, int x, int y, const TEVector4 &col,
                        int size);
    void DrawDitherPixel(TEArray<TEVector4> &pixels, int width, int height, int x, int y, const TEVector4 &col,
                         int size);
    void DrawBresenhamLine(TEArray<TEVector4> &pixels, int width, int height, int x0, int y0, int x1, int y1,
                           const TEVector4 &col, int size);
    void DrawRectOutline(TEArray<TEVector4> &pixels, int width, int height, int x0, int y0, int x1, int y1,
                         const TEVector4 &col, int size);
    void DrawMidpointCircle(TEArray<TEVector4> &pixels, int width, int height, int cx, int cy, int radius,
                            const TEVector4 &col, int size);

    // Selection & Boolean Helpers
    void ApplySelectionMaskBoolean(int gridW, int gridH, const TEArray<bool> &newMask, PixelBooleanOp op);
    void SelectRectMarquee(int x0, int y0, int x1, int y1, int gridW, int gridH);
    void SelectMagicWand(const TEArray<TEVector4> &pixels, int gridW, int gridH, int sx, int sy, float tolerance);
    void LiftSelectionToFloating(PixelLayer &layer, int gridW, int gridH);
    void CommitFloatingSelection(PixelLayer &layer, int gridW, int gridH, PixelBooleanOp stampOp);
    void CancelOrClearSelection(PixelLayer &layer, int gridW, int gridH, bool restorePixels);
    bool SampleTransformedSelection(float canvasX, float canvasY, TEVector4 &outColor) const;
    void GetSelectionBoundsScreen(const TEVector2 &origin, float cellDim, TEVector2 &outMin, TEVector2 &outMax) const;

    // Layer Composite Helper
    TEArray<TEVector4> GetCompositeFramePixels(SpriteMode *mode, int frameIndex);

private:
    PixelToolType m_ActiveTool = PixelToolType::Pencil;
    int m_BrushSize = 1; // 1px..64px editable
    bool m_ShowGrid = true;
    bool m_EnableOnionSkin = true;

    // Advanced Onion Skinning State
    int m_OnionMode = 0;          // 0: Relative Past/Future, 1: Specific Keyframe
    int m_OnionPastFrames = 1;    // 0 to 5
    int m_OnionFutureFrames = 1;  // 0 to 5
    int m_OnionKeyframeIndex = 0; // Specific keyframe
    float m_OnionOpacity = 0.30f;
    bool m_OnionColorTint = true; // Red for past, Blue for future

    // 3x3 Seamless Tilemap Wrap State
    bool m_SeamlessTileWrap = false;
    bool m_MirrorX = false;
    bool m_MirrorY = false;

    // Color Swatches (Primary Left-Click, Secondary Right-Click)
    TEVector4 m_SecondaryColor = TEVector4(0.0f, 0.0f, 0.0f, 1.0f);

    // Palette Ramp, Color Locking, Bayer Dithering, Auto-Outline & 9-Slice
    bool m_UseBayerDither = true;
    bool m_LockToPalette = false;
    TEArray<TEVector4> m_ActiveRamp;
    bool m_OutlineEightWay = false;
    TEVector4 m_OutlineColor = TEVector4(0.08f, 0.08f, 0.12f, 1.0f);
    bool m_ShowNineSliceGuides = true;
    SpriteNineSliceMargins m_NineSliceMargins = SpriteEditorUtils::ComputeDefaultNineSlice(32, 32, 4);

    // Live Animation Preview
    float m_AnimationTimer = 0.0f;
    int m_PreviewFrameIndex = 0;
    int m_PreviewFPS = 8; // 1 to 30 FPS
    bool m_IsPlayingPreview = true;

    // Canvas Navigation & Drawing
    TEVector2 m_CanvasPan = TEVector2(0.0f, 0.0f);
    float m_CanvasZoom = 1.0f;
    bool m_IsPainting = false;
    bool m_IsDraggingShape = false;
    bool m_IsDraggingMarquee = false;
    bool m_IsDraggingSelection = false;
    TEVector2 m_ShapeStartCoord = TEVector2(-1, -1);
    TEVector2 m_ShapeCurrentCoord = TEVector2(-1, -1);
    TEVector2 m_SelectionDragStartMouse = TEVector2(0, 0);
    TEVector2 m_SelectionDragStartOffset = TEVector2(0, 0);

    // Selection, Boolean & Gizmo State
    PixelSelection m_Selection;
    PixelSelection m_Clipboard;
    SpriteGizmoState m_GizmoState;
    PixelBooleanOp m_SelectionBoolOp = PixelBooleanOp::Replace;
    PixelBooleanOp m_StampBoolOp = PixelBooleanOp::Add;
    float m_WandTolerance = 0.08f;

    // Inline Canvas Size Controls
    int m_InlineCanvasW = 32;
    int m_InlineCanvasH = 32;

    // Resize Dialog State
    bool m_ShowResizeDialog = false;
    int m_NewResizeWidth = 32;
    int m_NewResizeHeight = 32;
    int m_AnchorGridIndex = 4; // 0..8 (4 is Center)
    bool m_MaintainAspectRatio = true;
    bool m_ResizeCanvasOnly = true; // true: Crop/expand canvas, false: scale content
};
