#include "PixelPaintSubmode.hpp"
#include "../SpriteEditorLayer.hpp"
#include "../SpriteMode.hpp"
#include "EngineTypes/TEPlumbing.hpp"
#include "Input.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"

PixelPaintSubmode::PixelPaintSubmode() {}

void PixelPaintSubmode::OnEnter(SpriteMode *mode)
{
    if (mode)
    {
        m_InlineCanvasW = mode->m_PixelGridWidth;
        m_InlineCanvasH = mode->m_PixelGridHeight;
        if (mode->m_PixelFrames.IsEmpty())
        {
            PixelFrame frame;
            PixelLayer layer;
            layer.Name = "Layer 1";
            layer.Pixels.Resize(mode->m_PixelGridWidth * mode->m_PixelGridHeight, TEVector4(0, 0, 0, 0));
            frame.Layers.Add(layer);
            mode->m_PixelFrames.Add(frame);
            mode->m_ActiveFrameIndex = 0;
            mode->m_ActiveLayerIndex = 0;
        }
    }
}

void PixelPaintSubmode::OnUpdate(float dt, SpriteMode *mode)
{
    if (!mode || mode->m_PixelFrames.IsEmpty())
        return;

    // Keep inline canvas controls in sync after Undo/Redo
    if (m_Selection.Active && (m_Selection.OriginX >= mode->m_PixelGridWidth || m_Selection.OriginY >= mode->m_PixelGridHeight))
    {
        m_Selection.Clear();
    }

    // Live looping animation player
    if (m_IsPlayingPreview && m_PreviewFPS > 0)
    {
        m_AnimationTimer += dt;
        float frameDuration = 1.0f / (float)m_PreviewFPS;
        if (m_AnimationTimer >= frameDuration)
        {
            m_AnimationTimer -= frameDuration;
            m_PreviewFrameIndex = (m_PreviewFrameIndex + 1) % mode->m_PixelFrames.Num();
        }
    }
}

void PixelPaintSubmode::OnExit(SpriteMode *mode)
{
    m_IsDraggingShape = false;
    m_IsDraggingMarquee = false;
    m_IsDraggingSelection = false;
}

bool PixelPaintSubmode::OnShortcut(const TEString &shortcutId, SpriteMode *mode)
{
    if (!mode)
        return false;

    if (shortcutId == "Pixel_Pencil")
    {
        m_ActiveTool = PixelToolType::Pencil;
        return true;
    }
    if (shortcutId == "Pixel_MirrorPen")
    {
        m_ActiveTool = PixelToolType::MirrorPen;
        return true;
    }
    if (shortcutId == "Pixel_Eraser")
    {
        m_ActiveTool = PixelToolType::Eraser;
        return true;
    }
    if (shortcutId == "Pixel_Bucket")
    {
        m_ActiveTool = PixelToolType::PaintBucket;
        return true;
    }
    if (shortcutId == "Pixel_ColorReplace")
    {
        m_ActiveTool = PixelToolType::ColorReplaceBucket;
        return true;
    }
    if (shortcutId == "Pixel_ColorPicker")
    {
        m_ActiveTool = PixelToolType::ColorPicker;
        return true;
    }
    if (shortcutId == "Pixel_Marquee")
    {
        m_ActiveTool = PixelToolType::MarqueeSelect;
        return true;
    }
    if (shortcutId == "Pixel_MagicWand")
    {
        m_ActiveTool = PixelToolType::MagicWand;
        return true;
    }
    if (shortcutId == "Pixel_BrushDec")
    {
        m_BrushSize = Max(1, m_BrushSize - 1);
        return true;
    }
    if (shortcutId == "Pixel_BrushInc")
    {
        m_BrushSize = Min(64, m_BrushSize + 1);
        return true;
    }
    if (shortcutId == "Gizmo_Select")
    {
        m_GizmoState.Mode = SpriteGizmoMode::None;
        return true;
    }
    if (shortcutId == "Gizmo_Translate")
    {
        m_GizmoState.Mode = SpriteGizmoMode::Translate;
        return true;
    }
    if (shortcutId == "Gizmo_Rotate")
    {
        m_GizmoState.Mode = SpriteGizmoMode::Rotate;
        return true;
    }
    if (shortcutId == "Gizmo_Scale")
    {
        m_GizmoState.Mode = SpriteGizmoMode::Scale;
        return true;
    }

    int gridW = Max(1, mode->m_PixelGridWidth);
    int gridH = Max(1, mode->m_PixelGridHeight);
    if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
        if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < frame.Layers.Num())
        {
            auto &layer = frame.Layers[mode->m_ActiveLayerIndex];
            if (shortcutId == "Sprite_SelectAll")
            {
                SelectRectMarquee(0, 0, gridW - 1, gridH - 1, gridW, gridH);
                return true;
            }
            if (shortcutId == "Sprite_Copy" && m_Selection.Active)
            {
                if (!m_Selection.HasFloating)
                {
                    m_Clipboard = m_Selection;
                    m_Clipboard.Pixels.Resize(m_Selection.Width * m_Selection.Height, TEVector4(0, 0, 0, 0));
                    for (int sy = 0; sy < m_Selection.Height; ++sy)
                    {
                        for (int sx = 0; sx < m_Selection.Width; ++sx)
                        {
                            int gx = m_Selection.OriginX + sx;
                            int gy = m_Selection.OriginY + sy;
                            if (m_Selection.Mask[sy * m_Selection.Width + sx] && gx >= 0 && gx < gridW && gy >= 0 &&
                                gy < gridH)
                                m_Clipboard.Pixels[sy * m_Selection.Width + sx] = layer.Pixels[gy * gridW + gx];
                        }
                    }
                    m_Clipboard.HasFloating = true;
                }
                else
                {
                    m_Clipboard = m_Selection;
                }
                return true;
            }
            if (shortcutId == "Sprite_Cut" && m_Selection.Active)
            {
                if (!m_Selection.HasFloating)
                    LiftSelectionToFloating(layer, gridW, gridH);
                m_Clipboard = m_Selection;
                m_Selection.Clear();
                mode->SaveUndoState();
                return true;
            }
            if (shortcutId == "Sprite_Paste" && m_Clipboard.HasFloating)
            {
                if (m_Selection.HasFloating)
                    CommitFloatingSelection(layer, gridW, gridH, m_StampBoolOp);
                m_Selection = m_Clipboard;
                m_Selection.OffsetX += 2.0f;
                m_Selection.OffsetY += 2.0f;
                return true;
            }
            if (shortcutId == "Sprite_Commit" && m_Selection.Active)
            {
                CommitFloatingSelection(layer, gridW, gridH, m_StampBoolOp);
                mode->SaveUndoState();
                return true;
            }
            if (shortcutId == "Sprite_Cancel" && m_Selection.Active)
            {
                CancelOrClearSelection(layer, gridW, gridH, true);
                return true;
            }
            if (shortcutId == "Sprite_Delete" && m_Selection.Active)
            {
                CancelOrClearSelection(layer, gridW, gridH, false);
                mode->SaveUndoState();
                return true;
            }
        }
    }
    return false;
}

void PixelPaintSubmode::OnTimeGUIRender(SpriteEditorLayer *layer, SpriteMode *mode)
{
    if (!mode)
        return;

    // Ensure at least one frame & layer exist
    if (mode->m_PixelFrames.IsEmpty())
    {
        PixelFrame frame;
        PixelLayer l;
        l.Name = "Layer 1";
        l.Pixels.Resize(mode->m_PixelGridWidth * mode->m_PixelGridHeight, TEVector4(0, 0, 0, 0));
        frame.Layers.Add(l);
        mode->m_PixelFrames.Add(frame);
        mode->m_ActiveFrameIndex = 0;
        mode->m_ActiveLayerIndex = 0;
    }

    if (TimeGUI::BeginTable("##PiskelStudioLayout", 4, TimeGUITableFlags_Resizable | TimeGUITableFlags_BordersInnerV))
    {
        TimeGUI::TableSetupColumn("Tools", TimeGUITableColumnFlags_WidthFixed, 256.0f);
        TimeGUI::TableSetupColumn("Frames", TimeGUITableColumnFlags_WidthFixed, 134.0f);
        TimeGUI::TableSetupColumn("Canvas", TimeGUITableColumnFlags_WidthStretch, 0.6f);
        TimeGUI::TableSetupColumn("Preview & Layers", TimeGUITableColumnFlags_WidthFixed, 272.0f);

        // 1. Tool Strip (Left)
        TimeGUI::TableNextColumn();
        DrawToolPalette(mode);

        // 2. Animation Frame Strip (Center-Left)
        TimeGUI::TableNextColumn();
        DrawAnimationFrameStrip(mode);

        // 3. Pixel Canvas Viewport (Center)
        TimeGUI::TableNextColumn();
        DrawCanvasViewport(mode);

        // 4. Live Preview, Layers & Transforms (Right)
        TimeGUI::TableNextColumn();
        if (TimeGUI::BeginChild("##RightStudioSidebar", TEVector2(0, 0), false))
        {
            DrawLiveAnimatedPreview(mode);
            DrawLayersPanel(mode);
            DrawTransformPanel(mode);
            DrawPalettesPanel(mode);
        }
        TimeGUI::EndChild();

        TimeGUI::EndTable();
    }

    if (m_ShowResizeDialog)
    {
        DrawResizeModal(mode);
    }
}

void PixelPaintSubmode::DrawToolPalette(SpriteMode *mode)
{
    TimeGUI::BeginChild("##ToolPalettePane", TEVector2(0, 0), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "TOOLS");
    TimeGUI::Separator();

    float availW = TimeGUI::GetContentRegionAvail().x;
    float gap = 6.0f;
    float btnW = Max(60.0f, (availW - gap) * 0.5f);

    auto ToolBtn = [&](const TEString &label, PixelToolType type, const char *iconKey, const char *tooltip)
    {
        bool active = (m_ActiveTool == type);
        if (SpriteGizmoHelper::DrawHighlightButton(label, TEVector2(btnW, 30.0f), active, iconKey))
        {
            if (m_Selection.HasFloating && type != PixelToolType::MoveSelection &&
                type != PixelToolType::MarqueeSelect && type != PixelToolType::MagicWand)
            {
                if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
                {
                    auto &f = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
                    if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < f.Layers.Num())
                    {
                        CommitFloatingSelection(f.Layers[mode->m_ActiveLayerIndex], mode->m_PixelGridWidth,
                                                mode->m_PixelGridHeight, m_StampBoolOp);
                        mode->SaveUndoState();
                    }
                }
            }
            m_ActiveTool = type;
        }
        if (tooltip && TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip(tooltip);
    };

    // 2-Column Icon Tool Grid
    ToolBtn("Pen", PixelToolType::Pencil, SpriteIcons::Pen,
            "Pen: Paint pixels (1-64px). LMB paint | RMB erase | [ / ] brush size.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Mirror", PixelToolType::MirrorPen, SpriteIcons::MirrorPen,
            "Mirror Pen: Paint symmetrically across Mirror X (and Mirror Y if enabled). LMB paint | RMB erase.");

    ToolBtn("Bucket", PixelToolType::PaintBucket, SpriteIcons::Bucket,
            "Bucket: Flood-fill contiguous pixels matching the clicked color.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("All Col", PixelToolType::ColorReplaceBucket, SpriteIcons::ColorReplace,
            "Replace Color: Replace every matching pixel across the entire layer.");

    ToolBtn("Eraser", PixelToolType::Eraser, SpriteIcons::Eraser,
            "Eraser: Clear pixels to transparent using active brush size.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Dither", PixelToolType::DitheringPen, SpriteIcons::Dither,
            "Dither: Paint a checkerboard dither pattern. LMB dither | RMB erase.");

    ToolBtn("Line", PixelToolType::Line, SpriteIcons::Line,
            "Line: Drag to draw a crisp integer Bresenham line. Mirrors live if enabled.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Picker", PixelToolType::ColorPicker, SpriteIcons::ColorPicker,
            "Color Picker: Sample the pixel color under cursor into the active swatch.");

    ToolBtn("Rect", PixelToolType::Rectangle, SpriteIcons::Rect,
            "Rectangle: Drag to draw a pixel-aligned rectangle outline. Mirrors live if enabled.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Circle", PixelToolType::Circle, SpriteIcons::Circle,
            "Circle: Drag to draw an integer midpoint circle outline. Mirrors live if enabled.");

    ToolBtn("Select", PixelToolType::MarqueeSelect, SpriteIcons::Marquee,
            "Rect Marquee [M]: Drag to select a rectangular pixel region for moving/transforming.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Wand", PixelToolType::MagicWand, SpriteIcons::MagicWand,
            "Magic Wand [G]: Click to select contiguous matching-color pixels within Tolerance.");

    // Selection Boolean Mode & Gizmo Bar
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "GIZMO & SELECT BOOL");
    SpriteGizmoHelper::DrawGizmoModeBar(m_GizmoState, availW, "##pxgz_");

    float bGap = 4.0f;
    float bBtnW = Max(28.0f, (availW - bGap * 3.0f) * 0.25f);
    auto BoolBtn = [&](const char *id, const char *iconKey, PixelBooleanOp op, const char *tooltip)
    {
        if (SpriteGizmoHelper::DrawHighlightButton(id, TEVector2(bBtnW, 26.0f), m_SelectionBoolOp == op, iconKey))
            m_SelectionBoolOp = op;
        if (tooltip && TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip(tooltip);
    };
    BoolBtn("##pb_rep", SpriteIcons::Rect, PixelBooleanOp::Replace, "Selection Mode: Replace current selection.");
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##pb_add", SpriteIcons::BoolUnion, PixelBooleanOp::Add, "Selection Mode: Add (Union) to selection.");
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##pb_sub", SpriteIcons::BoolSubtract, PixelBooleanOp::Subtract,
            "Selection Mode: Subtract from selection.");
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##pb_int", SpriteIcons::BoolIntersect, PixelBooleanOp::Intersect,
            "Selection Mode: Intersect with selection.");

    if (m_ActiveTool == PixelToolType::MagicWand)
    {
        TimeGUI::Text("Wand Tolerance");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderFloat("##WandTol", &m_WandTolerance, 0.0f, 1.0f, "%.2f");
    }

    if (m_Selection.Active)
    {
        TimeGUI::Text("Commit Mode");
        const char *stampModes[] = {"Replace", "Add (Union)", "Subtract", "Intersect"};
        int stampIdx = TECast<int>(m_StampBoolOp);
        TimeGUI::SetNextItemWidth(-1);
        if (TimeGUI::Combo("##StampBool", &stampIdx, stampModes, 4))
            m_StampBoolOp = TECast<PixelBooleanOp>(stampIdx);

        float halfW = Max(50.0f, (availW - gap) * 0.5f);
        if (EditorUtils::SuccessIconButton("Apply##Sel", SpriteIcons::Save, TEVector2(halfW, 24.0f)))
        {
            if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
            {
                auto &f = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
                if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < f.Layers.Num())
                {
                    CommitFloatingSelection(f.Layers[mode->m_ActiveLayerIndex], mode->m_PixelGridWidth,
                                            mode->m_PixelGridHeight, m_StampBoolOp);
                    mode->SaveUndoState();
                }
            }
        }
        TimeGUI::SameLine(0.0f, gap);
        if (EditorUtils::DangerIconButton("Cancel##Sel", SpriteIcons::Delete, TEVector2(halfW, 24.0f)))
        {
            if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
            {
                auto &f = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
                if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < f.Layers.Num())
                    CancelOrClearSelection(f.Layers[mode->m_ActiveLayerIndex], mode->m_PixelGridWidth,
                                           mode->m_PixelGridHeight, true);
            }
        }
    }

    // Editable Brush Size (1..64px + Quick Presets)
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(1.0f, 0.8f, 0.4f, 1.0f), "PEN SIZE");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::SliderInt("##BrushSizeSlider", &m_BrushSize, 1, 64, "%d px");
    m_BrushSize = Clamp(m_BrushSize, 1, 64);

    const int brushPresets[4] = {1, 2, 4, 8};
    float pGap = 4.0f;
    float pW = Max(28.0f, (availW - pGap * 3.0f) * 0.25f);
    for (int i = 0; i < 4; ++i)
    {
        TEString lbl = TEString::FromInt(brushPresets[i]) + "px";
        if (SpriteGizmoHelper::DrawHighlightButton(lbl, TEVector2(pW, 24.0f), m_BrushSize == brushPresets[i]))
            m_BrushSize = brushPresets[i];
        if (i < 3)
            TimeGUI::SameLine(0.0f, pGap);
    }

    // Inline Canvas Resolution Controls
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(1.0f, 0.8f, 0.4f, 1.0f), "CANVAS SIZE");
    const int sizePresets[4] = {16, 32, 64, 128};
    for (int i = 0; i < 4; ++i)
    {
        TEString lbl = TEString::FromInt(sizePresets[i]);
        bool isCur = (mode->m_PixelGridWidth == sizePresets[i] && mode->m_PixelGridHeight == sizePresets[i]);
        if (SpriteGizmoHelper::DrawHighlightButton(lbl, TEVector2(pW, 24.0f), isCur))
        {
            ResizeCanvasGrid(mode, sizePresets[i], sizePresets[i], 4, true);
        }
        if (i < 3)
            TimeGUI::SameLine(0.0f, pGap);
    }
    float whW = Max(46.0f, (availW - gap) * 0.5f);
    TimeGUI::SetNextItemWidth(whW);
    TimeGUI::InputInt("##InlineW", &m_InlineCanvasW);
    TimeGUI::SameLine(0.0f, gap);
    TimeGUI::SetNextItemWidth(whW);
    TimeGUI::InputInt("##InlineH", &m_InlineCanvasH);
    m_InlineCanvasW = Clamp(m_InlineCanvasW, 4, 512);
    m_InlineCanvasH = Clamp(m_InlineCanvasH, 4, 512);

    if (TimeGUI::Button("Apply##CanvasWH", TEVector2(whW, 24.0f)))
    {
        ResizeCanvasGrid(mode, m_InlineCanvasW, m_InlineCanvasH, 4, true);
    }
    TimeGUI::SameLine(0.0f, gap);
    if (TimeGUI::Button("More...", TEVector2(whW, 24.0f)))
    {
        m_ShowResizeDialog = true;
        m_NewResizeWidth = mode->m_PixelGridWidth;
        m_NewResizeHeight = mode->m_PixelGridHeight;
    }

    // Symmetry & View Controls
    TimeGUI::Spacing();
    TimeGUI::Checkbox("Mirror X", &m_MirrorX);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Mirror strokes and shape previews horizontally across the center axis.");
    TimeGUI::SameLine(0.0f, 8.0f);
    TimeGUI::Checkbox("Mirror Y", &m_MirrorY);
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Mirror strokes and shape previews vertically across the center axis.");

    if (TimeGUI::Button("Reset View", TEVector2(availW, 22.0f)))
    {
        mode->m_CanvasPan = TEVector2(0.0f, 0.0f);
        mode->m_CanvasZoom = 1.0f;
    }
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Re-center canvas and reset scroll zoom to 1.0x. Pan only with Middle Mouse.");

    // Swatches
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Text("Swatches");
    TimeGUI::ColorEdit4("##Pri", (float *)&mode->m_PixelPaintColor,
                        TimeGUIColorEditFlags_NoInputs | TimeGUIColorEditFlags_AlphaBar);
    TimeGUI::SameLine();
    if (TimeGUI::Button("<->", TEVector2(34, 24)))
    {
        TESwap(mode->m_PixelPaintColor, m_SecondaryColor);
    }
    TimeGUI::SameLine();
    TimeGUI::ColorEdit4("##Sec", (float *)&m_SecondaryColor,
                        TimeGUIColorEditFlags_NoInputs | TimeGUIColorEditFlags_AlphaBar);

    // View & Onion Skin Options (no horizontal clipping!)
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Checkbox("Show Pixel Grid", &m_ShowGrid);
    TimeGUI::Checkbox("Tile Wrap 3x3", &m_SeamlessTileWrap);

    TimeGUI::Checkbox("Onion Skin", &m_EnableOnionSkin);
    if (m_EnableOnionSkin)
    {
        TimeGUI::Indent(8.0f);
        const char *onionModes[] = {"Past & Future", "Specific Keyframe"};
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::Combo("##OnionMode", &m_OnionMode, onionModes, 2);

        if (m_OnionMode == 0)
        {
            TimeGUI::Text("Past Frames");
            TimeGUI::SetNextItemWidth(-1);
            TimeGUI::SliderInt("##OnionPast", &m_OnionPastFrames, 0, 5);
            TimeGUI::Text("Future Frames");
            TimeGUI::SetNextItemWidth(-1);
            TimeGUI::SliderInt("##OnionFuture", &m_OnionFutureFrames, 0, 5);
        }
        else
        {
            int maxFrame = (mode->m_PixelFrames.Num() > 0) ? TECast<int>(mode->m_PixelFrames.Num() - 1) : 0;
            TimeGUI::Text("Keyframe");
            TimeGUI::SetNextItemWidth(-1);
            TimeGUI::SliderInt("##OnionKey", &m_OnionKeyframeIndex, 0, maxFrame);
        }
        TimeGUI::Text("Ghost Alpha");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderFloat("##OnionAlpha", &m_OnionOpacity, 0.05f, 0.80f, "%.2f");
        TimeGUI::Checkbox("Tint (Red/Blue)", &m_OnionColorTint);
        TimeGUI::Unindent(8.0f);
    }

    // Palette Presets (responsive widths, zero clipping)
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Text("Palette Presets");
    float palGap = 4.0f;
    float palW = Max(46.0f, (availW - palGap * 2.0f) / 3.0f);
    if (TimeGUI::Button("PICO-8", TEVector2(palW, 24.0f)))
    {
        mode->m_ColorHistory.Clear();
        const unsigned int pico8[] = {0xFF000000, 0xFF1D2B53, 0xFF7E2553, 0xFF008751, 0xFFAB5236, 0xFF5F574F,
                                      0xFFC2C3C7, 0xFFFFF1E8, 0xFFFF004D, 0xFFFFA300, 0xFFFFEC27, 0xFF00E436,
                                      0xFF29ADFF, 0xFF83769C, 0xFFFF77A8, 0xFFFFCCAA};
        for (int i = 0; i < 16; ++i)
        {
            unsigned int c = pico8[i];
            mode->m_ColorHistory.Add(TEVector4((c & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f,
                                               ((c >> 16) & 0xFF) / 255.0f, ((c >> 24) & 0xFF) / 255.0f));
        }
    }
    TimeGUI::SameLine(0.0f, palGap);
    if (TimeGUI::Button("GB", TEVector2(palW, 24.0f)))
    {
        mode->m_ColorHistory.Clear();
        mode->m_ColorHistory.Add(TEVector4(0.06f, 0.22f, 0.06f, 1.0f));
        mode->m_ColorHistory.Add(TEVector4(0.19f, 0.38f, 0.19f, 1.0f));
        mode->m_ColorHistory.Add(TEVector4(0.55f, 0.67f, 0.06f, 1.0f));
        mode->m_ColorHistory.Add(TEVector4(0.61f, 0.73f, 0.06f, 1.0f));
    }
    TimeGUI::SameLine(0.0f, palGap);
    if (TimeGUI::Button("DB32", TEVector2(palW, 24.0f)))
    {
        mode->m_ColorHistory.Clear();
        const unsigned int db32[] = {0xFF000000, 0xFF222034, 0xFF45283C, 0xFF663931, 0xFF8F563B, 0xFFDF7126, 0xFFD9A066,
                                     0xFFEEC39A, 0xFFFBF236, 0xFF99E550, 0xFF6ABE30, 0xFF37946E, 0xFF4B692F, 0xFF524B24,
                                     0xFF323C39, 0xFF3F3F74, 0xFF306082, 0xFF5B6EE1, 0xFF639BFF, 0xFF5FCDE4, 0xFFCBDBFC,
                                     0xFFFFFFFF, 0xFF9BADB7, 0xFF847E87, 0xFF696A6A, 0xFF595652, 0xFF76428A, 0xFFAC3232,
                                     0xFFD95763, 0xFFD77BBA, 0xFF8F974A, 0xFF8A6F30};
        for (int i = 0; i < 32; ++i)
        {
            unsigned int c = db32[i];
            mode->m_ColorHistory.Add(TEVector4((c & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f,
                                               ((c >> 16) & 0xFF) / 255.0f, ((c >> 24) & 0xFF) / 255.0f));
        }
    }

    TimeGUI::EndChild();
}

void PixelPaintSubmode::DrawAnimationFrameStrip(SpriteMode *mode)
{
    TimeGUI::BeginChild("##FrameStripPane", TEVector2(0, 0), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "FRAMES");
    TimeGUI::Separator();

    if (EditorUtils::ButtonWithIcon("Add Frame", SpriteIcons::Add, TEVector4(0, 0, 0, 0), TEVector2(-1, 28)))
    {
        PixelFrame newFrame;
        PixelLayer newLayer;
        newLayer.Name = "Layer 1";
        newLayer.Pixels.Resize(mode->m_PixelGridWidth * mode->m_PixelGridHeight, TEVector4(0, 0, 0, 0));
        newFrame.Layers.Add(newLayer);
        mode->m_PixelFrames.Add(newFrame);
        mode->m_ActiveFrameIndex = mode->m_PixelFrames.Num() - 1;
        mode->SaveUndoState();
    }

    if (TimeGUI::Button("Duplicate", TEVector2(-1, 24)))
    {
        if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
        {
            PixelFrame copy = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
            mode->m_PixelFrames.Insert(mode->m_ActiveFrameIndex + 1, copy);
            mode->m_ActiveFrameIndex++;
            mode->SaveUndoState();
        }
    }

    TimeGUI::Separator();

    // Frame Cards Stack
    for (int i = 0; i < mode->m_PixelFrames.Num(); i++)
    {
        TimeGUI::PushID(i);
        bool isCurrent = (mode->m_ActiveFrameIndex == i);

        TEString label = "Frame " + TEString::FromInt(i + 1);
        if (SpriteGizmoHelper::DrawHighlightButton(label, TEVector2(-32, 36), isCurrent))
        {
            mode->m_ActiveFrameIndex = i;
        }

        TimeGUI::SameLine(0.0f, 4.0f);
        if (EditorUtils::DangerIconButton("##DelF", SpriteIcons::Delete, TEVector2(26, 36)))
        {
            if (mode->m_PixelFrames.Num() > 1)
            {
                mode->m_PixelFrames.RemoveAt(i);
                if (mode->m_ActiveFrameIndex >= mode->m_PixelFrames.Num())
                    mode->m_ActiveFrameIndex = mode->m_PixelFrames.Num() - 1;
                mode->SaveUndoState();
                TimeGUI::PopID();
                break;
            }
        }

        TimeGUI::PopID();
    }

    TimeGUI::EndChild();
}

static void DrawPixelBufferSpans(TimeGUI::TimeGUIDrawList &dl, const TEArray<TEVector4> &pixels, int gridW, int gridH,
                                 const TEVector2 &origin, float cellDim, float opacity = 1.0f,
                                 const TEVector4 &tint = TEVector4(1.0f, 1.0f, 1.0f, 1.0f))
{
    if (pixels.IsEmpty() || gridW <= 0 || gridH <= 0 || pixels.Num() < gridW * gridH)
        return;

    for (int y = 0; y < gridH; ++y)
    {
        int startX = -1;
        TEVector4 runColor(0, 0, 0, 0);

        for (int x = 0; x < gridW; ++x)
        {
            TEVector4 c = pixels[y * gridW + x];
            c.x *= tint.x;
            c.y *= tint.y;
            c.z *= tint.z;
            c.w *= opacity * tint.w;

            if (c.w > 0.001f)
            {
                if (startX == -1)
                {
                    startX = x;
                    runColor = c;
                }
                else if (Abs(c.x - runColor.x) > 0.001f || Abs(c.y - runColor.y) > 0.001f ||
                         Abs(c.z - runColor.z) > 0.001f || Abs(c.w - runColor.w) > 0.001f)
                {
                    TEVector2 p1 = TEVector2(origin.x + startX * cellDim, origin.y + y * cellDim);
                    TEVector2 p2 = TEVector2(origin.x + x * cellDim, origin.y + (y + 1) * cellDim);
                    dl.AddRectFilled(p1, p2, TimeGUI::ColorConvertFloat4ToU32(runColor));
                    startX = x;
                    runColor = c;
                }
            }
            else if (startX != -1)
            {
                TEVector2 p1 = TEVector2(origin.x + startX * cellDim, origin.y + y * cellDim);
                TEVector2 p2 = TEVector2(origin.x + x * cellDim, origin.y + (y + 1) * cellDim);
                dl.AddRectFilled(p1, p2, TimeGUI::ColorConvertFloat4ToU32(runColor));
                startX = -1;
            }
        }

        if (startX != -1)
        {
            TEVector2 p1 = TEVector2(origin.x + startX * cellDim, origin.y + y * cellDim);
            TEVector2 p2 = TEVector2(origin.x + gridW * cellDim, origin.y + (y + 1) * cellDim);
            dl.AddRectFilled(p1, p2, TimeGUI::ColorConvertFloat4ToU32(runColor));
        }
    }
}

void PixelPaintSubmode::DrawCanvasViewport(SpriteMode *mode)
{
    TimeGUI::BeginChild("##PixelCanvasPane", TEVector2(0, 0), true);
    TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
    TEVector2 canvasSize = TimeGUI::GetContentRegionAvail();

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(canvasPos, TEVector2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y), true);
    dl.AddRectFilled(canvasPos, TEVector2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
                     TIMEGUI_COL32(18, 18, 22, 255));

    int gridW = Max(1, mode->m_PixelGridWidth);
    int gridH = Max(1, mode->m_PixelGridHeight);
    if (canvasSize.x <= 4.0f || canvasSize.y <= 4.0f)
    {
        dl.PopClipRect();
        TimeGUI::EndChild();
        return;
    }

    if (mode->m_CanvasZoom != mode->m_CanvasZoom || mode->m_CanvasZoom > 1e30f || mode->m_CanvasZoom < -1e30f)
        mode->m_CanvasZoom = 1.0f;
    mode->m_CanvasZoom = Clamp(mode->m_CanvasZoom, 1.0f, 20.0f);
    if (mode->m_CanvasPan.x != mode->m_CanvasPan.x || mode->m_CanvasPan.x > 1e30f || mode->m_CanvasPan.x < -1e30f)
        mode->m_CanvasPan.x = 0.0f;
    if (mode->m_CanvasPan.y != mode->m_CanvasPan.y || mode->m_CanvasPan.y > 1e30f || mode->m_CanvasPan.y < -1e30f)
        mode->m_CanvasPan.y = 0.0f;

    float cellDim = Min(canvasSize.x / (float)gridW, canvasSize.y / (float)gridH) * mode->m_CanvasZoom;
    if (cellDim <= 0.001f || cellDim != cellDim || cellDim > 1e30f || cellDim < -1e30f)
        cellDim = 1.0f;

    float drawW = gridW * cellDim;
    float drawH = gridH * cellDim;
    float maxPanX = Max(0.0f, (drawW - canvasSize.x) * 0.5f);
    float maxPanY = Max(0.0f, (drawH - canvasSize.y) * 0.5f);
    mode->m_CanvasPan.x = Clamp(mode->m_CanvasPan.x, -maxPanX, maxPanX);
    mode->m_CanvasPan.y = Clamp(mode->m_CanvasPan.y, -maxPanY, maxPanY);

    TEVector2 origin = TEVector2(canvasPos.x + (canvasSize.x - drawW) * 0.5f + mode->m_CanvasPan.x,
                                 canvasPos.y + (canvasSize.y - drawH) * 0.5f + mode->m_CanvasPan.y);

    // 1. Checkerboard Background
    dl.AddRectFilled(origin, TEVector2(origin.x + gridW * cellDim, origin.y + gridH * cellDim),
                     TIMEGUI_COL32(26, 26, 30, 255));
    float checkSize = Max(16.0f, cellDim);
    for (float y = 0; y < gridH * cellDim; y += checkSize)
    {
        int iy = (int)(y / checkSize);
        for (float x = 0; x < gridW * cellDim; x += checkSize)
        {
            int ix = (int)(x / checkSize);
            if ((ix + iy) % 2 == 1)
            {
                dl.AddRectFilled(TEVector2(origin.x + x, origin.y + y),
                                 TEVector2(origin.x + Min(x + checkSize, gridW * cellDim),
                                           origin.y + Min(y + checkSize, gridH * cellDim)),
                                 TIMEGUI_COL32(34, 34, 40, 255));
            }
        }
    }

    // 2. Seamless 3x3 Tilemap Wrap Preview
    if (m_SeamlessTileWrap && mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        const auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (dx == 0 && dy == 0)
                    continue;
                TEVector2 tileOrigin = TEVector2(origin.x + dx * gridW * cellDim, origin.y + dy * gridH * cellDim);
                for (const auto &layer : frame.Layers)
                {
                    if (layer.Visible)
                    {
                        DrawPixelBufferSpans(dl, layer.Pixels, gridW, gridH, tileOrigin, cellDim,
                                             layer.Opacity * 0.45f);
                    }
                }
            }
        }
    }

    // 3. Onion Skinning
    if (m_EnableOnionSkin && mode->m_PixelFrames.Num() > 1)
    {
        int curF = mode->m_ActiveFrameIndex;
        int totalF = mode->m_PixelFrames.Num();

        auto DrawGhost = [&](int fIdx, float baseAlpha, const TEVector4 &tint)
        {
            if (fIdx < 0 || fIdx >= totalF || fIdx == curF)
                return;
            const auto &gFrame = mode->m_PixelFrames[fIdx];
            for (const auto &layer : gFrame.Layers)
            {
                if (layer.Visible)
                {
                    DrawPixelBufferSpans(dl, layer.Pixels, gridW, gridH, origin, cellDim, baseAlpha * layer.Opacity,
                                         m_OnionColorTint ? tint : TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
                }
            }
        };

        if (m_OnionMode == 0)
        {
            for (int p = 1; p <= m_OnionPastFrames; ++p)
            {
                if (curF - p < 0)
                    break;
                DrawGhost(curF - p, m_OnionOpacity / (float)p, TEVector4(1.0f, 0.3f, 0.3f, 1.0f));
            }
            for (int f = 1; f <= m_OnionFutureFrames; ++f)
            {
                if (curF + f >= totalF)
                    break;
                DrawGhost(curF + f, m_OnionOpacity / (float)f, TEVector4(0.3f, 0.6f, 1.0f, 1.0f));
            }
        }
        else if (m_OnionMode == 1)
        {
            DrawGhost(m_OnionKeyframeIndex, m_OnionOpacity, TEVector4(1.0f, 0.9f, 0.3f, 1.0f));
        }
    }

    // 4. Active Frame Composite
    if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
        for (int l = 0; l < frame.Layers.Num(); l++)
        {
            const auto &layer = frame.Layers[l];
            if (layer.Visible)
            {
                DrawPixelBufferSpans(dl, layer.Pixels, gridW, gridH, origin, cellDim, layer.Opacity);
            }
        }
    }

    // 5. Floating Selection Preview (nearest-neighbor transformed)
    if (m_Selection.Active && m_Selection.HasFloating)
    {
        for (int y = 0; y < gridH; ++y)
        {
            for (int x = 0; x < gridW; ++x)
            {
                TEVector4 sc;
                if (SampleTransformedSelection(TECast<float>(x) + 0.5f, TECast<float>(y) + 0.5f, sc) && sc.w > 0.001f)
                {
                    TEVector2 p1(origin.x + x * cellDim, origin.y + y * cellDim);
                    TEVector2 p2(origin.x + (x + 1) * cellDim, origin.y + (y + 1) * cellDim);
                    dl.AddRectFilled(p1, p2, TimeGUI::ColorConvertFloat4ToU32(sc));
                }
            }
        }
    }

    // 6. Live Shape Preview Overlay (Line, Rect, Circle) with live Mirror X/Y
    if (m_IsDraggingShape)
    {
        TEArray<TEVector4> preview;
        preview.Resize(gridW * gridH, TEVector4(0, 0, 0, 0));
        int x0 = TECast<int>(m_ShapeStartCoord.x);
        int y0 = TECast<int>(m_ShapeStartCoord.y);
        int x1 = TECast<int>(m_ShapeCurrentCoord.x);
        int y1 = TECast<int>(m_ShapeCurrentCoord.y);
        auto DrawShapeInto = [&](TEArray<TEVector4> &buf, int sx0, int sy0, int sx1, int sy1)
        {
            if (m_ActiveTool == PixelToolType::Line)
                DrawBresenhamLine(buf, gridW, gridH, sx0, sy0, sx1, sy1, mode->m_PixelPaintColor, m_BrushSize);
            else if (m_ActiveTool == PixelToolType::Rectangle)
                DrawRectOutline(buf, gridW, gridH, sx0, sy0, sx1, sy1, mode->m_PixelPaintColor, m_BrushSize);
            else if (m_ActiveTool == PixelToolType::Circle)
            {
                int r = TECast<int>(Hypot(TECast<float>(sx1 - sx0), TECast<float>(sy1 - sy0)));
                DrawMidpointCircle(buf, gridW, gridH, sx0, sy0, r, mode->m_PixelPaintColor, m_BrushSize);
            }
        };
        DrawShapeInto(preview, x0, y0, x1, y1);
        if (m_MirrorX)
            DrawShapeInto(preview, gridW - 1 - x0, y0, gridW - 1 - x1, y1);
        if (m_MirrorY)
            DrawShapeInto(preview, x0, gridH - 1 - y0, x1, gridH - 1 - y1);
        if (m_MirrorX && m_MirrorY)
            DrawShapeInto(preview, gridW - 1 - x0, gridH - 1 - y0, gridW - 1 - x1, gridH - 1 - y1);
        DrawPixelBufferSpans(dl, preview, gridW, gridH, origin, cellDim, 0.85f);
    }

    // 7. Grid Lines
    if (m_ShowGrid && cellDim >= 6.0f)
    {
        for (int y = 0; y <= gridH; y++)
            dl.AddLine(TEVector2(origin.x, origin.y + y * cellDim),
                       TEVector2(origin.x + gridW * cellDim, origin.y + y * cellDim), TIMEGUI_COL32(50, 50, 55, 100));
        for (int x = 0; x <= gridW; x++)
            dl.AddLine(TEVector2(origin.x + x * cellDim, origin.y),
                       TEVector2(origin.x + x * cellDim, origin.y + gridH * cellDim), TIMEGUI_COL32(50, 50, 55, 100));
    }

    // 8. Mirror Symmetry Axes (X and/or Y)
    if (m_ActiveTool == PixelToolType::MirrorPen || m_MirrorX)
    {
        float midX = origin.x + (gridW * 0.5f) * cellDim;
        dl.AddLine(TEVector2(midX, origin.y), TEVector2(midX, origin.y + gridH * cellDim), TIMEGUI_COL32(0, 200, 255, 180),
                   1.5f);
    }
    if (m_MirrorY)
    {
        float midY = origin.y + (gridH * 0.5f) * cellDim;
        dl.AddLine(TEVector2(origin.x, midY), TEVector2(origin.x + gridW * cellDim, midY), TIMEGUI_COL32(0, 200, 255, 180),
                   1.5f);
    }

    // 9. Active Selection Dotted Outline & EditorUtils Gizmo
    bool hovered = TimeGUI::IsWindowHovered();
    TEVector2 mousePos = TimeGUI::GetMousePos();
    bool gizmoConsumed = false;

    if (m_Selection.Active && mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
        if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < frame.Layers.Num())
        {
            auto &layer = frame.Layers[mode->m_ActiveLayerIndex];
            TEVector2 selMin, selMax;
            GetSelectionBoundsScreen(origin, cellDim, selMin, selMax);
            SpriteGizmoHelper::DrawSelectionBox(dl, selMin, selMax);

            TEVector2 selCenter((selMin.x + selMax.x) * 0.5f, (selMin.y + selMax.y) * 0.5f);
            bool leftClick = hovered && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left);
            bool leftDown = TimeGUI::IsMouseDown(TimeGUIMouseButton_Left);
            bool leftRel = TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left);
            bool shiftHeld = TimeGUI::GetIO().KeyShift;

            TEVector2 deltaScreen;
            float deltaAngle = 0.0f;
            TEVector2 scaleFactor(1.0f, 1.0f);

            bool wasDragging = m_GizmoState.IsDragging;
            gizmoConsumed = SpriteGizmoHelper::DrawAndHandleGizmo(dl, m_GizmoState, selCenter, mousePos, leftClick,
                                                                  leftDown, leftRel, shiftHeld, deltaScreen,
                                                                  deltaAngle, scaleFactor);
            if (gizmoConsumed)
            {
                if (!wasDragging && !m_Selection.HasFloating)
                    LiftSelectionToFloating(layer, gridW, gridH);
                m_Selection.OffsetX += deltaScreen.x / cellDim;
                m_Selection.OffsetY += deltaScreen.y / cellDim;
                m_Selection.RotationDeg += deltaAngle;
                m_Selection.Scale.x = Clamp(m_Selection.Scale.x * scaleFactor.x, 0.2f, 8.0f);
                m_Selection.Scale.y = Clamp(m_Selection.Scale.y * scaleFactor.y, 0.2f, 8.0f);
            }
        }
    }

    // Live Marquee Selection Drag Box
    if (m_IsDraggingMarquee)
    {
        float x0 = Min(m_ShapeStartCoord.x, m_ShapeCurrentCoord.x);
        float y0 = Min(m_ShapeStartCoord.y, m_ShapeCurrentCoord.y);
        float x1 = Max(m_ShapeStartCoord.x, m_ShapeCurrentCoord.x) + 1.0f;
        float y1 = Max(m_ShapeStartCoord.y, m_ShapeCurrentCoord.y) + 1.0f;
        SpriteGizmoHelper::DrawSelectionBox(dl, TEVector2(origin.x + x0 * cellDim, origin.y + y0 * cellDim),
                                            TEVector2(origin.x + x1 * cellDim, origin.y + y1 * cellDim));
    }

    // 10. Interactive Painting / Shape / Selection Mouse Handling
    // (All keyboard shortcuts are routed via ShortcutManager -> OnShortcut)
    if (hovered && !gizmoConsumed && mode->m_ActiveFrameIndex >= 0 &&
        mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
        if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < frame.Layers.Num())
        {
            auto &layer = frame.Layers[mode->m_ActiveLayerIndex];
            if (!layer.Locked)
            {
                int cellX = TECast<int>(Floor((mousePos.x - origin.x) / cellDim));
                int cellY = TECast<int>(Floor((mousePos.y - origin.y) / cellDim));
                bool inBounds = (cellX >= 0 && cellX < gridW && cellY >= 0 && cellY < gridH);

                if (inBounds)
                {
                    // Actual Brush Footprint Hover Cursor
                    int half = m_BrushSize / 2;
                    int hx0 = cellX - half;
                    int hy0 = cellY - half;
                    int hx1 = hx0 + m_BrushSize;
                    int hy1 = hy0 + m_BrushSize;
                    if (m_ActiveTool == PixelToolType::MarqueeSelect || m_ActiveTool == PixelToolType::MagicWand ||
                        m_ActiveTool == PixelToolType::PaintBucket || m_ActiveTool == PixelToolType::ColorPicker)
                    {
                        hx0 = cellX;
                        hy0 = cellY;
                        hx1 = cellX + 1;
                        hy1 = cellY + 1;
                    }
                    TEVector2 h1(origin.x + hx0 * cellDim, origin.y + hy0 * cellDim);
                    TEVector2 h2(origin.x + hx1 * cellDim, origin.y + hy1 * cellDim);
                    dl.AddRect(h1, h2, TIMEGUI_COL32(255, 255, 255, 210), 0.0f, 0, 1.5f);

                    if (m_ActiveTool == PixelToolType::MirrorPen)
                    {
                        int mirrorX = gridW - 1 - cellX;
                        TEVector2 m1(origin.x + (mirrorX - half) * cellDim, origin.y + hy0 * cellDim);
                        TEVector2 m2(m1.x + m_BrushSize * cellDim, m1.y + m_BrushSize * cellDim);
                        dl.AddRect(m1, m2, TIMEGUI_COL32(56, 189, 248, 210), 0.0f, 0, 1.5f);
                    }
                }

                // Selection Drag-to-Move inside bounds
                if (m_Selection.Active && (m_ActiveTool == PixelToolType::MarqueeSelect ||
                                           m_ActiveTool == PixelToolType::MoveSelection))
                {
                    TEVector2 selMin, selMax;
                    GetSelectionBoundsScreen(origin, cellDim, selMin, selMax);
                    bool insideSel = (mousePos.x >= selMin.x && mousePos.x <= selMax.x && mousePos.y >= selMin.y &&
                                      mousePos.y <= selMax.y);
                    if (insideSel && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left) &&
                        m_SelectionBoolOp == PixelBooleanOp::Replace)
                    {
                        if (!m_Selection.HasFloating)
                            LiftSelectionToFloating(layer, gridW, gridH);
                        m_IsDraggingSelection = true;
                        m_SelectionDragStartMouse = mousePos;
                        m_SelectionDragStartOffset = TEVector2(m_Selection.OffsetX, m_Selection.OffsetY);
                    }
                }

                if (m_IsDraggingSelection)
                {
                    if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
                    {
                        m_Selection.OffsetX =
                            m_SelectionDragStartOffset.x + (mousePos.x - m_SelectionDragStartMouse.x) / cellDim;
                        m_Selection.OffsetY =
                            m_SelectionDragStartOffset.y + (mousePos.y - m_SelectionDragStartMouse.y) / cellDim;
                    }
                    else
                    {
                        m_IsDraggingSelection = false;
                    }
                }
                else if (m_ActiveTool == PixelToolType::MarqueeSelect)
                {
                    if (inBounds && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
                    {
                        m_IsDraggingMarquee = true;
                        m_ShapeStartCoord = TEVector2(TECast<float>(cellX), TECast<float>(cellY));
                        m_ShapeCurrentCoord = m_ShapeStartCoord;
                    }
                    if (m_IsDraggingMarquee)
                    {
                        m_ShapeCurrentCoord =
                            TEVector2(TECast<float>(Clamp(cellX, 0, gridW - 1)), TECast<float>(Clamp(cellY, 0, gridH - 1)));
                        if (TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left))
                        {
                            m_IsDraggingMarquee = false;
                            if (m_Selection.HasFloating)
                            {
                                CommitFloatingSelection(layer, gridW, gridH, m_StampBoolOp);
                                mode->SaveUndoState();
                            }
                            SelectRectMarquee(TECast<int>(m_ShapeStartCoord.x), TECast<int>(m_ShapeStartCoord.y),
                                              TECast<int>(m_ShapeCurrentCoord.x), TECast<int>(m_ShapeCurrentCoord.y),
                                              gridW, gridH);
                        }
                    }
                }
                else if (m_ActiveTool == PixelToolType::MagicWand)
                {
                    if (inBounds && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
                    {
                        if (m_Selection.HasFloating)
                        {
                            CommitFloatingSelection(layer, gridW, gridH, m_StampBoolOp);
                            mode->SaveUndoState();
                        }
                        SelectMagicWand(layer.Pixels, gridW, gridH, cellX, cellY, m_WandTolerance);
                    }
                }
                else if (m_ActiveTool == PixelToolType::Line || m_ActiveTool == PixelToolType::Rectangle ||
                         m_ActiveTool == PixelToolType::Circle)
                {
                    if (inBounds && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
                    {
                        m_IsDraggingShape = true;
                        m_ShapeStartCoord = TEVector2(TECast<float>(cellX), TECast<float>(cellY));
                        m_ShapeCurrentCoord = m_ShapeStartCoord;
                    }
                    if (m_IsDraggingShape)
                    {
                        m_ShapeCurrentCoord =
                            TEVector2(TECast<float>(Clamp(cellX, 0, gridW - 1)), TECast<float>(Clamp(cellY, 0, gridH - 1)));
                        if (TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left))
                        {
                            m_IsDraggingShape = false;
                            int x0 = TECast<int>(m_ShapeStartCoord.x);
                            int y0 = TECast<int>(m_ShapeStartCoord.y);
                            int x1 = TECast<int>(m_ShapeCurrentCoord.x);
                            int y1 = TECast<int>(m_ShapeCurrentCoord.y);
                            auto CommitShape = [&](int sx0, int sy0, int sx1, int sy1)
                            {
                                if (m_ActiveTool == PixelToolType::Line)
                                    DrawBresenhamLine(layer.Pixels, gridW, gridH, sx0, sy0, sx1, sy1,
                                                      mode->m_PixelPaintColor, m_BrushSize);
                                else if (m_ActiveTool == PixelToolType::Rectangle)
                                    DrawRectOutline(layer.Pixels, gridW, gridH, sx0, sy0, sx1, sy1,
                                                    mode->m_PixelPaintColor, m_BrushSize);
                                else if (m_ActiveTool == PixelToolType::Circle)
                                {
                                    int r = TECast<int>(Hypot(TECast<float>(sx1 - sx0), TECast<float>(sy1 - sy0)));
                                    DrawMidpointCircle(layer.Pixels, gridW, gridH, sx0, sy0, r, mode->m_PixelPaintColor,
                                                       m_BrushSize);
                                }
                            };
                            CommitShape(x0, y0, x1, y1);
                            if (m_MirrorX)
                                CommitShape(gridW - 1 - x0, y0, gridW - 1 - x1, y1);
                            if (m_MirrorY)
                                CommitShape(x0, gridH - 1 - y0, x1, gridH - 1 - y1);
                            if (m_MirrorX && m_MirrorY)
                                CommitShape(gridW - 1 - x0, gridH - 1 - y0, gridW - 1 - x1, gridH - 1 - y1);
                            mode->AddColorToHistory(mode->m_PixelPaintColor);
                            mode->SaveUndoState();
                        }
                    }
                }
                else if (inBounds)
                {
                    bool rightDown = TimeGUI::IsMouseDown(TimeGUIMouseButton_Right);
                    bool leftDown = TimeGUI::IsMouseDown(TimeGUIMouseButton_Left);
                    auto StampWithSymmetry = [&](int px, int py, const TEVector4 &col, bool dither)
                    {
                        auto Put = [&](int tx, int ty)
                        {
                            if (dither)
                                DrawDitherPixel(layer.Pixels, gridW, gridH, tx, ty, col, m_BrushSize);
                            else
                                DrawBrushPixel(layer.Pixels, gridW, gridH, tx, ty, col, m_BrushSize);
                        };
                        bool mx = m_MirrorX || (m_ActiveTool == PixelToolType::MirrorPen);
                        Put(px, py);
                        if (mx)
                            Put(gridW - 1 - px, py);
                        if (m_MirrorY)
                            Put(px, gridH - 1 - py);
                        if (mx && m_MirrorY)
                            Put(gridW - 1 - px, gridH - 1 - py);
                    };

                    if (rightDown &&
                        (m_ActiveTool == PixelToolType::Pencil || m_ActiveTool == PixelToolType::MirrorPen ||
                         m_ActiveTool == PixelToolType::DitheringPen || m_ActiveTool == PixelToolType::Eraser))
                    {
                        StampWithSymmetry(cellX, cellY, TEVector4(0, 0, 0, 0), false);
                    }
                    else if (leftDown)
                    {
                        TEVector4 drawCol = mode->m_PixelPaintColor;
                        if (m_ActiveTool == PixelToolType::Pencil || m_ActiveTool == PixelToolType::MirrorPen)
                        {
                            StampWithSymmetry(cellX, cellY, drawCol, false);
                            mode->AddColorToHistory(drawCol);
                        }
                        else if (m_ActiveTool == PixelToolType::DitheringPen)
                        {
                            StampWithSymmetry(cellX, cellY, drawCol, true);
                            mode->AddColorToHistory(drawCol);
                        }
                        else if (m_ActiveTool == PixelToolType::Eraser)
                        {
                            StampWithSymmetry(cellX, cellY, TEVector4(0, 0, 0, 0), false);
                        }
                        else if (m_ActiveTool == PixelToolType::PaintBucket &&
                                 TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
                        {
                            TEVector4 target = layer.Pixels[cellY * gridW + cellX];
                            FloodFill(layer.Pixels, gridW, gridH, cellX, cellY, target, drawCol);
                            mode->AddColorToHistory(drawCol);
                            mode->SaveUndoState();
                        }
                        else if (m_ActiveTool == PixelToolType::ColorReplaceBucket &&
                                 TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
                        {
                            TEVector4 target = layer.Pixels[cellY * gridW + cellX];
                            ReplaceColor(layer.Pixels, gridW, gridH, target, drawCol);
                            mode->AddColorToHistory(drawCol);
                            mode->SaveUndoState();
                        }
                        else if (m_ActiveTool == PixelToolType::ColorPicker &&
                                 TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
                        {
                            mode->m_PixelPaintColor = layer.Pixels[cellY * gridW + cellX];
                            m_ActiveTool = PixelToolType::Pencil;
                        }
                    }

                    if ((TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left) ||
                         TimeGUI::IsMouseReleased(TimeGUIMouseButton_Right)) &&
                        (m_ActiveTool == PixelToolType::Pencil || m_ActiveTool == PixelToolType::MirrorPen ||
                         m_ActiveTool == PixelToolType::DitheringPen || m_ActiveTool == PixelToolType::Eraser))
                    {
                        mode->SaveUndoState();
                    }
                }
            }
        }

        // Scroll-Wheel Zoom (min 1.0x fit-to-center; MMB-only pan clamped within bounds when zoomed in)
        float wheel = TimeGUI::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            mode->m_CanvasZoom = Clamp(mode->m_CanvasZoom + wheel * 0.15f, 1.0f, 20.0f);
        }
        float zDrawW = gridW * Min(canvasSize.x / (float)gridW, canvasSize.y / (float)gridH) * mode->m_CanvasZoom;
        float zDrawH = gridH * Min(canvasSize.x / (float)gridW, canvasSize.y / (float)gridH) * mode->m_CanvasZoom;
        float zMaxPanX = Max(0.0f, (zDrawW - canvasSize.x) * 0.5f);
        float zMaxPanY = Max(0.0f, (zDrawH - canvasSize.y) * 0.5f);
        if (TimeGUI::IsMouseDragging(TimeGUIMouseButton_Middle) && (zMaxPanX > 0.0f || zMaxPanY > 0.0f))
        {
            mode->m_CanvasPan.x += TimeGUI::GetIO().MouseDelta.x;
            mode->m_CanvasPan.y += TimeGUI::GetIO().MouseDelta.y;
        }
        mode->m_CanvasPan.x = Clamp(mode->m_CanvasPan.x, -zMaxPanX, zMaxPanX);
        mode->m_CanvasPan.y = Clamp(mode->m_CanvasPan.y, -zMaxPanY, zMaxPanY);
    }

    // Bottom Status Coordinates
    TimeGUI::SetCursorPos(TEVector2(12, canvasSize.y - 28));
    TimeGUI::TextColored(TEVector4(0.8f, 0.8f, 0.8f, 0.9f), "x%.2f [%dx%d] Brush:%dpx Frame %d/%d", mode->m_CanvasZoom,
                         mode->m_PixelGridWidth, mode->m_PixelGridHeight, m_BrushSize, mode->m_ActiveFrameIndex + 1,
                         mode->m_PixelFrames.Num());

    dl.PopClipRect();
    TimeGUI::EndChild();
}

void PixelPaintSubmode::DrawLiveAnimatedPreview(SpriteMode *mode)
{
    TimeGUI::BeginChild("##PreviewPane", TEVector2(0, 130), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "PREVIEW");
    TimeGUI::Separator();

    TEVector2 previewPos = TimeGUI::GetCursorScreenPos();
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    float previewBox = 72.0f;

    dl.PushClipRect(previewPos, TEVector2(previewPos.x + previewBox, previewPos.y + previewBox), true);
    dl.AddRectFilled(previewPos, TEVector2(previewPos.x + previewBox, previewPos.y + previewBox),
                     TIMEGUI_COL32(15, 15, 20, 255), 4.0f);

    if (!mode->m_PixelFrames.IsEmpty() && m_PreviewFrameIndex >= 0 &&
        m_PreviewFrameIndex < mode->m_PixelFrames.Num())
    {
        const auto &frame = mode->m_PixelFrames[m_PreviewFrameIndex];
        int gridW = Max(1, mode->m_PixelGridWidth);
        int gridH = Max(1, mode->m_PixelGridHeight);
        float cellDim = previewBox / (float)Max(gridW, gridH);

        for (const auto &layer : frame.Layers)
        {
            if (layer.Visible)
                DrawPixelBufferSpans(dl, layer.Pixels, gridW, gridH, previewPos, cellDim, layer.Opacity);
        }
    }
    dl.PopClipRect();

    TimeGUI::Dummy(TEVector2(previewBox, previewBox));
    TimeGUI::SameLine(previewBox + 14.0f);

    TimeGUI::BeginGroup();
    TimeGUI::SetNextItemWidth(95);
    TimeGUI::SliderInt("FPS", &m_PreviewFPS, 1, 30);

    if (EditorUtils::ButtonWithIcon(m_IsPlayingPreview ? "Pause" : "Play",
                                    m_IsPlayingPreview ? SpriteIcons::Pause : SpriteIcons::Play,
                                    TEVector4(0, 0, 0, 0), TEVector2(88, 26)))
    {
        m_IsPlayingPreview = !m_IsPlayingPreview;
    }
    TimeGUI::EndGroup();

    TimeGUI::EndChild();
}

void PixelPaintSubmode::DrawLayersPanel(SpriteMode *mode)
{
    TimeGUI::BeginChild("##LayersPane", TEVector2(0, 165), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "LAYERS");
    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 38);

    if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];

        if (EditorUtils::ButtonWithIcon("##AddPxLayer", SpriteIcons::Add, TEVector4(0, 0, 0, 0), TEVector2(26, 22)))
        {
            PixelLayer newLayer;
            newLayer.Name = "Layer " + TEString::FromInt(frame.Layers.Num() + 1);
            newLayer.Pixels.Resize(mode->m_PixelGridWidth * mode->m_PixelGridHeight, TEVector4(0, 0, 0, 0));
            frame.Layers.Add(newLayer);
            mode->m_ActiveLayerIndex = frame.Layers.Num() - 1;
            mode->SaveUndoState();
        }

        TimeGUI::Separator();

        for (int l = frame.Layers.Num() - 1; l >= 0; l--)
        {
            TimeGUI::PushID(l);
            auto &layer = frame.Layers[l];
            bool active = (mode->m_ActiveLayerIndex == l);

            TimeGUI::Checkbox("##Vis", &layer.Visible);
            TimeGUI::SameLine();

            float totalRowW = TimeGUI::GetContentRegionAvail().x;
            float nameW = Max(40.0f, totalRowW - 108.0f);

            if (TimeGUI::Selectable(layer.Name.c_str(), active, 0, TEVector2(nameW, 20)))
            {
                mode->m_ActiveLayerIndex = l;
            }

            TimeGUI::SameLine();
            const char *blendNames[] = {"Norm", "Mult", "Add", "Ovl"};
            int bIdx = TECast<int>(layer.BlendMode);
            TimeGUI::SetNextItemWidth(54);
            if (TimeGUI::Combo("##Blend", &bIdx, blendNames, 4))
            {
                layer.BlendMode = TECast<PixelBlendMode>(bIdx);
                mode->SaveUndoState();
            }

            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(44);
            TimeGUI::DragFloat("##Op", &layer.Opacity, 0.05f, 0.0f, 1.0f, "%.1f");

            TimeGUI::PopID();
        }
    }

    TimeGUI::EndChild();
}

void PixelPaintSubmode::DrawTransformPanel(SpriteMode *mode)
{
    TimeGUI::BeginChild("##TransformPane", TEVector2(0, 178), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "TRANSFORM & FX");
    TimeGUI::Separator();

    if (mode->m_ActiveFrameIndex >= 0 && mode->m_ActiveFrameIndex < mode->m_PixelFrames.Num())
    {
        auto &frame = mode->m_PixelFrames[mode->m_ActiveFrameIndex];
        if (mode->m_ActiveLayerIndex >= 0 && mode->m_ActiveLayerIndex < frame.Layers.Num())
        {
            auto &layer = frame.Layers[mode->m_ActiveLayerIndex];
            int w = mode->m_PixelGridWidth;
            int h = mode->m_PixelGridHeight;

            float availW = TimeGUI::GetContentRegionAvail().x;
            float btnW = Max(60.0f, (availW - 8.0f) * 0.5f);

            if (TimeGUI::Button("Flip Horiz", TEVector2(btnW, 24)))
            {
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w / 2; x++)
                        TESwap(layer.Pixels[y * w + x], layer.Pixels[y * w + (w - 1 - x)]);
                mode->SaveUndoState();
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("Flip Vert", TEVector2(btnW, 24)))
            {
                for (int y = 0; y < h / 2; y++)
                    for (int x = 0; x < w; x++)
                        TESwap(layer.Pixels[y * w + x], layer.Pixels[(h - 1 - y) * w + x]);
                mode->SaveUndoState();
            }

            if (TimeGUI::Button("Rotate 90", TEVector2(btnW, 24)) && w == h)
            {
                TEArray<TEVector4> rotated;
                rotated.Resize(w * h, TEVector4(0, 0, 0, 0));
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++)
                        rotated[x * w + (w - 1 - y)] = layer.Pixels[y * w + x];
                layer.Pixels = rotated;
                mode->SaveUndoState();
            }
            TimeGUI::SameLine();
            if (TimeGUI::Button("Auto-Outline", TEVector2(btnW, 24)))
            {
                SpriteEditorUtils::ApplyOutline(layer.Pixels, w, h, m_OutlineColor, m_OutlineEightWay);
                mode->SaveUndoState();
            }

            TimeGUI::Checkbox("8-Way", &m_OutlineEightWay);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(availW - 80.0f);
            TimeGUI::ColorEdit4("##OutCol", (float *)&m_OutlineColor, TimeGUIColorEditFlags_NoInputs);

            TimeGUI::Checkbox("Bayer 4x4 Dither", &m_UseBayerDither);
            TimeGUI::SameLine();
            TimeGUI::Checkbox("9-Slice", &m_ShowNineSliceGuides);
        }
    }

    TimeGUI::EndChild();
}

void PixelPaintSubmode::DrawPalettesPanel(SpriteMode *mode)
{
    TimeGUI::BeginChild("##PalettePane", TEVector2(0, 0), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "PALETTES & RAMPS");
    TimeGUI::Separator();

    if (TimeGUI::Button("Build 5-Step Ramp", TEVector2(-1, 22)))
    {
        m_ActiveRamp = SpriteEditorUtils::GeneratePaletteRamp(mode->m_PixelPaintColor, 5);
    }
    TimeGUI::Checkbox("Lock Brush to Ramp", &m_LockToPalette);

    if (!m_ActiveRamp.IsEmpty())
    {
        for (int r = 0; r < TECast<int>(m_ActiveRamp.Num()); ++r)
        {
            TimeGUI::PushID(1000 + r);
            if (TimeGUI::ColorButton("##RampSwatch", m_ActiveRamp[r], 0, TEVector2(24, 24)))
            {
                mode->m_PixelPaintColor = m_ActiveRamp[r];
            }
            if (r + 1 < TECast<int>(m_ActiveRamp.Num()))
                TimeGUI::SameLine();
            TimeGUI::PopID();
        }
        TimeGUI::Separator();
    }

    for (int i = 0; i < (int)mode->m_ColorHistory.Num() && i < 32; i++)
    {
        TimeGUI::PushID(i);
        const auto &col = mode->m_ColorHistory[i];
        if (TimeGUI::ColorButton("##HistSwatch", col, 0, TEVector2(22, 22)))
        {
            mode->m_PixelPaintColor = col;
        }
        if ((i + 1) % 6 != 0 && i + 1 < (int)mode->m_ColorHistory.Num())
            TimeGUI::SameLine();
        TimeGUI::PopID();
    }

    TimeGUI::EndChild();
}

void PixelPaintSubmode::ResizeCanvasGrid(SpriteMode *mode, int newW, int newH, int anchorIdx, bool canvasOnly)
{
    newW = Clamp(newW, 4, 512);
    newH = Clamp(newH, 4, 512);
    int oldW = Max(1, mode->m_PixelGridWidth);
    int oldH = Max(1, mode->m_PixelGridHeight);
    if (newW == oldW && newH == oldH)
        return;

    m_Selection.Clear();

    int ax = anchorIdx % 3; // 0:left, 1:center, 2:right
    int ay = anchorIdx / 3; // 0:top, 1:middle, 2:bottom
    int offX = (ax == 0) ? 0 : (ax == 1 ? (newW - oldW) / 2 : (newW - oldW));
    int offY = (ay == 0) ? 0 : (ay == 1 ? (newH - oldH) / 2 : (newH - oldH));

    for (auto &frame : mode->m_PixelFrames)
    {
        for (auto &layer : frame.Layers)
        {
            TEArray<TEVector4> resized;
            resized.Resize(newW * newH, TEVector4(0, 0, 0, 0));
            if (canvasOnly)
            {
                for (int y = 0; y < oldH; ++y)
                {
                    int dy = y + offY;
                    if (dy < 0 || dy >= newH)
                        continue;
                    for (int x = 0; x < oldW; ++x)
                    {
                        int dx = x + offX;
                        if (dx < 0 || dx >= newW)
                            continue;
                        resized[dy * newW + dx] = layer.Pixels[y * oldW + x];
                    }
                }
            }
            else
            {
                // Nearest-neighbor scale content
                for (int dy = 0; dy < newH; ++dy)
                {
                    int sy = Clamp(TECast<int>(dy * oldH / TECast<float>(newH)), 0, oldH - 1);
                    for (int dx = 0; dx < newW; ++dx)
                    {
                        int sx = Clamp(TECast<int>(dx * oldW / TECast<float>(newW)), 0, oldW - 1);
                        resized[dy * newW + dx] = layer.Pixels[sy * oldW + sx];
                    }
                }
            }
            layer.Pixels = resized;
        }
    }

    mode->m_PixelGridWidth = newW;
    mode->m_PixelGridHeight = newH;
    m_InlineCanvasW = newW;
    m_InlineCanvasH = newH;
    mode->SaveUndoState();
}

void PixelPaintSubmode::DrawResizeModal(SpriteMode *mode)
{
    TimeGUI::OpenPopup("Resize Canvas##Modal");
    if (TimeGUI::BeginPopupModal("Resize Canvas##Modal", &m_ShowResizeDialog, TimeGUIWindowFlags_AlwaysAutoResize))
    {
        TimeGUI::Text("Specify new sprite canvas dimensions (4..512):");
        TimeGUI::Separator();

        int prevW = m_NewResizeWidth;
        int prevH = m_NewResizeHeight;
        float aspect = (mode->m_PixelGridHeight > 0)
                           ? TECast<float>(mode->m_PixelGridWidth) / TECast<float>(mode->m_PixelGridHeight)
                           : 1.0f;

        TimeGUI::InputInt("Width", &m_NewResizeWidth);
        TimeGUI::InputInt("Height", &m_NewResizeHeight);

        if (m_MaintainAspectRatio)
        {
            if (m_NewResizeWidth != prevW && aspect > 0.001f)
                m_NewResizeHeight = TECast<int>(m_NewResizeWidth / aspect + 0.5f);
            else if (m_NewResizeHeight != prevH)
                m_NewResizeWidth = TECast<int>(m_NewResizeHeight * aspect + 0.5f);
        }

        m_NewResizeWidth = Clamp(m_NewResizeWidth, 4, 512);
        m_NewResizeHeight = Clamp(m_NewResizeHeight, 4, 512);

        TimeGUI::Spacing();
        TimeGUI::Checkbox("Maintain Aspect Ratio", &m_MaintainAspectRatio);
        TimeGUI::Checkbox("Resize Canvas Only (Crop/Expand)", &m_ResizeCanvasOnly);

        if (m_ResizeCanvasOnly)
        {
            TimeGUI::Text("Anchor Position:");
            const char *anchorLabels[9] = {"TL", "T", "TR", "L", "C", "R", "BL", "B", "BR"};
            for (int i = 0; i < 9; ++i)
            {
                if (SpriteGizmoHelper::DrawHighlightButton(anchorLabels[i], TEVector2(36, 26), m_AnchorGridIndex == i))
                    m_AnchorGridIndex = i;
                if ((i + 1) % 3 != 0)
                    TimeGUI::SameLine(0.0f, 4.0f);
            }
        }

        TimeGUI::Spacing();
        TimeGUI::Separator();

        if (EditorUtils::SuccessIconButton("Apply", SpriteIcons::Save, TEVector2(104, 28)))
        {
            ResizeCanvasGrid(mode, m_NewResizeWidth, m_NewResizeHeight, m_AnchorGridIndex, m_ResizeCanvasOnly);
            m_ShowResizeDialog = false;
        }
        TimeGUI::SameLine();
        if (TimeGUI::Button("Cancel", TEVector2(100, 28)))
        {
            m_ShowResizeDialog = false;
        }

        TimeGUI::EndPopup();
    }
}

void PixelPaintSubmode::DrawBrushPixel(TEArray<TEVector4> &pixels, int width, int height, int x, int y,
                                       const TEVector4 &col, int size)
{
    TEVector4 paintCol =
        (m_LockToPalette && !m_ActiveRamp.IsEmpty() && col.w > 0.001f)
            ? SpriteEditorUtils::QuantizeToPalette(col, m_ActiveRamp)
            : col;
    int half = size / 2;
    for (int dy = -half; dy < size - half; dy++)
    {
        for (int dx = -half; dx < size - half; dx++)
        {
            int px = x + dx;
            int py = y + dy;
            if (px >= 0 && px < width && py >= 0 && py < height)
                pixels[py * width + px] = paintCol;
        }
    }
}

void PixelPaintSubmode::DrawDitherPixel(TEArray<TEVector4> &pixels, int width, int height, int x, int y,
                                        const TEVector4 &col, int size)
{
    TEVector4 paintCol =
        (m_LockToPalette && !m_ActiveRamp.IsEmpty() && col.w > 0.001f)
            ? SpriteEditorUtils::QuantizeToPalette(col, m_ActiveRamp)
            : col;
    int half = size / 2;
    for (int dy = -half; dy < size - half; dy++)
    {
        for (int dx = -half; dx < size - half; dx++)
        {
            int px = x + dx;
            int py = y + dy;
            if (px >= 0 && px < width && py >= 0 && py < height)
            {
                bool pass = m_UseBayerDither ? (SpriteEditorUtils::SampleBayer4x4(px, py) < 0.5f)
                                             : (((px + py) % 2) == 0);
                if (pass)
                    pixels[py * width + px] = paintCol;
            }
        }
    }
}

void PixelPaintSubmode::DrawBresenhamLine(TEArray<TEVector4> &pixels, int width, int height, int x0, int y0, int x1,
                                          int y1, const TEVector4 &col, int size)
{
    int dx = Abs(x1 - x0);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -Abs(y1 - y0);
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true)
    {
        DrawBrushPixel(pixels, width, height, x0, y0, col, size);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void PixelPaintSubmode::DrawRectOutline(TEArray<TEVector4> &pixels, int width, int height, int x0, int y0, int x1,
                                        int y1, const TEVector4 &col, int size)
{
    int minX = Min(x0, x1);
    int maxX = Max(x0, x1);
    int minY = Min(y0, y1);
    int maxY = Max(y0, y1);
    DrawBresenhamLine(pixels, width, height, minX, minY, maxX, minY, col, size);
    DrawBresenhamLine(pixels, width, height, maxX, minY, maxX, maxY, col, size);
    DrawBresenhamLine(pixels, width, height, maxX, maxY, minX, maxY, col, size);
    DrawBresenhamLine(pixels, width, height, minX, maxY, minX, minY, col, size);
}

void PixelPaintSubmode::DrawMidpointCircle(TEArray<TEVector4> &pixels, int width, int height, int cx, int cy,
                                           int radius, const TEVector4 &col, int size)
{
    if (radius <= 0)
    {
        DrawBrushPixel(pixels, width, height, cx, cy, col, size);
        return;
    }

    int x = radius;
    int y = 0;
    int err = 1 - x;

    auto Plot8 = [&](int px, int py)
    {
        DrawBrushPixel(pixels, width, height, cx + px, cy + py, col, size);
        DrawBrushPixel(pixels, width, height, cx + py, cy + px, col, size);
        DrawBrushPixel(pixels, width, height, cx - py, cy + px, col, size);
        DrawBrushPixel(pixels, width, height, cx - px, cy + py, col, size);
        DrawBrushPixel(pixels, width, height, cx - px, cy - py, col, size);
        DrawBrushPixel(pixels, width, height, cx - py, cy - px, col, size);
        DrawBrushPixel(pixels, width, height, cx + py, cy - px, col, size);
        DrawBrushPixel(pixels, width, height, cx + px, cy - py, col, size);
    };

    while (x >= y)
    {
        Plot8(x, y);
        y++;
        if (err < 0)
        {
            err += 2 * y + 1;
        }
        else
        {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

void PixelPaintSubmode::ApplySelectionMaskBoolean(int gridW, int gridH, const TEArray<bool> &newMask, PixelBooleanOp op)
{
    if (newMask.Num() < gridW * gridH)
        return;

    TEArray<bool> combined;
    combined.Resize(gridW * gridH, false);

    if (op == PixelBooleanOp::Replace || !m_Selection.Active)
    {
        combined = newMask;
    }
    else
    {
        for (int y = 0; y < gridH; ++y)
        {
            for (int x = 0; x < gridW; ++x)
            {
                bool cur = false;
                int lx = x - m_Selection.OriginX;
                int ly = y - m_Selection.OriginY;
                if (lx >= 0 && lx < m_Selection.Width && ly >= 0 && ly < m_Selection.Height)
                    cur = m_Selection.Mask[ly * m_Selection.Width + lx];
                bool nw = newMask[y * gridW + x];

                if (op == PixelBooleanOp::Add)
                    combined[y * gridW + x] = (cur || nw);
                else if (op == PixelBooleanOp::Subtract)
                    combined[y * gridW + x] = (cur && !nw);
                else if (op == PixelBooleanOp::Intersect)
                    combined[y * gridW + x] = (cur && nw);
            }
        }
    }

    int minX = gridW, minY = gridH, maxX = -1, maxY = -1;
    for (int y = 0; y < gridH; ++y)
    {
        for (int x = 0; x < gridW; ++x)
        {
            if (combined[y * gridW + x])
            {
                minX = Min(minX, x);
                minY = Min(minY, y);
                maxX = Max(maxX, x);
                maxY = Max(maxY, y);
            }
        }
    }

    if (maxX < minX || maxY < minY)
    {
        m_Selection.Clear();
        return;
    }

    m_Selection.Clear();
    m_Selection.Active = true;
    m_Selection.OriginX = minX;
    m_Selection.OriginY = minY;
    m_Selection.Width = maxX - minX + 1;
    m_Selection.Height = maxY - minY + 1;
    m_Selection.Mask.Resize(m_Selection.Width * m_Selection.Height, false);
    for (int y = 0; y < m_Selection.Height; ++y)
        for (int x = 0; x < m_Selection.Width; ++x)
            m_Selection.Mask[y * m_Selection.Width + x] = combined[(minY + y) * gridW + (minX + x)];
}

void PixelPaintSubmode::SelectRectMarquee(int x0, int y0, int x1, int y1, int gridW, int gridH)
{
    int minX = Clamp(Min(x0, x1), 0, gridW - 1);
    int maxX = Clamp(Max(x0, x1), 0, gridW - 1);
    int minY = Clamp(Min(y0, y1), 0, gridH - 1);
    int maxY = Clamp(Max(y0, y1), 0, gridH - 1);

    TEArray<bool> mask;
    mask.Resize(gridW * gridH, false);
    for (int y = minY; y <= maxY; ++y)
        for (int x = minX; x <= maxX; ++x)
            mask[y * gridW + x] = true;

    ApplySelectionMaskBoolean(gridW, gridH, mask, m_SelectionBoolOp);
}

void PixelPaintSubmode::SelectMagicWand(const TEArray<TEVector4> &pixels, int gridW, int gridH, int sx, int sy,
                                        float tolerance)
{
    if (sx < 0 || sx >= gridW || sy < 0 || sy >= gridH || pixels.Num() < gridW * gridH)
        return;

    TEVector4 target = pixels[sy * gridW + sx];
    TEArray<bool> visited;
    visited.Resize(gridW * gridH, false);
    TEArray<bool> mask;
    mask.Resize(gridW * gridH, false);

    TEArray<TEPair<int, int>> q;
    q.Add({sx, sy});
    visited[sy * gridW + sx] = true;
    size_t head = 0;

    while (head < q.Num())
    {
        auto pt = q[head++];
        int cx = pt.Key;
        int cy = pt.Value;
        const auto &c = pixels[cy * gridW + cx];
        float diff = Max(Max(Abs(c.x - target.x), Abs(c.y - target.y)),
                         Max(Abs(c.z - target.z), Abs(c.w - target.w)));
        if (diff <= tolerance + 0.005f)
        {
            mask[cy * gridW + cx] = true;
            const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int d = 0; d < 4; ++d)
            {
                int nx = cx + dirs[d][0];
                int ny = cy + dirs[d][1];
                if (nx >= 0 && nx < gridW && ny >= 0 && ny < gridH && !visited[ny * gridW + nx])
                {
                    visited[ny * gridW + nx] = true;
                    q.Add({nx, ny});
                }
            }
        }
    }

    ApplySelectionMaskBoolean(gridW, gridH, mask, m_SelectionBoolOp);
}

void PixelPaintSubmode::LiftSelectionToFloating(PixelLayer &layer, int gridW, int gridH)
{
    if (!m_Selection.Active || m_Selection.HasFloating)
        return;

    m_Selection.Pixels.Resize(m_Selection.Width * m_Selection.Height, TEVector4(0, 0, 0, 0));
    for (int sy = 0; sy < m_Selection.Height; ++sy)
    {
        for (int sx = 0; sx < m_Selection.Width; ++sx)
        {
            int idx = sy * m_Selection.Width + sx;
            if (!m_Selection.Mask[idx])
                continue;
            int gx = m_Selection.OriginX + sx;
            int gy = m_Selection.OriginY + sy;
            if (gx >= 0 && gx < gridW && gy >= 0 && gy < gridH)
            {
                m_Selection.Pixels[idx] = layer.Pixels[gy * gridW + gx];
                layer.Pixels[gy * gridW + gx] = TEVector4(0, 0, 0, 0);
            }
        }
    }
    m_Selection.HasFloating = true;
}

bool PixelPaintSubmode::SampleTransformedSelection(float canvasX, float canvasY, TEVector4 &outColor) const
{
    if (!m_Selection.Active || !m_Selection.HasFloating || m_Selection.Width <= 0 || m_Selection.Height <= 0)
        return false;

    float cx = m_Selection.OriginX + m_Selection.Width * 0.5f + m_Selection.OffsetX;
    float cy = m_Selection.OriginY + m_Selection.Height * 0.5f + m_Selection.OffsetY;
    float dx = canvasX - cx;
    float dy = canvasY - cy;

    // Inverse rotate
    float rad = -m_Selection.RotationDeg * (3.14159265f / 180.0f);
    float cs = Cos(rad);
    float sn = Sin(rad);
    float rx = dx * cs - dy * sn;
    float ry = dx * sn + dy * cs;

    // Inverse scale
    float sx = (Abs(m_Selection.Scale.x) > 0.01f) ? rx / m_Selection.Scale.x : rx;
    float sy = (Abs(m_Selection.Scale.y) > 0.01f) ? ry / m_Selection.Scale.y : ry;

    int lx = TECast<int>(Floor(sx + m_Selection.Width * 0.5f));
    int ly = TECast<int>(Floor(sy + m_Selection.Height * 0.5f));
    if (lx < 0 || lx >= m_Selection.Width || ly < 0 || ly >= m_Selection.Height)
        return false;

    int idx = ly * m_Selection.Width + lx;
    if (!m_Selection.Mask[idx])
        return false;

    outColor = m_Selection.Pixels[idx];
    return true;
}

void PixelPaintSubmode::CommitFloatingSelection(PixelLayer &layer, int gridW, int gridH, PixelBooleanOp stampOp)
{
    if (!m_Selection.Active)
        return;

    if (m_Selection.HasFloating)
    {
        for (int y = 0; y < gridH; ++y)
        {
            for (int x = 0; x < gridW; ++x)
            {
                TEVector4 src;
                bool inside = SampleTransformedSelection(TECast<float>(x) + 0.5f, TECast<float>(y) + 0.5f, src);
                TEVector4 &dst = layer.Pixels[y * gridW + x];

                if (stampOp == PixelBooleanOp::Replace)
                {
                    if (inside)
                        dst = src;
                }
                else if (stampOp == PixelBooleanOp::Add)
                {
                    if (inside && src.w > 0.001f)
                        dst = src;
                }
                else if (stampOp == PixelBooleanOp::Subtract)
                {
                    if (inside && src.w > 0.001f)
                        dst = TEVector4(0, 0, 0, 0);
                }
                else if (stampOp == PixelBooleanOp::Intersect)
                {
                    if (!inside || src.w <= 0.001f)
                        dst = TEVector4(0, 0, 0, 0);
                }
            }
        }
    }
    m_Selection.Clear();
}

void PixelPaintSubmode::CancelOrClearSelection(PixelLayer &layer, int gridW, int gridH, bool restorePixels)
{
    if (!m_Selection.Active)
        return;

    if (restorePixels && m_Selection.HasFloating)
    {
        for (int sy = 0; sy < m_Selection.Height; ++sy)
        {
            for (int sx = 0; sx < m_Selection.Width; ++sx)
            {
                int idx = sy * m_Selection.Width + sx;
                if (!m_Selection.Mask[idx])
                    continue;
                int gx = m_Selection.OriginX + sx;
                int gy = m_Selection.OriginY + sy;
                if (gx >= 0 && gx < gridW && gy >= 0 && gy < gridH)
                    layer.Pixels[gy * gridW + gx] = m_Selection.Pixels[idx];
            }
        }
    }
    else if (!restorePixels && !m_Selection.HasFloating)
    {
        for (int sy = 0; sy < m_Selection.Height; ++sy)
        {
            for (int sx = 0; sx < m_Selection.Width; ++sx)
            {
                if (!m_Selection.Mask[sy * m_Selection.Width + sx])
                    continue;
                int gx = m_Selection.OriginX + sx;
                int gy = m_Selection.OriginY + sy;
                if (gx >= 0 && gx < gridW && gy >= 0 && gy < gridH)
                    layer.Pixels[gy * gridW + gx] = TEVector4(0, 0, 0, 0);
            }
        }
    }
    m_Selection.Clear();
}

void PixelPaintSubmode::GetSelectionBoundsScreen(const TEVector2 &origin, float cellDim, TEVector2 &outMin,
                                                 TEVector2 &outMax) const
{
    float x0 = (m_Selection.OriginX + m_Selection.OffsetX);
    float y0 = (m_Selection.OriginY + m_Selection.OffsetY);
    float w = m_Selection.Width * m_Selection.Scale.x;
    float h = m_Selection.Height * m_Selection.Scale.y;
    float cx = m_Selection.OriginX + m_Selection.Width * 0.5f + m_Selection.OffsetX;
    float cy = m_Selection.OriginY + m_Selection.Height * 0.5f + m_Selection.OffsetY;
    x0 = cx - w * 0.5f;
    y0 = cy - h * 0.5f;
    outMin = TEVector2(origin.x + x0 * cellDim, origin.y + y0 * cellDim);
    outMax = TEVector2(origin.x + (x0 + w) * cellDim, origin.y + (y0 + h) * cellDim);
}

void PixelPaintSubmode::FloodFill(TEArray<TEVector4> &pixels, int width, int height, int startX, int startY,
                                  const TEVector4 &targetCol, const TEVector4 &fillCol)
{
    if (startX < 0 || startX >= width || startY < 0 || startY >= height)
        return;
    if (Abs(targetCol.x - fillCol.x) < 0.001f && Abs(targetCol.y - fillCol.y) < 0.001f &&
        Abs(targetCol.z - fillCol.z) < 0.001f && Abs(targetCol.w - fillCol.w) < 0.001f)
        return;

    TEArray<TEPair<int, int>> q;
    q.Add({startX, startY});
    size_t head = 0;

    while (head < q.Num())
    {
        auto pt = q[head++];
        int cx = pt.Key;
        int cy = pt.Value;
        if (cx < 0 || cx >= width || cy < 0 || cy >= height)
            continue;

        auto &c = pixels[cy * width + cx];
        if (Abs(c.x - targetCol.x) < 0.01f && Abs(c.y - targetCol.y) < 0.01f &&
            Abs(c.z - targetCol.z) < 0.01f && Abs(c.w - targetCol.w) < 0.01f)
        {
            c = fillCol;
            q.Add({cx + 1, cy});
            q.Add({cx - 1, cy});
            q.Add({cx, cy + 1});
            q.Add({cx, cy - 1});
        }
    }
}

void PixelPaintSubmode::ReplaceColor(TEArray<TEVector4> &pixels, int width, int height, const TEVector4 &targetCol,
                                     const TEVector4 &fillCol)
{
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            auto &c = pixels[y * width + x];
            if (Abs(c.x - targetCol.x) < 0.01f && Abs(c.y - targetCol.y) < 0.01f &&
                Abs(c.z - targetCol.z) < 0.01f && Abs(c.w - targetCol.w) < 0.01f)
                c = fillCol;
        }
    }
}

TEArray<TEVector4> PixelPaintSubmode::GetCompositeFramePixels(SpriteMode *mode, int frameIndex)
{
    TEArray<TEVector4> out;
    if (!mode || frameIndex < 0 || frameIndex >= mode->m_PixelFrames.Num())
        return out;

    int w = Max(1, mode->m_PixelGridWidth);
    int h = Max(1, mode->m_PixelGridHeight);
    out.Resize(w * h, TEVector4(0, 0, 0, 0));

    const auto &frame = mode->m_PixelFrames[frameIndex];
    for (const auto &layer : frame.Layers)
    {
        if (!layer.Visible || layer.Pixels.Num() < w * h)
            continue;
        for (int i = 0; i < w * h; ++i)
        {
            out[i] = SpriteEditorUtils::BlendPixel(out[i], layer.Pixels[i], layer.Opacity,
                                                   TECast<int32>(layer.BlendMode));
        }
    }
    return out;
}
