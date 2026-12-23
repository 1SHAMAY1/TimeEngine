#include "VectorEditorSubmode.hpp"
#include "../SpriteEditorLayer.hpp"
#include "../SpriteMode.hpp"
#include "MathUtils.hpp"
#include "TimeGUI.hpp"

void VectorEditorSubmode::EnsureDefaultGroup(VectorFrame &frame)
{
    if (frame.Groups.IsEmpty())
    {
        VectorGroup g;
        g.Name = "Layer 1";
        frame.Groups.Add(g);
    }
}

void VectorEditorSubmode::OnEnter(SpriteMode *mode)
{
    if (mode && mode->m_VectorFrames.IsEmpty())
    {
        VectorFrame frame;
        EnsureDefaultGroup(frame);
        mode->m_VectorFrames.Add(frame);
        mode->m_ActiveVectorFrameIndex = 0;
    }
    else if (mode && mode->m_ActiveVectorFrameIndex >= 0 &&
             mode->m_ActiveVectorFrameIndex < mode->m_VectorFrames.Num())
    {
        EnsureDefaultGroup(mode->m_VectorFrames[mode->m_ActiveVectorFrameIndex]);
    }
}

void VectorEditorSubmode::OnUpdate(float dt, SpriteMode *mode)
{
    if (!mode || mode->m_VectorFrames.IsEmpty())
        return;

    if (m_IsPlayingPreview && m_PreviewFPS > 0)
    {
        m_AnimationTimer += dt;
        float frameDuration = 1.0f / (float)m_PreviewFPS;
        if (m_AnimationTimer >= frameDuration)
        {
            m_AnimationTimer -= frameDuration;
            m_PreviewFrameIndex = (m_PreviewFrameIndex + 1) % mode->m_VectorFrames.Num();
        }
    }
}

void VectorEditorSubmode::OnExit(SpriteMode *mode)
{
    m_IsInteracting = false;
    m_IsDraggingShape = false;
    m_DraggingBezierHandle = false;
    m_DraggingHandlePart = AnchorHandlePart::None;
    m_BezierCurrentAnchors.Clear();
    m_ArcStage = 0;
}

bool VectorEditorSubmode::OnShortcut(const TEString &shortcutId, SpriteMode *mode)
{
    if (!mode)
        return false;

    if (shortcutId == "Vector_Select")
    {
        mode->m_ActiveVectorTool = VectorShapeType::Selection;
        return true;
    }
    if (shortcutId == "Vector_Pen")
    {
        mode->m_ActiveVectorTool = VectorShapeType::Pen;
        return true;
    }
    if (shortcutId == "Vector_Rect")
    {
        mode->m_ActiveVectorTool = VectorShapeType::Rectangle;
        return true;
    }
    if (shortcutId == "Vector_Circle")
    {
        mode->m_ActiveVectorTool = VectorShapeType::Circle;
        return true;
    }
    if (shortcutId == "Vector_Triangle")
    {
        mode->m_ActiveVectorTool = VectorShapeType::Triangle;
        return true;
    }
    if (shortcutId == "Vector_NodeEdit")
    {
        mode->m_ActiveVectorTool = VectorShapeType::NodeEdit;
        return true;
    }
    if (shortcutId == "Vector_AddVertex")
    {
        mode->m_ActiveVectorTool = VectorShapeType::AddVertex;
        return true;
    }
    if (shortcutId == "Vector_Arc")
    {
        mode->m_ActiveVectorTool = VectorShapeType::CurveArc;
        m_ArcStage = 0;
        return true;
    }
    if (shortcutId == "Vector_Polygon")
    {
        mode->m_ActiveVectorTool = VectorShapeType::Polygon;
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
    if (shortcutId == "Sprite_Cancel")
    {
        m_IsInteracting = false;
        m_IsDraggingShape = false;
        m_BezierCurrentAnchors.Clear();
        m_ArcStage = 0;
        return true;
    }
    if (shortcutId == "Sprite_Commit" && m_BezierCurrentAnchors.Num() >= 2)
    {
        if (mode->m_ActiveVectorFrameIndex >= 0 && mode->m_ActiveVectorFrameIndex < mode->m_VectorFrames.Num())
        {
            auto &frame = mode->m_VectorFrames[mode->m_ActiveVectorFrameIndex];
            VectorElement elem;
            elem.Type = VectorShapeType::Pen;
            elem.Name = "Bezier Path";
            elem.GroupIndex = Max(0, mode->m_SelectedGroupIdx);
            elem.Anchors = m_BezierCurrentAnchors;
            elem.Closed = m_DefaultClosePath;
            elem.FillColor = mode->m_ActiveFillColor;
            if (!mode->m_ActiveFillEnabled)
                elem.FillColor.w = 0.0f;
            elem.StrokeColor = mode->m_ActiveStrokeColor;
            elem.StrokeThickness = mode->m_ActiveStrokeThickness;
            elem.BooleanOp = mode->m_DefaultBooleanOp;
            elem.Subtract = (elem.BooleanOp == VectorBooleanOp::Subtract);
            frame.Elements.Add(elem);
            mode->m_SelectedElementIdx = frame.Elements.Num() - 1;
            mode->SaveUndoState();
        }
        m_BezierCurrentAnchors.Clear();
        return true;
    }
    if (shortcutId == "Sprite_Delete" && mode->m_SelectedElementIdx >= 0 &&
        mode->m_ActiveVectorFrameIndex >= 0 && mode->m_ActiveVectorFrameIndex < mode->m_VectorFrames.Num())
    {
        auto &elements = mode->m_VectorFrames[mode->m_ActiveVectorFrameIndex].Elements;
        if (mode->m_SelectedElementIdx < elements.Num())
        {
            auto &sel = elements[mode->m_SelectedElementIdx];
            if (mode->m_ActiveVectorTool == VectorShapeType::NodeEdit && m_ActiveAnchorIdx >= 0 &&
                sel.Anchors.Num() > 2 && m_ActiveAnchorIdx < sel.Anchors.Num())
            {
                sel.Anchors.RemoveAt(m_ActiveAnchorIdx);
                m_ActiveAnchorIdx = -1;
            }
            else
            {
                elements.RemoveAt(mode->m_SelectedElementIdx);
                if (mode->m_SelectedElementIdx >= elements.Num())
                    mode->m_SelectedElementIdx = elements.Num() - 1;
                m_ActiveAnchorIdx = -1;
            }
            mode->SaveUndoState();
            return true;
        }
    }
    return false;
}

void VectorEditorSubmode::OnTimeGUIRender(SpriteEditorLayer *layer, SpriteMode *mode)
{
    if (!mode)
        return;

    if (mode->m_VectorFrames.IsEmpty())
    {
        VectorFrame frame;
        EnsureDefaultGroup(frame);
        mode->m_VectorFrames.Add(frame);
        mode->m_ActiveVectorFrameIndex = 0;
    }
    EnsureDefaultGroup(mode->m_VectorFrames[Clamp(mode->m_ActiveVectorFrameIndex, 0,
                                                    TECast<int>(mode->m_VectorFrames.Num()) - 1)]);

    if (TimeGUI::BeginTable("##VectorStudioLayout", 4, TimeGUITableFlags_Resizable | TimeGUITableFlags_BordersInnerV))
    {
        TimeGUI::TableSetupColumn("Tools", TimeGUITableColumnFlags_WidthFixed, 256.0f);
        TimeGUI::TableSetupColumn("Frames", TimeGUITableColumnFlags_WidthFixed, 134.0f);
        TimeGUI::TableSetupColumn("Canvas", TimeGUITableColumnFlags_WidthStretch, 0.6f);
        TimeGUI::TableSetupColumn("Properties", TimeGUITableColumnFlags_WidthFixed, 278.0f);

        TimeGUI::TableNextColumn();
        DrawToolSidebar(mode);

        TimeGUI::TableNextColumn();
        DrawAnimationFrameStrip(mode);

        TimeGUI::TableNextColumn();
        DrawVectorCanvas(mode);

        TimeGUI::TableNextColumn();
        DrawPropertiesSidebar(mode);

        TimeGUI::EndTable();
    }
}

void VectorEditorSubmode::DrawToolSidebar(SpriteMode *mode)
{
    TimeGUI::BeginChild("##VecTools", TEVector2(0, 0), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "VECTOR TOOLS");
    TimeGUI::Separator();

    float availW = TimeGUI::GetContentRegionAvail().x;
    float gap = 6.0f;
    float btnW = Max(60.0f, (availW - gap) * 0.5f);

    auto ToolBtn = [&](const TEString &label, VectorShapeType type, const char *iconKey, const char *tooltip)
    {
        bool active = (mode->m_ActiveVectorTool == type);
        if (SpriteGizmoHelper::DrawHighlightButton(label, TEVector2(btnW, 30.0f), active, iconKey))
        {
            mode->m_ActiveVectorTool = type;
            m_BezierCurrentAnchors.Clear();
            m_ArcStage = 0;
            m_DraggingBezierHandle = false;
            m_DraggingHandlePart = AnchorHandlePart::None;
        }
        if (tooltip && TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip(tooltip);
    };

    ToolBtn("Select", VectorShapeType::Selection, SpriteIcons::Select,
            "Select [Q]: Select, move [W], rotate [E], or scale [R] vector shapes.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Node Edit", VectorShapeType::NodeEdit, SpriteIcons::NodeEdit,
            "Node Edit [N]: Drag individual vertices and cubic Bezier tangent handles.");

    ToolBtn("Add Vtx", VectorShapeType::AddVertex, SpriteIcons::AddVertex,
            "Add Vertex [K]: Click any edge to insert a new editable vertex on that line.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Bezier", VectorShapeType::Pen, SpriteIcons::BezierPen,
            "Bezier Pen: Click for corner, drag for smooth tangent, Enter or RMB to finish.");

    ToolBtn("Arc", VectorShapeType::CurveArc, SpriteIcons::CurveArc,
            "Arc / Curve [U]: 3-point quadratic curve with live draggable midpoint.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Polygon", VectorShapeType::Polygon, SpriteIcons::Polygon,
            "Polygon [Y]: Drag to draw a regular N-sided polygon (adjust Sides below).");

    ToolBtn("Rect", VectorShapeType::Rectangle, SpriteIcons::Rect,
            "Rectangle: Drag to draw a rectangle (supports corner rounding and rotation).");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("Circle", VectorShapeType::Circle, SpriteIcons::Circle,
            "Circle: Drag to draw a circle from center to radius.");

    ToolBtn("Triangle", VectorShapeType::Triangle, SpriteIcons::Triangle,
            "Triangle: Drag to draw an isosceles triangle.");
    TimeGUI::SameLine(0.0f, gap);
    ToolBtn("SemiCir", VectorShapeType::Semicircle, SpriteIcons::Circle,
            "Semicircle: Drag to draw a rotatable semicircle.");

    // Gizmo Mode Bar (reuses EditorUtils icons)
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "GIZMOS (W / E / R)");
    SpriteGizmoHelper::DrawGizmoModeBar(m_GizmoState, availW, "##vecgz_");

    // Precision Guides & Symmetry
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "GUIDES & SYMMETRY");
    TimeGUI::Checkbox("Show Grid", &m_ShowGrid);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Snap Grid", &m_SnapToGrid);

    const int subOpts[5] = {4, 8, 16, 32, 64};
    float sGap = 3.0f;
    float sW = Max(26.0f, (availW - sGap * 4.0f) / 5.0f);
    for (int i = 0; i < 5; ++i)
    {
        if (SpriteGizmoHelper::DrawHighlightButton(TEString::FromInt(subOpts[i]), TEVector2(sW, 22.0f),
                                                   m_GridSubdivisions == subOpts[i]))
            m_GridSubdivisions = subOpts[i];
        if (i < 4)
            TimeGUI::SameLine(0.0f, sGap);
    }

    TimeGUI::Checkbox("Mirror X", &m_MirrorX);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Mirror Y", &m_MirrorY);

    // Tool-specific options
    if (mode->m_ActiveVectorTool == VectorShapeType::Polygon)
    {
        TimeGUI::Text("Polygon Sides");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("##PolySides", &m_DefaultPolygonSides, 3, 24);
    }
    if (mode->m_ActiveVectorTool == VectorShapeType::Pen)
    {
        TimeGUI::Checkbox("Closed Path", &m_DefaultClosePath);
    }

    // Style & Stroke (FIXED: Enable Fill checkbox + visible Alpha slider!)
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(1.0f, 0.8f, 0.4f, 1.0f), "STYLE & STROKE");

    if (TimeGUI::Checkbox("Enable Fill", &mode->m_ActiveFillEnabled))
    {
        if (mode->m_ActiveFillEnabled && mode->m_ActiveFillColor.w < 0.05f)
            mode->m_ActiveFillColor.w = 1.0f;
    }

    TimeGUI::Text("Fill Color");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::ColorEdit4("##Fill", (float *)&mode->m_ActiveFillColor, TimeGUIColorEditFlags_AlphaBar);

    TimeGUI::Text("Fill Alpha");
    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::SliderFloat("##FillAlpha", &mode->m_ActiveFillColor.w, 0.0f, 1.0f, "%.2f"))
        mode->m_ActiveFillEnabled = (mode->m_ActiveFillColor.w > 0.01f);

    TimeGUI::Text("Stroke Color");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::ColorEdit4("##Stroke", (float *)&mode->m_ActiveStrokeColor, TimeGUIColorEditFlags_AlphaBar);

    TimeGUI::Text("Thickness");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::DragFloat("##Thick", &mode->m_ActiveStrokeThickness, 0.1f, 0.0f, 32.0f, "%.1f px");

    // Default Boolean Mode
    TimeGUI::Text("Boolean Mode");
    float bGap = 4.0f;
    float bW = Max(26.0f, (availW - bGap * 4.0f) / 5.0f);
    auto BoolBtn = [&](const char *id, const char *iconKey, VectorBooleanOp op)
    {
        if (SpriteGizmoHelper::DrawHighlightButton(id, TEVector2(bW, 24.0f), mode->m_DefaultBooleanOp == op, iconKey))
        {
            mode->m_DefaultBooleanOp = op;
            mode->m_DefaultSubtract = (op == VectorBooleanOp::Subtract);
        }
    };
    BoolBtn("##vb_n", SpriteIcons::Rect, VectorBooleanOp::None);
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##vb_u", SpriteIcons::BoolUnion, VectorBooleanOp::Union);
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##vb_s", SpriteIcons::BoolSubtract, VectorBooleanOp::Subtract);
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##vb_i", SpriteIcons::BoolIntersect, VectorBooleanOp::Intersect);
    TimeGUI::SameLine(0.0f, bGap);
    BoolBtn("##vb_x", SpriteIcons::BoolExclude, VectorBooleanOp::Exclude);

    // Onion Skin
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::Checkbox("Onion Skin", &m_EnableOnionSkin);
    if (m_EnableOnionSkin)
    {
        TimeGUI::Indent(8.0f);
        TimeGUI::Text("Past");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("##VecOPast", &m_OnionPastFrames, 0, 5);
        TimeGUI::Text("Future");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("##VecOFut", &m_OnionFutureFrames, 0, 5);
        TimeGUI::Text("Ghost Alpha");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderFloat("##VecOAlpha", &m_OnionOpacity, 0.05f, 0.80f, "%.2f");
        TimeGUI::Unindent(8.0f);
    }

    // Vector -> Pixel Boolean Stamp Bridge
    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(0.4f, 0.9f, 0.6f, 1.0f), "VECTOR -> PIXEL");
    const char *stampModes[] = {"Replace", "Add (Union)", "Subtract", "Intersect"};
    int stampIdx = TECast<int>(m_StampBoolOp);
    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::Combo("##VecStampBool", &stampIdx, stampModes, 4))
        m_StampBoolOp = TECast<PixelBooleanOp>(stampIdx);

    if (EditorUtils::ButtonWithIcon("Stamp to Pixel", SpriteIcons::Import, TEVector4(0.14f, 0.42f, 0.28f, 1.0f),
                                    TEVector2(-1, 28.0f)))
    {
        StampFrameToPixelLayer(mode);
    }
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip(
            "CPU-rasterize the current Vector frame onto the active Pixel Paint layer using the Boolean mode above.");

    TimeGUI::EndChild();
}

void VectorEditorSubmode::DrawAnimationFrameStrip(SpriteMode *mode)
{
    TimeGUI::BeginChild("##VecFrameStripPane", TEVector2(0, 0), true);
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "FRAMES");
    TimeGUI::Separator();

    if (EditorUtils::ButtonWithIcon("Add Frame", SpriteIcons::Add, TEVector4(0, 0, 0, 0), TEVector2(-1, 28)))
    {
        VectorFrame newFrame;
        EnsureDefaultGroup(newFrame);
        mode->m_VectorFrames.Add(newFrame);
        mode->m_ActiveVectorFrameIndex = mode->m_VectorFrames.Num() - 1;
        mode->SaveUndoState();
    }

    if (TimeGUI::Button("Duplicate", TEVector2(-1, 24)))
    {
        if (mode->m_ActiveVectorFrameIndex >= 0 && mode->m_ActiveVectorFrameIndex < mode->m_VectorFrames.Num())
        {
            VectorFrame copy = mode->m_VectorFrames[mode->m_ActiveVectorFrameIndex];
            mode->m_VectorFrames.Insert(mode->m_ActiveVectorFrameIndex + 1, copy);
            mode->m_ActiveVectorFrameIndex++;
            mode->SaveUndoState();
        }
    }

    TimeGUI::Separator();

    for (int i = 0; i < mode->m_VectorFrames.Num(); i++)
    {
        TimeGUI::PushID(i);
        bool isCurrent = (mode->m_ActiveVectorFrameIndex == i);

        TEString label = "Frame " + TEString::FromInt(i + 1);
        if (SpriteGizmoHelper::DrawHighlightButton(label, TEVector2(-32, 36), isCurrent))
        {
            mode->m_ActiveVectorFrameIndex = i;
            mode->m_SelectedElementIdx = -1;
            m_ActiveAnchorIdx = -1;
        }

        TimeGUI::SameLine(0.0f, 4.0f);
        if (EditorUtils::DangerIconButton("##DelVF", SpriteIcons::Delete, TEVector2(26, 36)))
        {
            if (mode->m_VectorFrames.Num() > 1)
            {
                mode->m_VectorFrames.RemoveAt(i);
                if (mode->m_ActiveVectorFrameIndex >= mode->m_VectorFrames.Num())
                    mode->m_ActiveVectorFrameIndex = mode->m_VectorFrames.Num() - 1;
                mode->m_SelectedElementIdx = -1;
                m_ActiveAnchorIdx = -1;
                mode->SaveUndoState();
                TimeGUI::PopID();
                break;
            }
        }

        TimeGUI::PopID();
    }

    TimeGUI::EndChild();
}

TEVector2 VectorEditorSubmode::SnapPoint(const TEVector2 &normPos) const
{
    if (!m_SnapToGrid || m_GridSubdivisions <= 0)
        return normPos;
    float step = 1.0f / TECast<float>(m_GridSubdivisions);
    return TEVector2(Floor(normPos.x / step + 0.5f) * step, Floor(normPos.y / step + 0.5f) * step);
}

void VectorEditorSubmode::EnsureElementAnchors(VectorElement &elem)
{
    if (!elem.Anchors.IsEmpty())
        return;

    auto AddAnchor = [&](const TEVector2 &p)
    {
        VectorAnchor a;
        a.Position = p;
        elem.Anchors.Add(a);
    };

    if (elem.Type == VectorShapeType::Rectangle && elem.Points.Num() >= 2)
    {
        float x0 = Min(elem.Points[0].x, elem.Points[1].x);
        float y0 = Min(elem.Points[0].y, elem.Points[1].y);
        float x1 = Max(elem.Points[0].x, elem.Points[1].x);
        float y1 = Max(elem.Points[0].y, elem.Points[1].y);
        AddAnchor(TEVector2(x0, y0));
        AddAnchor(TEVector2(x1, y0));
        AddAnchor(TEVector2(x1, y1));
        AddAnchor(TEVector2(x0, y1));
        elem.Closed = true;
    }
    else if (elem.Type == VectorShapeType::Triangle && elem.Points.Num() >= 3)
    {
        AddAnchor(elem.Points[0]);
        AddAnchor(elem.Points[1]);
        AddAnchor(elem.Points[2]);
        elem.Closed = true;
    }
    else if (elem.Type == VectorShapeType::Polygon && !elem.Points.IsEmpty())
    {
        int sides = Clamp(elem.PolygonSides, 3, 24);
        TEVector2 c = elem.Points[0];
        float r = Max(0.005f, elem.Radius);
        const float pi = 3.14159265f;
        for (int i = 0; i < sides; ++i)
        {
            float a = -pi * 0.5f + (2.0f * pi * TECast<float>(i)) / TECast<float>(sides) +
                      elem.RotationDeg * (pi / 180.0f);
            AddAnchor(TEVector2(c.x + Cos(a) * r, c.y + Sin(a) * r));
        }
        elem.Closed = true;
    }
    else if (elem.Type == VectorShapeType::CurveArc && elem.Points.Num() >= 3)
    {
        // Convert quadratic (p0, p1, p2) to exact cubic anchors
        TEVector2 p0 = elem.Points[0];
        TEVector2 pc = elem.Points[1];
        TEVector2 p2 = elem.Points[2];
        VectorAnchor a0;
        a0.Position = p0;
        a0.HandleOut = TEVector2((2.0f / 3.0f) * (pc.x - p0.x), (2.0f / 3.0f) * (pc.y - p0.y));
        VectorAnchor a1;
        a1.Position = p2;
        a1.HandleIn = TEVector2((2.0f / 3.0f) * (pc.x - p2.x), (2.0f / 3.0f) * (pc.y - p2.y));
        elem.Anchors.Add(a0);
        elem.Anchors.Add(a1);
        elem.Closed = false;
    }
    else if ((elem.Type == VectorShapeType::Circle || elem.Type == VectorShapeType::Semicircle) &&
             !elem.Points.IsEmpty())
    {
        TEVector2 c = elem.Points[0];
        float r = Max(0.005f, elem.Radius);
        const int segs = (elem.Type == VectorShapeType::Circle) ? 8 : 6;
        const float pi = 3.14159265f;
        for (int i = 0; i < segs; ++i)
        {
            float a = (elem.Type == VectorShapeType::Circle)
                          ? (2.0f * pi * i / segs)
                          : (pi + pi * i / (segs - 1));
            AddAnchor(TEVector2(c.x + Cos(a) * r, c.y + Sin(a) * r));
        }
        elem.Closed = true;
    }
    else if (!elem.Points.IsEmpty())
    {
        for (const auto &pt : elem.Points)
            AddAnchor(pt);
    }
}

void VectorEditorSubmode::ComputeElementBounds(const VectorElement &elem, TEVector2 &outMin, TEVector2 &outMax)
{
    outMin = TEVector2(1e9f, 1e9f);
    outMax = TEVector2(-1e9f, -1e9f);

    if (!elem.Anchors.IsEmpty())
    {
        for (const auto &a : elem.Anchors)
        {
            outMin.x = Min(outMin.x, a.Position.x);
            outMin.y = Min(outMin.y, a.Position.y);
            outMax.x = Max(outMax.x, a.Position.x);
            outMax.y = Max(outMax.y, a.Position.y);
        }
    }
    else if ((elem.Type == VectorShapeType::Circle || elem.Type == VectorShapeType::Semicircle ||
              elem.Type == VectorShapeType::Polygon) &&
             !elem.Points.IsEmpty())
    {
        outMin = TEVector2(elem.Points[0].x - elem.Radius, elem.Points[0].y - elem.Radius);
        outMax = TEVector2(elem.Points[0].x + elem.Radius, elem.Points[0].y + elem.Radius);
    }
    else
    {
        for (const auto &p : elem.Points)
        {
            outMin.x = Min(outMin.x, p.x);
            outMin.y = Min(outMin.y, p.y);
            outMax.x = Max(outMax.x, p.x);
            outMax.y = Max(outMax.y, p.y);
        }
    }

    if (outMin.x > outMax.x)
    {
        outMin = TEVector2(0.0f, 0.0f);
        outMax = TEVector2(0.0f, 0.0f);
    }
}

bool VectorEditorSubmode::HitTestElement(const VectorElement &elem, const TEVector2 &normPos, float tolerance)
{
    TEVector2 bMin, bMax;
    ComputeElementBounds(elem, bMin, bMax);
    if (normPos.x >= bMin.x - tolerance && normPos.x <= bMax.x + tolerance &&
        normPos.y >= bMin.y - tolerance && normPos.y <= bMax.y + tolerance)
    {
        return true;
    }
    int segIdx = -1;
    float t = 0.0f;
    TEVector2 hit;
    return FindClosestEdgePoint(elem, normPos, tolerance, segIdx, t, hit);
}

bool VectorEditorSubmode::FindClosestEdgePoint(const VectorElement &elem, const TEVector2 &normPos, float maxDist,
                                               int &outSegIndex, float &outT, TEVector2 &outPos)
{
    outSegIndex = -1;
    float bestDist = maxDist;

    VectorElement temp = elem;
    EnsureElementAnchors(temp);
    int n = temp.Anchors.Num();
    if (n < 2)
        return false;

    int segCount = temp.Closed ? n : (n - 1);
    for (int i = 0; i < segCount; ++i)
    {
        TEVector2 a = temp.Anchors[i].Position;
        TEVector2 b = temp.Anchors[(i + 1) % n].Position;
        float t = 0.0f;
        float d = SpriteGizmoHelper::PointToSegmentDist(normPos, a, b, &t);
        if (d < bestDist)
        {
            bestDist = d;
            outSegIndex = i;
            outT = t;
            outPos = TEVector2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
        }
    }
    return outSegIndex >= 0;
}

void VectorEditorSubmode::InsertVertexOnEdge(VectorElement &elem, int segIndex, const TEVector2 &pos)
{
    EnsureElementAnchors(elem);
    if (segIndex < 0 || segIndex >= elem.Anchors.Num())
        return;

    VectorAnchor newAnchor;
    newAnchor.Position = pos;
    elem.Anchors.Insert(segIndex + 1, newAnchor);
}

void VectorEditorSubmode::TransformElement(VectorElement &elem, const TEVector2 &deltaNorm, float deltaAngleDeg,
                                           const TEVector2 &scaleFactor, const TEVector2 &pivotNorm)
{
    float rad = deltaAngleDeg * (3.14159265f / 180.0f);
    float c = Cos(rad);
    float s = Sin(rad);

    auto XformPt = [&](TEVector2 &p)
    {
        float dx = (p.x - pivotNorm.x) * scaleFactor.x;
        float dy = (p.y - pivotNorm.y) * scaleFactor.y;
        float rx = dx * c - dy * s;
        float ry = dx * s + dy * c;
        p.x = pivotNorm.x + rx + deltaNorm.x;
        p.y = pivotNorm.y + ry + deltaNorm.y;
    };

    if (!elem.Anchors.IsEmpty())
    {
        for (auto &a : elem.Anchors)
        {
            XformPt(a.Position);
            float hx = a.HandleIn.x * scaleFactor.x;
            float hy = a.HandleIn.y * scaleFactor.y;
            a.HandleIn = TEVector2(hx * c - hy * s, hx * s + hy * c);

            float ox = a.HandleOut.x * scaleFactor.x;
            float oy = a.HandleOut.y * scaleFactor.y;
            a.HandleOut = TEVector2(ox * c - oy * s, ox * s + oy * c);
        }
    }
    else if (elem.Type == VectorShapeType::Rectangle)
    {
        // Keep Points[0..1] unrotated for Rectangles so RotationDeg is never double-applied!
        for (auto &p : elem.Points)
        {
            p.x = pivotNorm.x + (p.x - pivotNorm.x) * scaleFactor.x + deltaNorm.x;
            p.y = pivotNorm.y + (p.y - pivotNorm.y) * scaleFactor.y + deltaNorm.y;
        }
    }
    else
    {
        for (auto &p : elem.Points)
            XformPt(p);

        if (elem.Type == VectorShapeType::Circle || elem.Type == VectorShapeType::Semicircle ||
            elem.Type == VectorShapeType::Polygon)
        {
            elem.Radius = Max(0.005f, elem.Radius * ((Abs(scaleFactor.x) + Abs(scaleFactor.y)) * 0.5f));
        }
    }

    elem.RotationDeg += deltaAngleDeg;
}

void VectorEditorSubmode::DrawVectorCanvas(SpriteMode *mode)
{
    TimeGUI::BeginChild("##VectorCanvasViewport", TEVector2(0, 0), true);
    TEVector2 canvasPos = TimeGUI::GetCursorScreenPos();
    TEVector2 canvasSize = TimeGUI::GetContentRegionAvail();
    if (canvasSize.x <= 4.0f || canvasSize.y <= 4.0f)
    {
        TimeGUI::EndChild();
        return;
    }

    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(canvasPos, TEVector2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y), true);
    dl.AddRectFilled(canvasPos, TEVector2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
                     TIMEGUI_COL32(20, 20, 25, 255));

    // Checkerboard Background
    float checkSize = 16.0f;
    for (float y = 0; y < canvasSize.y; y += checkSize)
    {
        for (float x = 0; x < canvasSize.x; x += checkSize)
        {
            int ix = (int)(x / checkSize);
            int iy = (int)(y / checkSize);
            unsigned int col = ((ix + iy) % 2 == 0) ? TIMEGUI_COL32(28, 28, 34, 255) : TIMEGUI_COL32(36, 36, 44, 255);
            dl.AddRectFilled(TEVector2(canvasPos.x + x, canvasPos.y + y),
                             TEVector2(canvasPos.x + Min(x + checkSize, canvasSize.x),
                                       canvasPos.y + Min(y + checkSize, canvasSize.y)),
                             col);
        }
    }

    // Clamp zoom to [1.0, 10.0] and keep artboard centered; pan only allowed within bounds when zoomed in
    if (mode->m_CanvasZoom != mode->m_CanvasZoom || mode->m_CanvasZoom > 1e30f || mode->m_CanvasZoom < -1e30f)
        mode->m_CanvasZoom = 1.0f;
    mode->m_CanvasZoom = Clamp(mode->m_CanvasZoom, 1.0f, 10.0f);
    if (mode->m_CanvasPan.x != mode->m_CanvasPan.x || mode->m_CanvasPan.x > 1e30f || mode->m_CanvasPan.x < -1e30f)
        mode->m_CanvasPan.x = 0.0f;
    if (mode->m_CanvasPan.y != mode->m_CanvasPan.y || mode->m_CanvasPan.y > 1e30f || mode->m_CanvasPan.y < -1e30f)
        mode->m_CanvasPan.y = 0.0f;

    float maxPanX = Max(0.0f, canvasSize.x * (mode->m_CanvasZoom - 1.0f) * 0.5f / mode->m_CanvasZoom);
    float maxPanY = Max(0.0f, canvasSize.y * (mode->m_CanvasZoom - 1.0f) * 0.5f / mode->m_CanvasZoom);
    mode->m_CanvasPan.x = Clamp(mode->m_CanvasPan.x, -maxPanX, maxPanX);
    mode->m_CanvasPan.y = Clamp(mode->m_CanvasPan.y, -maxPanY, maxPanY);

    TEVector2 artOrigin(canvasPos.x + (canvasSize.x - canvasSize.x * mode->m_CanvasZoom) * 0.5f,
                        canvasPos.y + (canvasSize.y - canvasSize.y * mode->m_CanvasZoom) * 0.5f);

    auto NormToScreen = [&](const TEVector2 &n) -> TEVector2
    {
        return TEVector2(artOrigin.x + (n.x * canvasSize.x + mode->m_CanvasPan.x) * mode->m_CanvasZoom,
                         artOrigin.y + (n.y * canvasSize.y + mode->m_CanvasPan.y) * mode->m_CanvasZoom);
    };

    // Subtle Grid Guide
    if (m_ShowGrid && m_GridSubdivisions > 0)
    {
        for (int i = 0; i <= m_GridSubdivisions; ++i)
        {
            float t = TECast<float>(i) / TECast<float>(m_GridSubdivisions);
            TEVector2 vx0 = NormToScreen(TEVector2(t, 0.0f));
            TEVector2 vx1 = NormToScreen(TEVector2(t, 1.0f));
            TEVector2 vy0 = NormToScreen(TEVector2(0.0f, t));
            TEVector2 vy1 = NormToScreen(TEVector2(1.0f, t));
            unsigned int gCol = (i == 0 || i == m_GridSubdivisions) ? TIMEGUI_COL32(80, 120, 160, 140)
                                                                    : TIMEGUI_COL32(90, 95, 110, 48);
            dl.AddLine(vx0, vx1, gCol, 1.0f);
            dl.AddLine(vy0, vy1, gCol, 1.0f);
        }
    }

    // Mirror X/Y Symmetry Axes
    if (m_MirrorX)
        dl.AddLine(NormToScreen(TEVector2(0.5f, 0.0f)), NormToScreen(TEVector2(0.5f, 1.0f)),
                   TIMEGUI_COL32(56, 189, 248, 170), 1.5f);
    if (m_MirrorY)
        dl.AddLine(NormToScreen(TEVector2(0.0f, 0.5f)), NormToScreen(TEVector2(1.0f, 0.5f)),
                   TIMEGUI_COL32(244, 114, 182, 170), 1.5f);

    // Default 9-Slice Guides (for UI chrome, buttons, panels)
    if (m_ShowNineSliceGuides)
    {
        const float gridW = TECast<float>(Max(1, mode->m_PixelGridWidth));
        const float gridH = TECast<float>(Max(1, mode->m_PixelGridHeight));
        const SpriteNineSliceMargins clamped =
            SpriteEditorUtils::ClampNineSlice(m_NineSliceMargins, mode->m_PixelGridWidth, mode->m_PixelGridHeight);
        const unsigned int sliceCol = TIMEGUI_COL32(250, 204, 21, 165);
        if (clamped.Left > 0)
        {
            float nx = TECast<float>(clamped.Left) / gridW;
            dl.AddLine(NormToScreen(TEVector2(nx, 0.0f)), NormToScreen(TEVector2(nx, 1.0f)), sliceCol, 1.25f);
        }
        if (clamped.Right > 0)
        {
            float nx = 1.0f - TECast<float>(clamped.Right) / gridW;
            dl.AddLine(NormToScreen(TEVector2(nx, 0.0f)), NormToScreen(TEVector2(nx, 1.0f)), sliceCol, 1.25f);
        }
        if (clamped.Top > 0)
        {
            float ny = TECast<float>(clamped.Top) / gridH;
            dl.AddLine(NormToScreen(TEVector2(0.0f, ny)), NormToScreen(TEVector2(1.0f, ny)), sliceCol, 1.25f);
        }
        if (clamped.Bottom > 0)
        {
            float ny = 1.0f - TECast<float>(clamped.Bottom) / gridH;
            dl.AddLine(NormToScreen(TEVector2(0.0f, ny)), NormToScreen(TEVector2(1.0f, ny)), sliceCol, 1.25f);
        }
    }

    // Onion Skinning
    if (m_EnableOnionSkin && mode->m_VectorFrames.Num() > 1)
    {
        int curF = mode->m_ActiveVectorFrameIndex;
        int totalF = mode->m_VectorFrames.Num();
        for (int p = 1; p <= m_OnionPastFrames; ++p)
        {
            if (curF - p >= 0)
                mode->RenderVectorShapes(dl, artOrigin, canvasSize, mode->m_CanvasZoom, mode->m_CanvasPan, -1, -1,
                                         curF - p);
        }
        for (int f = 1; f <= m_OnionFutureFrames; ++f)
        {
            if (curF + f < totalF)
                mode->RenderVectorShapes(dl, artOrigin, canvasSize, mode->m_CanvasZoom, mode->m_CanvasPan, -1, -1,
                                         curF + f);
        }
    }

    // Active Frame Shapes
    mode->RenderVectorShapes(dl, artOrigin, canvasSize, mode->m_CanvasZoom, mode->m_CanvasPan, -1,
                             mode->m_SelectedElementIdx, mode->m_ActiveVectorFrameIndex);

    bool hovered = TimeGUI::IsWindowHovered();
    TEVector2 mousePos = TimeGUI::GetMousePos();
    TEVector2 rawNorm = TEVector2(
        (mousePos.x - artOrigin.x - mode->m_CanvasPan.x * mode->m_CanvasZoom) / (canvasSize.x * mode->m_CanvasZoom),
        (mousePos.y - artOrigin.y - mode->m_CanvasPan.y * mode->m_CanvasZoom) / (canvasSize.y * mode->m_CanvasZoom));
    TEVector2 normPos = SnapPoint(rawNorm);

    VectorFrame *frame =
        (mode->m_ActiveVectorFrameIndex >= 0 && mode->m_ActiveVectorFrameIndex < mode->m_VectorFrames.Num())
            ? &mode->m_VectorFrames[mode->m_ActiveVectorFrameIndex]
            : nullptr;
    TEArray<VectorElement> *elements = frame ? &frame->Elements : nullptr;

    auto GetActiveFill = [&]() -> TEVector4
    {
        TEVector4 c = mode->m_ActiveFillColor;
        if (!mode->m_ActiveFillEnabled)
            c.w = 0.0f;
        return c;
    };

    auto AddWithSymmetry = [&](const VectorElement &baseElem)
    {
        if (!elements)
            return;
        elements->Add(baseElem);
        mode->m_SelectedElementIdx = elements->Num() - 1;

        if (m_MirrorX)
        {
            VectorElement mx = baseElem;
            for (auto &p : mx.Points)
                p.x = 1.0f - p.x;
            for (auto &a : mx.Anchors)
            {
                a.Position.x = 1.0f - a.Position.x;
                a.HandleIn.x = -a.HandleIn.x;
                a.HandleOut.x = -a.HandleOut.x;
            }
            mx.Name = baseElem.Name + " (MX)";
            elements->Add(mx);
        }
        if (m_MirrorY)
        {
            VectorElement my = baseElem;
            for (auto &p : my.Points)
                p.y = 1.0f - p.y;
            for (auto &a : my.Anchors)
            {
                a.Position.y = 1.0f - a.Position.y;
                a.HandleIn.y = -a.HandleIn.y;
                a.HandleOut.y = -a.HandleOut.y;
            }
            my.Name = baseElem.Name + " (MY)";
            elements->Add(my);
        }
    };

    // Pan & Zoom (min 1.0x centered & locked; MMB-only pan clamped within bounds when zoomed in)
    if (hovered)
    {
        float wheel = TimeGUI::GetIO().MouseWheel;
        if (wheel != 0.0f)
            mode->m_CanvasZoom = Clamp(mode->m_CanvasZoom + wheel * 0.1f, 1.0f, 10.0f);
        float zMaxPanX = Max(0.0f, canvasSize.x * (mode->m_CanvasZoom - 1.0f) * 0.5f / mode->m_CanvasZoom);
        float zMaxPanY = Max(0.0f, canvasSize.y * (mode->m_CanvasZoom - 1.0f) * 0.5f / mode->m_CanvasZoom);
        if (TimeGUI::IsMouseDragging(TimeGUIMouseButton_Middle) && (zMaxPanX > 0.0f || zMaxPanY > 0.0f))
        {
            mode->m_CanvasPan.x += TimeGUI::GetIO().MouseDelta.x / mode->m_CanvasZoom;
            mode->m_CanvasPan.y += TimeGUI::GetIO().MouseDelta.y / mode->m_CanvasZoom;
        }
        mode->m_CanvasPan.x = Clamp(mode->m_CanvasPan.x, -zMaxPanX, zMaxPanX);
        mode->m_CanvasPan.y = Clamp(mode->m_CanvasPan.y, -zMaxPanY, zMaxPanY);
    }

    // Selected Shape Dotted Bounding Box, Node/Handle Overlays & EditorUtils Gizmo
    bool gizmoConsumed = false;
    m_HoveredEdgeSeg = -1;

    if (elements && mode->m_SelectedElementIdx >= 0 && mode->m_SelectedElementIdx < elements->Num())
    {
        VectorElement &sel = (*elements)[mode->m_SelectedElementIdx];
        TEVector2 bMin, bMax;
        ComputeElementBounds(sel, bMin, bMax);
        TEVector2 sMin = NormToScreen(bMin);
        TEVector2 sMax = NormToScreen(bMax);
        if (sel.Anchors.IsEmpty() && sel.Type == VectorShapeType::Rectangle && Abs(sel.RotationDeg) > 0.01f)
        {
            TEVector2 cScreen((sMin.x + sMax.x) * 0.5f, (sMin.y + sMax.y) * 0.5f);
            float rad = sel.RotationDeg * (3.14159265f / 180.0f);
            float cs = Cos(rad);
            float sn = Sin(rad);
            auto Rot = [&](const TEVector2 &p) -> TEVector2
            {
                float dx = p.x - cScreen.x;
                float dy = p.y - cScreen.y;
                return TEVector2(cScreen.x + dx * cs - dy * sn, cScreen.y + dx * sn + dy * cs);
            };
            TEVector2 q[4] = {Rot(TEVector2(sMin.x, sMin.y)), Rot(TEVector2(sMax.x, sMin.y)),
                              Rot(TEVector2(sMax.x, sMax.y)), Rot(TEVector2(sMin.x, sMax.y))};
            const uint32 boxCol = TIMEGUI_COL32(56, 189, 248, 255);
            for (int e = 0; e < 4; ++e)
                EditorUtils::DrawDottedLine(dl, q[e], q[(e + 1) % 4], boxCol, 1.5f, 5.0f, 4.0f);
        }
        else
        {
            SpriteGizmoHelper::DrawSelectionBox(dl, sMin, sMax);
        }

        TEVector2 pivotNorm((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
        if (mode->m_ActiveVectorTool == VectorShapeType::NodeEdit && m_ActiveAnchorIdx >= 0 &&
            m_ActiveAnchorIdx < sel.Anchors.Num())
        {
            pivotNorm = sel.Anchors[m_ActiveAnchorIdx].Position;
        }
        TEVector2 pivotScreen = NormToScreen(pivotNorm);

        // Node Edit & Add Vertex Visual Overlays
        if (mode->m_ActiveVectorTool == VectorShapeType::NodeEdit ||
            mode->m_ActiveVectorTool == VectorShapeType::AddVertex)
        {
            EnsureElementAnchors(sel);

            // Edge insert preview dot
            if (hovered && (mode->m_ActiveVectorTool == VectorShapeType::AddVertex || TimeGUI::GetIO().KeyCtrl))
            {
                int seg = -1;
                float t = 0.0f;
                TEVector2 edgePt;
                if (FindClosestEdgePoint(sel, rawNorm, 0.045f, seg, t, edgePt))
                {
                    m_HoveredEdgeSeg = seg;
                    m_HoveredEdgeT = t;
                    m_HoveredEdgePos = SnapPoint(edgePt);
                    TEVector2 ep = NormToScreen(m_HoveredEdgePos);
                    dl.AddCircleFilled(ep, 6.0f, TIMEGUI_COL32(56, 189, 248, 255));
                    dl.AddCircle(ep, 9.0f, TIMEGUI_COL32(255, 255, 255, 220), 0, 1.5f);
                }
            }

            // Draw all anchors + Bézier handles
            for (int a = 0; a < sel.Anchors.Num(); ++a)
            {
                const auto &anc = sel.Anchors[a];
                TEVector2 ap = NormToScreen(anc.Position);
                TEVector2 hIn = NormToScreen(TEVector2(anc.Position.x + anc.HandleIn.x, anc.Position.y + anc.HandleIn.y));
                TEVector2 hOut =
                    NormToScreen(TEVector2(anc.Position.x + anc.HandleOut.x, anc.Position.y + anc.HandleOut.y));

                if (Abs(anc.HandleIn.x) > 1e-4f || Abs(anc.HandleIn.y) > 1e-4f)
                {
                    dl.AddLine(ap, hIn, TIMEGUI_COL32(56, 189, 248, 200), 1.2f);
                    dl.AddCircleFilled(hIn, 4.0f, TIMEGUI_COL32(56, 189, 248, 255));
                }
                if (Abs(anc.HandleOut.x) > 1e-4f || Abs(anc.HandleOut.y) > 1e-4f)
                {
                    dl.AddLine(ap, hOut, TIMEGUI_COL32(56, 189, 248, 200), 1.2f);
                    dl.AddCircleFilled(hOut, 4.0f, TIMEGUI_COL32(56, 189, 248, 255));
                }

                bool isAct = (a == m_ActiveAnchorIdx);
                dl.AddRectFilled(TEVector2(ap.x - 4.5f, ap.y - 4.5f), TEVector2(ap.x + 4.5f, ap.y + 4.5f),
                                 isAct ? TIMEGUI_COL32(56, 189, 248, 255) : TIMEGUI_COL32(255, 255, 255, 255), 1.0f);
                dl.AddRect(TEVector2(ap.x - 4.5f, ap.y - 4.5f), TEVector2(ap.x + 4.5f, ap.y + 4.5f),
                           TIMEGUI_COL32(15, 23, 42, 255), 1.0f, 0, 1.5f);
            }
        }

        // EditorUtils Transform Gizmo (only when not clicking a vertex handle directly)
        if (!m_DraggingBezierHandle && m_DraggingHandlePart == AnchorHandlePart::None && !sel.Locked &&
            mode->m_ActiveVectorTool == VectorShapeType::Selection)
        {
            TEVector2 deltaScreen;
            float deltaAngle = 0.0f;
            TEVector2 scaleFactor(1.0f, 1.0f);
            bool wasDragging = m_GizmoState.IsDragging;
            gizmoConsumed = SpriteGizmoHelper::DrawAndHandleGizmo(
                dl, m_GizmoState, pivotScreen, mousePos, hovered && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left),
                TimeGUI::IsMouseDown(TimeGUIMouseButton_Left), TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left),
                TimeGUI::GetIO().KeyShift, deltaScreen, deltaAngle, scaleFactor);
            if (gizmoConsumed)
            {
                TEVector2 deltaNorm(deltaScreen.x / (canvasSize.x * mode->m_CanvasZoom),
                                    deltaScreen.y / (canvasSize.y * mode->m_CanvasZoom));
                TransformElement(sel, deltaNorm, deltaAngle, scaleFactor, pivotNorm);
                if (wasDragging && !m_GizmoState.IsDragging)
                    mode->SaveUndoState();
            }
        }
    }

    // Tool Interaction
    if (hovered && !gizmoConsumed && elements)
    {
        if (mode->m_ActiveVectorTool == VectorShapeType::Rectangle ||
            mode->m_ActiveVectorTool == VectorShapeType::Circle ||
            mode->m_ActiveVectorTool == VectorShapeType::Triangle ||
            mode->m_ActiveVectorTool == VectorShapeType::Semicircle ||
            mode->m_ActiveVectorTool == VectorShapeType::Polygon)
        {
            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                m_IsInteracting = true;
                m_StartNormPos = normPos;
            }
        }
        else if (mode->m_ActiveVectorTool == VectorShapeType::CurveArc)
        {
            if (m_ArcStage == 0 && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                m_ArcStart = normPos;
                m_ArcEnd = normPos;
                m_IsInteracting = true;
            }
            else if (m_ArcStage == 1 && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                VectorElement e;
                e.Type = VectorShapeType::CurveArc;
                e.Name = "Arc";
                e.GroupIndex = Max(0, mode->m_SelectedGroupIdx);
                e.Points.Add(m_ArcStart);
                e.Points.Add(normPos);
                e.Points.Add(m_ArcEnd);
                e.FillColor = TEVector4(0, 0, 0, 0);
                e.StrokeColor = mode->m_ActiveStrokeColor;
                e.StrokeThickness = mode->m_ActiveStrokeThickness;
                e.BooleanOp = mode->m_DefaultBooleanOp;
                e.Subtract = (e.BooleanOp == VectorBooleanOp::Subtract);
                AddWithSymmetry(e);
                m_ArcStage = 0;
                mode->SaveUndoState();
            }
        }
        else if (mode->m_ActiveVectorTool == VectorShapeType::Pen)
        {
            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                VectorAnchor anc;
                anc.Position = normPos;
                m_BezierCurrentAnchors.Add(anc);
                m_DraggingBezierHandle = true;
            }
            if (m_DraggingBezierHandle && TimeGUI::IsMouseDown(TimeGUIMouseButton_Left) &&
                !m_BezierCurrentAnchors.IsEmpty())
            {
                auto &last = m_BezierCurrentAnchors[m_BezierCurrentAnchors.Num() - 1];
                TEVector2 diff(rawNorm.x - last.Position.x, rawNorm.y - last.Position.y);
                if (Hypot(diff.x, diff.y) > 0.008f)
                {
                    last.HandleOut = diff;
                    last.HandleIn = TEVector2(-diff.x, -diff.y);
                    last.Smooth = true;
                }
            }
            if (TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left))
                m_DraggingBezierHandle = false;

            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Right))
            {
                if (m_BezierCurrentAnchors.Num() >= 2)
                {
                    VectorElement elem;
                    elem.Type = VectorShapeType::Pen;
                    elem.Name = "Bezier Path";
                    elem.GroupIndex = Max(0, mode->m_SelectedGroupIdx);
                    elem.Anchors = m_BezierCurrentAnchors;
                    elem.Closed = m_DefaultClosePath;
                    elem.FillColor = GetActiveFill();
                    elem.StrokeColor = mode->m_ActiveStrokeColor;
                    elem.StrokeThickness = mode->m_ActiveStrokeThickness;
                    elem.BooleanOp = mode->m_DefaultBooleanOp;
                    elem.Subtract = (elem.BooleanOp == VectorBooleanOp::Subtract);
                    AddWithSymmetry(elem);
                    mode->SaveUndoState();
                }
                m_BezierCurrentAnchors.Clear();
            }
        }
        else if (mode->m_ActiveVectorTool == VectorShapeType::AddVertex)
        {
            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                if (mode->m_SelectedElementIdx >= 0 && mode->m_SelectedElementIdx < elements->Num() &&
                    m_HoveredEdgeSeg >= 0)
                {
                    auto &sel = (*elements)[mode->m_SelectedElementIdx];
                    InsertVertexOnEdge(sel, m_HoveredEdgeSeg, m_HoveredEdgePos);
                    m_ActiveAnchorIdx = m_HoveredEdgeSeg + 1;
                    mode->SaveUndoState();
                }
                else
                {
                    // Pick a shape under cursor first
                    for (int i = elements->Num() - 1; i >= 0; --i)
                    {
                        if (HitTestElement((*elements)[i], rawNorm, 0.03f))
                        {
                            mode->m_SelectedElementIdx = i;
                            break;
                        }
                    }
                }
            }
        }
        else if (mode->m_ActiveVectorTool == VectorShapeType::NodeEdit)
        {
            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                bool hitNode = false;
                if (mode->m_SelectedElementIdx >= 0 && mode->m_SelectedElementIdx < elements->Num())
                {
                    auto &sel = (*elements)[mode->m_SelectedElementIdx];
                    EnsureElementAnchors(sel);

                    // Ctrl+Click edge inserts a vertex immediately!
                    if (TimeGUI::GetIO().KeyCtrl && m_HoveredEdgeSeg >= 0)
                    {
                        InsertVertexOnEdge(sel, m_HoveredEdgeSeg, m_HoveredEdgePos);
                        m_ActiveAnchorIdx = m_HoveredEdgeSeg + 1;
                        m_DraggingHandlePart = AnchorHandlePart::Position;
                        mode->SaveUndoState();
                        hitNode = true;
                    }

                    // Test handles first, then anchor positions
                    if (!hitNode)
                    {
                        for (int a = 0; a < sel.Anchors.Num(); ++a)
                        {
                            const auto &anc = sel.Anchors[a];
                            TEVector2 ap = NormToScreen(anc.Position);
                            TEVector2 hIn = NormToScreen(
                                TEVector2(anc.Position.x + anc.HandleIn.x, anc.Position.y + anc.HandleIn.y));
                            TEVector2 hOut = NormToScreen(
                                TEVector2(anc.Position.x + anc.HandleOut.x, anc.Position.y + anc.HandleOut.y));

                            if ((Abs(anc.HandleIn.x) > 1e-4f || Abs(anc.HandleIn.y) > 1e-4f) &&
                                Hypot(mousePos.x - hIn.x, mousePos.y - hIn.y) <= 9.0f)
                            {
                                m_ActiveAnchorIdx = a;
                                m_DraggingHandlePart = AnchorHandlePart::HandleIn;
                                hitNode = true;
                                break;
                            }
                            if ((Abs(anc.HandleOut.x) > 1e-4f || Abs(anc.HandleOut.y) > 1e-4f) &&
                                Hypot(mousePos.x - hOut.x, mousePos.y - hOut.y) <= 9.0f)
                            {
                                m_ActiveAnchorIdx = a;
                                m_DraggingHandlePart = AnchorHandlePart::HandleOut;
                                hitNode = true;
                                break;
                            }
                            if (Hypot(mousePos.x - ap.x, mousePos.y - ap.y) <= 10.0f)
                            {
                                m_ActiveAnchorIdx = a;
                                m_DraggingHandlePart = AnchorHandlePart::Position;
                                hitNode = true;
                                break;
                            }
                        }
                    }
                }
                if (!hitNode)
                {
                    mode->m_SelectedElementIdx = -1;
                    m_ActiveAnchorIdx = -1;
                    for (int i = elements->Num() - 1; i >= 0; --i)
                    {
                        if (HitTestElement((*elements)[i], rawNorm, 0.03f))
                        {
                            mode->m_SelectedElementIdx = i;
                            break;
                        }
                    }
                }
            }

            if (m_DraggingHandlePart != AnchorHandlePart::None && mode->m_SelectedElementIdx >= 0 &&
                mode->m_SelectedElementIdx < elements->Num())
            {
                auto &sel = (*elements)[mode->m_SelectedElementIdx];
                if (m_ActiveAnchorIdx >= 0 && m_ActiveAnchorIdx < sel.Anchors.Num())
                {
                    auto &anc = sel.Anchors[m_ActiveAnchorIdx];
                    if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
                    {
                        if (m_DraggingHandlePart == AnchorHandlePart::Position)
                            anc.Position = normPos;
                        else if (m_DraggingHandlePart == AnchorHandlePart::HandleIn)
                        {
                            anc.HandleIn = TEVector2(rawNorm.x - anc.Position.x, rawNorm.y - anc.Position.y);
                            if (anc.Smooth)
                                anc.HandleOut = TEVector2(-anc.HandleIn.x, -anc.HandleIn.y);
                        }
                        else if (m_DraggingHandlePart == AnchorHandlePart::HandleOut)
                        {
                            anc.HandleOut = TEVector2(rawNorm.x - anc.Position.x, rawNorm.y - anc.Position.y);
                            if (anc.Smooth)
                                anc.HandleIn = TEVector2(-anc.HandleOut.x, -anc.HandleOut.y);
                        }
                    }
                    else
                    {
                        m_DraggingHandlePart = AnchorHandlePart::None;
                        mode->SaveUndoState();
                    }
                }
            }
        }
        else if (mode->m_ActiveVectorTool == VectorShapeType::Selection)
        {
            if (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
            {
                int found = -1;
                for (int i = elements->Num() - 1; i >= 0; --i)
                {
                    if (!(*elements)[i].Visible || (*elements)[i].Locked)
                        continue;
                    if (HitTestElement((*elements)[i], rawNorm, 0.025f))
                    {
                        found = i;
                        break;
                    }
                }
                mode->m_SelectedElementIdx = found;
                if (found >= 0)
                {
                    m_IsDraggingShape = true;
                    m_LastDragNormPos = rawNorm;
                    // Sync active colors with selected shape so editing feels instant
                    mode->m_ActiveFillColor = (*elements)[found].FillColor;
                    mode->m_ActiveFillEnabled = ((*elements)[found].FillColor.w > 0.01f);
                    mode->m_ActiveStrokeColor = (*elements)[found].StrokeColor;
                    mode->m_ActiveStrokeThickness = (*elements)[found].StrokeThickness;
                }
            }
            if (m_IsDraggingShape && mode->m_SelectedElementIdx >= 0 &&
                mode->m_SelectedElementIdx < elements->Num())
            {
                if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
                {
                    TEVector2 delta(rawNorm.x - m_LastDragNormPos.x, rawNorm.y - m_LastDragNormPos.y);
                    TEVector2 bMin, bMax;
                    ComputeElementBounds((*elements)[mode->m_SelectedElementIdx], bMin, bMax);
                    TransformElement((*elements)[mode->m_SelectedElementIdx], delta, 0.0f, TEVector2(1.0f, 1.0f),
                                     TEVector2((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f));
                    m_LastDragNormPos = rawNorm;
                }
                else
                {
                    m_IsDraggingShape = false;
                    mode->SaveUndoState();
                }
            }
        }
    }

    // Right-click finishes active Bezier path (Enter/Escape/Delete go through ShortcutManager -> OnShortcut)

    // Live Drag Previews for Shape & Arc Tools
    if (m_IsInteracting)
    {
        if (mode->m_ActiveVectorTool == VectorShapeType::CurveArc)
        {
            m_ArcEnd = normPos;
            dl.AddLine(NormToScreen(m_ArcStart), NormToScreen(m_ArcEnd), TIMEGUI_COL32(56, 189, 248, 255), 2.0f);
            if (TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left))
            {
                m_IsInteracting = false;
                m_ArcStage = 1;
                m_ArcControl = TEVector2((m_ArcStart.x + m_ArcEnd.x) * 0.5f, (m_ArcStart.y + m_ArcEnd.y) * 0.5f);
            }
        }
        else
        {
            TEVector4 fVec = GetActiveFill();
            unsigned int fillCol = TimeGUI::ColorConvertFloat4ToU32(fVec);
            unsigned int strokeCol = TimeGUI::ColorConvertFloat4ToU32(mode->m_ActiveStrokeColor);
            float sw = mode->m_ActiveStrokeThickness * mode->m_CanvasZoom;

            if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
            {
                auto DrawShapePreview = [&](const TEVector2 &sn, const TEVector2 &en, float alphaMul)
                {
                    TEVector4 fv = fVec;
                    TEVector4 sv = mode->m_ActiveStrokeColor;
                    fv.w *= alphaMul;
                    sv.w *= alphaMul;
                    unsigned int fc = TimeGUI::ColorConvertFloat4ToU32(fv);
                    unsigned int sc = TimeGUI::ColorConvertFloat4ToU32(sv);
                    TEVector2 p1 = NormToScreen(sn);
                    TEVector2 p2 = NormToScreen(en);
                    if (mode->m_ActiveVectorTool == VectorShapeType::Rectangle)
                    {
                        if (fv.w > 0.01f)
                            dl.AddRectFilled(TEVector2(Min(p1.x, p2.x), Min(p1.y, p2.y)),
                                             TEVector2(Max(p1.x, p2.x), Max(p1.y, p2.y)), fc);
                        if (sw > 0.0f)
                            dl.AddRect(TEVector2(Min(p1.x, p2.x), Min(p1.y, p2.y)),
                                       TEVector2(Max(p1.x, p2.x), Max(p1.y, p2.y)), sc, 0.0f, 0, sw);
                    }
                    else if (mode->m_ActiveVectorTool == VectorShapeType::Circle ||
                             mode->m_ActiveVectorTool == VectorShapeType::Semicircle)
                    {
                        float r = Hypot(en.x - sn.x, en.y - sn.y) * canvasSize.x * mode->m_CanvasZoom;
                        if (fv.w > 0.01f)
                            dl.AddCircleFilled(p1, r, fc);
                        if (sw > 0.0f)
                            dl.AddCircle(p1, r, sc, 0, sw);
                    }
                    else if (mode->m_ActiveVectorTool == VectorShapeType::Triangle)
                    {
                        TEVector2 t1 = NormToScreen(TEVector2((sn.x + en.x) * 0.5f, sn.y));
                        TEVector2 t2 = NormToScreen(TEVector2(sn.x, en.y));
                        TEVector2 t3 = p2;
                        if (fv.w > 0.01f)
                            dl.AddTriangleFilled(t1, t2, t3, fc);
                        TEVector2 tri[4] = {t1, t2, t3, t1};
                        dl.AddPolyline(tri, 4, sc, 0, sw);
                    }
                    else if (mode->m_ActiveVectorTool == VectorShapeType::Polygon)
                    {
                        float r = Hypot(en.x - sn.x, en.y - sn.y);
                        int sides = Clamp(m_DefaultPolygonSides, 3, 24);
                        TEArray<TEVector2> pts;
                        const float pi = 3.14159265f;
                        for (int i = 0; i < sides; ++i)
                        {
                            float a = -pi * 0.5f + 2.0f * pi * i / sides;
                            pts.Add(NormToScreen(TEVector2(sn.x + Cos(a) * r, sn.y + Sin(a) * r)));
                        }
                        if (fv.w > 0.01f && pts.Num() >= 3)
                            dl.AddConvexPolyFilled(pts.GetData(), pts.Num(), fc);
                        if (sw > 0.0f && pts.Num() >= 2)
                            dl.AddPolyline(pts.GetData(), pts.Num(), sc, 1, sw);
                    }
                };

                DrawShapePreview(m_StartNormPos, normPos, 1.0f);
                if (m_MirrorX)
                    DrawShapePreview(TEVector2(1.0f - m_StartNormPos.x, m_StartNormPos.y),
                                     TEVector2(1.0f - normPos.x, normPos.y), 0.65f);
                if (m_MirrorY)
                    DrawShapePreview(TEVector2(m_StartNormPos.x, 1.0f - m_StartNormPos.y),
                                     TEVector2(normPos.x, 1.0f - normPos.y), 0.65f);
                if (m_MirrorX && m_MirrorY)
                    DrawShapePreview(TEVector2(1.0f - m_StartNormPos.x, 1.0f - m_StartNormPos.y),
                                     TEVector2(1.0f - normPos.x, 1.0f - normPos.y), 0.55f);
            }
            else if (TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left) && elements)
            {
                m_IsInteracting = false;
                VectorElement newElem;
                newElem.Type = mode->m_ActiveVectorTool;
                newElem.GroupIndex = Max(0, mode->m_SelectedGroupIdx);
                newElem.FillColor = GetActiveFill();
                newElem.StrokeColor = mode->m_ActiveStrokeColor;
                newElem.StrokeThickness = mode->m_ActiveStrokeThickness;
                newElem.BooleanOp = mode->m_DefaultBooleanOp;
                newElem.Subtract = (newElem.BooleanOp == VectorBooleanOp::Subtract);

                if (newElem.Type == VectorShapeType::Rectangle)
                {
                    newElem.Name = "Rect";
                    newElem.Points.Add(m_StartNormPos);
                    newElem.Points.Add(normPos);
                }
                else if (newElem.Type == VectorShapeType::Circle || newElem.Type == VectorShapeType::Semicircle)
                {
                    newElem.Name = (newElem.Type == VectorShapeType::Circle) ? "Circle" : "Semicircle";
                    newElem.Points.Add(m_StartNormPos);
                    newElem.Radius = Max(0.01f, Hypot(normPos.x - m_StartNormPos.x, normPos.y - m_StartNormPos.y));
                }
                else if (newElem.Type == VectorShapeType::Triangle)
                {
                    newElem.Name = "Triangle";
                    newElem.Points.Add(TEVector2((m_StartNormPos.x + normPos.x) * 0.5f, m_StartNormPos.y));
                    newElem.Points.Add(TEVector2(m_StartNormPos.x, normPos.y));
                    newElem.Points.Add(normPos);
                }
                else if (newElem.Type == VectorShapeType::Polygon)
                {
                    newElem.Name = "Polygon";
                    newElem.PolygonSides = m_DefaultPolygonSides;
                    newElem.Points.Add(m_StartNormPos);
                    newElem.Radius = Max(0.01f, Hypot(normPos.x - m_StartNormPos.x, normPos.y - m_StartNormPos.y));
                    newElem.Closed = true;
                }

                AddWithSymmetry(newElem);
                mode->SaveUndoState();
            }
        }
    }

    // Arc Stage 1 preview (live bending + live Mirror X/Y!)
    if (m_ArcStage == 1 && mode->m_ActiveVectorTool == VectorShapeType::CurveArc)
    {
        auto DrawArcPreview = [&](const TEVector2 &a0, const TEVector2 &c0, const TEVector2 &a1, uint32 col)
        {
            TEArray<TEVector2> pts;
            for (int s = 0; s <= 24; ++s)
            {
                float t = TECast<float>(s) / 24.0f;
                pts.Add(NormToScreen(SpriteGizmoHelper::EvalQuadBezier(a0, c0, a1, t)));
            }
            dl.AddPolyline(pts.GetData(), pts.Num(), col, 0, 2.0f);
            dl.AddCircleFilled(NormToScreen(c0), 4.5f, col);
        };
        DrawArcPreview(m_ArcStart, normPos, m_ArcEnd, TIMEGUI_COL32(56, 189, 248, 255));
        if (m_MirrorX)
            DrawArcPreview(TEVector2(1.0f - m_ArcStart.x, m_ArcStart.y), TEVector2(1.0f - normPos.x, normPos.y),
                           TEVector2(1.0f - m_ArcEnd.x, m_ArcEnd.y), TIMEGUI_COL32(56, 189, 248, 160));
        if (m_MirrorY)
            DrawArcPreview(TEVector2(m_ArcStart.x, 1.0f - m_ArcStart.y), TEVector2(normPos.x, 1.0f - normPos.y),
                           TEVector2(m_ArcEnd.x, 1.0f - m_ArcEnd.y), TIMEGUI_COL32(56, 189, 248, 160));
        if (m_MirrorX && m_MirrorY)
            DrawArcPreview(TEVector2(1.0f - m_ArcStart.x, 1.0f - m_ArcStart.y),
                           TEVector2(1.0f - normPos.x, 1.0f - normPos.y),
                           TEVector2(1.0f - m_ArcEnd.x, 1.0f - m_ArcEnd.y), TIMEGUI_COL32(56, 189, 248, 140));
    }

    // Active Bezier Pen Path preview
    if (mode->m_ActiveVectorTool == VectorShapeType::Pen && !m_BezierCurrentAnchors.IsEmpty())
    {
        for (int i = 0; i < m_BezierCurrentAnchors.Num() - 1; ++i)
        {
            const auto &a0 = m_BezierCurrentAnchors[i];
            const auto &a1 = m_BezierCurrentAnchors[i + 1];
            TEArray<TEVector2> seg;
            for (int s = 0; s <= 16; ++s)
            {
                float t = TECast<float>(s) / 16.0f;
                seg.Add(NormToScreen(SpriteGizmoHelper::EvalCubicBezier(
                    a0.Position, TEVector2(a0.Position.x + a0.HandleOut.x, a0.Position.y + a0.HandleOut.y),
                    TEVector2(a1.Position.x + a1.HandleIn.x, a1.Position.y + a1.HandleIn.y), a1.Position, t)));
            }
            dl.AddPolyline(seg.GetData(), seg.Num(), TIMEGUI_COL32(56, 189, 248, 255), 0, 2.0f);
        }
        const auto &last = m_BezierCurrentAnchors[m_BezierCurrentAnchors.Num() - 1];
        if (hovered)
            dl.AddLine(NormToScreen(last.Position), mousePos, TIMEGUI_COL32(56, 189, 248, 160), 1.5f);
        for (const auto &a : m_BezierCurrentAnchors)
        {
            TEVector2 ap = NormToScreen(a.Position);
            dl.AddCircleFilled(ap, 4.0f, TIMEGUI_COL32(255, 255, 255, 255));
            if (Abs(a.HandleOut.x) > 1e-4f || Abs(a.HandleOut.y) > 1e-4f)
            {
                TEVector2 ho = NormToScreen(TEVector2(a.Position.x + a.HandleOut.x, a.Position.y + a.HandleOut.y));
                dl.AddLine(ap, ho, TIMEGUI_COL32(56, 189, 248, 200), 1.2f);
                dl.AddCircleFilled(ho, 3.5f, TIMEGUI_COL32(56, 189, 248, 255));
            }
        }
    }

    dl.PopClipRect();
    TimeGUI::EndChild();
}

void VectorEditorSubmode::DrawIconPreviewStrip(SpriteMode *mode, TimeGUI::TimeGUIDrawList &dl)
{
    TimeGUI::TextColored(TEVector4(0.75f, 0.85f, 0.95f, 1.0f), "ICON PREVIEWS");
    const int sizes[4] = {16, 32, 48, 64};
    for (int i = 0; i < 4; ++i)
    {
        float sz = TECast<float>(sizes[i]);
        TEVector2 pos = TimeGUI::GetCursorScreenPos();
        dl.PushClipRect(pos, TEVector2(pos.x + sz, pos.y + sz), true);
        dl.AddRectFilled(pos, TEVector2(pos.x + sz, pos.y + sz), TIMEGUI_COL32(24, 24, 30, 255), 3.0f);
        dl.AddRect(pos, TEVector2(pos.x + sz, pos.y + sz), TIMEGUI_COL32(70, 80, 100, 180), 3.0f);
        mode->RenderVectorShapes(dl, pos, TEVector2(sz, sz), 1.0f, TEVector2(0, 0), -1, -1,
                                 mode->m_ActiveVectorFrameIndex);
        dl.PopClipRect();
        TimeGUI::Dummy(TEVector2(sz, sz));
        if (i < 3)
            TimeGUI::SameLine(0.0f, 8.0f);
    }
}

void VectorEditorSubmode::DrawSelectedShapeInspector(SpriteMode *mode, VectorFrame *frame, VectorElement &elem)
{
    TimeGUI::TextColored(TEVector4(1.0f, 0.8f, 0.4f, 1.0f), "SHAPE INSPECTOR");
    TimeGUI::Separator();

    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::InputText("##ShapeName", elem.Name);

    TimeGUI::Checkbox("Visible", &elem.Visible);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Locked", &elem.Locked);
    TimeGUI::SameLine();
    TimeGUI::Checkbox("Closed", &elem.Closed);

    // Group assignment
    if (frame && !frame->Groups.IsEmpty())
    {
        TimeGUI::Text("Group");
        TimeGUI::SetNextItemWidth(-1);
        if (TimeGUI::SliderInt("##ElemGrp", &elem.GroupIndex, 0, frame->Groups.Num() - 1))
            mode->SaveUndoState();
    }

    // Align Toolbar
    float availW = TimeGUI::GetContentRegionAvail().x;
    float aGap = 3.0f;
    float aW = Max(28.0f, (availW - aGap * 5.0f) / 6.0f);
    TEVector2 bMin, bMax;
    ComputeElementBounds(elem, bMin, bMax);
    TEVector2 piv((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
    auto AlignBtn = [&](const char *lbl, float dx, float dy)
    {
        if (TimeGUI::Button(lbl, TEVector2(aW, 22.0f)))
        {
            TransformElement(elem, TEVector2(dx, dy), 0.0f, TEVector2(1.0f, 1.0f), piv);
            mode->SaveUndoState();
        }
    };
    AlignBtn("L", -bMin.x, 0.0f);
    TimeGUI::SameLine(0.0f, aGap);
    AlignBtn("CH", 0.5f - piv.x, 0.0f);
    TimeGUI::SameLine(0.0f, aGap);
    AlignBtn("R", 1.0f - bMax.x, 0.0f);
    TimeGUI::SameLine(0.0f, aGap);
    AlignBtn("T", 0.0f, -bMin.y);
    TimeGUI::SameLine(0.0f, aGap);
    AlignBtn("CV", 0.0f, 0.5f - piv.y);
    TimeGUI::SameLine(0.0f, aGap);
    AlignBtn("B", 0.0f, 1.0f - bMax.y);

    // Fill, Gradient, Alpha, Opacity
    TimeGUI::Text("Opacity");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::SliderFloat("##ElemOpacity", &elem.Opacity, 0.0f, 1.0f, "%.2f");

    TimeGUI::Text("Rotation");
    TimeGUI::SetNextItemWidth(-1);
    float prevRot = elem.RotationDeg;
    if (TimeGUI::DragFloat("##ElemRot", &elem.RotationDeg, 1.0f, -360.0f, 360.0f, "%.1f deg"))
    {
        float deltaRot = elem.RotationDeg - prevRot;
        if (!elem.Anchors.IsEmpty() && Abs(deltaRot) > 1e-4f)
        {
            // Rotate anchors & handles directly around pivot so Rotation works even after Node Edit!
            elem.RotationDeg = prevRot;
            TransformElement(elem, TEVector2(0.0f, 0.0f), deltaRot, TEVector2(1.0f, 1.0f), piv);
        }
    }

    const char *fillModes[] = {"Solid", "Linear Grad", "Radial Grad"};
    int fm = TECast<int>(elem.FillMode);
    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::Combo("##FillMode", &fm, fillModes, 3))
        elem.FillMode = TECast<VectorFillMode>(fm);

    TimeGUI::Text("Fill Color");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::ColorEdit4("##SelFill", (float *)&elem.FillColor, TimeGUIColorEditFlags_AlphaBar);
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::SliderFloat("##SelFillA", &elem.FillColor.w, 0.0f, 1.0f, "Alpha %.2f");

    if (elem.FillMode != VectorFillMode::Solid)
    {
        TimeGUI::Text("Gradient End");
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::ColorEdit4("##SelGradEnd", (float *)&elem.GradientEndColor, TimeGUIColorEditFlags_AlphaBar);
        if (elem.FillMode == VectorFillMode::LinearGradient)
        {
            TimeGUI::SetNextItemWidth(-1);
            TimeGUI::SliderFloat("##SelGradAngle", &elem.GradientAngleDeg, 0.0f, 360.0f, "Angle %.0f deg");
        }
    }

    TimeGUI::Text("Stroke Color");
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::ColorEdit4("##SelStroke", (float *)&elem.StrokeColor, TimeGUIColorEditFlags_AlphaBar);
    TimeGUI::SetNextItemWidth(-1);
    TimeGUI::DragFloat("##SelThick", &elem.StrokeThickness, 0.1f, 0.0f, 32.0f, "Thick %.1f");

    const char *capNames[] = {"Butt Cap", "Round Cap", "Square Cap"};
    int capIdx = TECast<int>(elem.StrokeCap);
    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::Combo("##SelStrokeCap", &capIdx, capNames, 3))
        elem.StrokeCap = TECast<VectorStrokeCap>(capIdx);

    const char *joinNames[] = {"Miter Join", "Round Join", "Bevel Join"};
    int joinIdx = TECast<int>(elem.StrokeJoin);
    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::Combo("##SelStrokeJoin", &joinIdx, joinNames, 3))
        elem.StrokeJoin = TECast<VectorStrokeJoin>(joinIdx);

    TimeGUI::Checkbox("Drop Shadow", &elem.EnableShadow);
    if (elem.EnableShadow)
    {
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::ColorEdit4("##SelShadowCol", (float *)&elem.ShadowColor, TimeGUIColorEditFlags_AlphaBar);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::DragFloat2("##SelShadowOff", (float *)&elem.ShadowOffset, 0.002f, -0.25f, 0.25f, "%.3f");
    }

    TimeGUI::Checkbox("Soft Glow", &elem.EnableGlow);
    if (elem.EnableGlow)
    {
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::ColorEdit4("##SelGlowCol", (float *)&elem.GlowColor, TimeGUIColorEditFlags_AlphaBar);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderFloat("##SelGlowRad", &elem.GlowRadius, 1.0f, 24.0f, "Radius %.1f");
    }

    TimeGUI::Separator();
    TimeGUI::Checkbox("9-Slice Guides", &m_ShowNineSliceGuides);
    if (m_ShowNineSliceGuides)
    {
        int32 maxW = Max(1, mode->m_PixelGridWidth / 2);
        int32 maxH = Max(1, mode->m_PixelGridHeight / 2);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("Slice L", &m_NineSliceMargins.Left, 0, maxW);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("Slice R", &m_NineSliceMargins.Right, 0, maxW);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("Slice T", &m_NineSliceMargins.Top, 0, maxH);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("Slice B", &m_NineSliceMargins.Bottom, 0, maxH);
    }

    if (elem.Type == VectorShapeType::Rectangle && elem.Anchors.IsEmpty())
    {
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::DragFloat("##SelRound", &elem.FillRounding, 0.5f, 0.0f, 64.0f, "Round %.1f");
        elem.StrokeRounding = elem.FillRounding;
        if (TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip("Corner rounding radius for rectangles (works at any rotation angle).");
    }

    if (elem.Type == VectorShapeType::Polygon)
    {
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::SliderInt("##SelPolySides", &elem.PolygonSides, 3, 24, "Sides %d");
    }

    // Boolean & Bake
    const char *boolNames[] = {"Normal", "Union", "Subtract", "Intersect", "Exclude"};
    int bIdx = TECast<int>(elem.BooleanOp);
    TimeGUI::Text("Boolean Op");
    TimeGUI::SetNextItemWidth(-1);
    if (TimeGUI::Combo("##SelBoolOp", &bIdx, boolNames, 5))
    {
        elem.BooleanOp = TECast<VectorBooleanOp>(bIdx);
        elem.Subtract = (elem.BooleanOp == VectorBooleanOp::Subtract);
    }
    if (frame && mode->m_SelectedElementIdx > 0 && TimeGUI::Button("Bake Boolean w/ Below", TEVector2(-1, 24.0f)))
    {
        BakeBooleanWithPrevious(*frame, mode->m_SelectedElementIdx, 96);
        mode->SaveUndoState();
    }

    // Drop Shadow
    TimeGUI::Checkbox("Drop Shadow", &elem.EnableShadow);
    if (elem.EnableShadow)
    {
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::ColorEdit4("##ShCol", (float *)&elem.ShadowColor, TimeGUIColorEditFlags_AlphaBar);
        TimeGUI::SetNextItemWidth(-1);
        TimeGUI::DragFloat2("##ShOff", (float *)&elem.ShadowOffset, 0.002f, -0.2f, 0.2f, "%.3f");
    }

    // Quick Order & Duplicate Actions
    float halfW = Max(50.0f, (availW - 6.0f) * 0.5f);
    if (TimeGUI::Button("Duplicate##Sh", TEVector2(halfW, 24.0f)) && frame)
    {
        VectorElement copy = elem;
        copy.Name = elem.Name + " Copy";
        TransformElement(copy, TEVector2(0.03f, 0.03f), 0.0f, TEVector2(1.0f, 1.0f), piv);
        frame->Elements.Add(copy);
        mode->m_SelectedElementIdx = frame->Elements.Num() - 1;
        mode->SaveUndoState();
    }
    TimeGUI::SameLine(0.0f, 6.0f);
    if (TimeGUI::Button("Mirror X##Sh", TEVector2(halfW, 24.0f)) && frame)
    {
        VectorElement copy = elem;
        copy.Name = elem.Name + " MirX";
        for (auto &p : copy.Points)
            p.x = 1.0f - p.x;
        for (auto &a : copy.Anchors)
        {
            a.Position.x = 1.0f - a.Position.x;
            a.HandleIn.x = -a.HandleIn.x;
            a.HandleOut.x = -a.HandleOut.x;
        }
        frame->Elements.Add(copy);
        mode->m_SelectedElementIdx = frame->Elements.Num() - 1;
        mode->SaveUndoState();
    }
}

void VectorEditorSubmode::DrawGroupsAndHierarchy(SpriteMode *mode, VectorFrame *frame)
{
    if (!frame)
        return;
    EnsureDefaultGroup(*frame);

    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "MODULAR GROUPS");
    float availW = TimeGUI::GetContentRegionAvail().x;
    TimeGUI::SetNextItemWidth(availW - 34.0f);
    TimeGUI::InputText("##NewGrpName", m_NewGroupName);
    TimeGUI::SameLine(0.0f, 4.0f);
    if (EditorUtils::ButtonWithIcon("##AddGrp", SpriteIcons::Add, TEVector4(0, 0, 0, 0), TEVector2(28, 22)))
    {
        VectorGroup g;
        g.Name = m_NewGroupName.IsEmpty() ? ("Group " + TEString::FromInt(frame->Groups.Num() + 1)) : m_NewGroupName;
        frame->Groups.Add(g);
        mode->m_SelectedGroupIdx = frame->Groups.Num() - 1;
        mode->SaveUndoState();
    }

    for (int g = 0; g < frame->Groups.Num(); ++g)
    {
        TimeGUI::PushID(1000 + g);
        auto &grp = frame->Groups[g];
        TimeGUI::Checkbox("##GV", &grp.Visible);
        TimeGUI::SameLine();
        bool gSel = (mode->m_SelectedGroupIdx == g);
        if (TimeGUI::Selectable(grp.Name.c_str(), gSel, 0, TEVector2(availW - 60.0f, 20.0f)))
            mode->m_SelectedGroupIdx = g;
        TimeGUI::SameLine();
        if (frame->Groups.Num() > 1 && EditorUtils::DangerIconButton("##DelG", SpriteIcons::Delete, TEVector2(22, 20)))
        {
            frame->Groups.RemoveAt(g);
            if (mode->m_SelectedGroupIdx >= frame->Groups.Num())
                mode->m_SelectedGroupIdx = frame->Groups.Num() - 1;
            mode->SaveUndoState();
            TimeGUI::PopID();
            break;
        }
        TimeGUI::PopID();
    }

    TimeGUI::Spacing();
    TimeGUI::Separator();
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "SHAPE HIERARCHY");

    if (TimeGUI::Button("Clear Shapes", TEVector2(-1, 24)))
    {
        frame->Elements.Clear();
        mode->m_SelectedElementIdx = -1;
        mode->SaveUndoState();
    }

    for (int i = frame->Elements.Num() - 1; i >= 0; i--)
    {
        TimeGUI::PushID(i);
        bool selected = (mode->m_SelectedElementIdx == i);
        auto &elem = frame->Elements[i];

        const char *fallback = "Shape";
        if (elem.Type == VectorShapeType::Rectangle)
            fallback = "Rect";
        else if (elem.Type == VectorShapeType::Circle)
            fallback = "Circle";
        else if (elem.Type == VectorShapeType::Triangle)
            fallback = "Tri";
        else if (elem.Type == VectorShapeType::Semicircle)
            fallback = "Semi";
        else if (elem.Type == VectorShapeType::Polygon)
            fallback = "Poly";
        else if (elem.Type == VectorShapeType::CurveArc)
            fallback = "Arc";
        else if (elem.Type == VectorShapeType::Pen)
            fallback = "Bezier";

        TEString label = (elem.Name.IsEmpty() ? TEString(fallback) : elem.Name) + " #" + TEString::FromInt(i + 1);
        TimeGUI::Checkbox("##EV", &elem.Visible);
        TimeGUI::SameLine();

        float rowW = TimeGUI::GetContentRegionAvail().x;
        if (TimeGUI::Selectable(label.c_str(), selected, 0, TEVector2(Max(40.0f, rowW - 82.0f), 22)))
            mode->m_SelectedElementIdx = i;

        TimeGUI::SameLine(0.0f, 2.0f);
        if (EditorUtils::ButtonWithIcon("##UpS", SpriteIcons::UpArrow, TEVector4(0, 0, 0, 0), TEVector2(22, 22)) &&
            i + 1 < frame->Elements.Num())
        {
            TESwap(frame->Elements[i], frame->Elements[i + 1]);
            mode->m_SelectedElementIdx = i + 1;
            mode->SaveUndoState();
            TimeGUI::PopID();
            break;
        }
        TimeGUI::SameLine(0.0f, 2.0f);
        if (EditorUtils::ButtonWithIcon("##DnS", SpriteIcons::DownArrow, TEVector4(0, 0, 0, 0), TEVector2(22, 22)) &&
            i > 0)
        {
            TESwap(frame->Elements[i], frame->Elements[i - 1]);
            mode->m_SelectedElementIdx = i - 1;
            mode->SaveUndoState();
            TimeGUI::PopID();
            break;
        }
        TimeGUI::SameLine(0.0f, 2.0f);
        if (EditorUtils::DangerIconButton("##DelS", SpriteIcons::Delete, TEVector2(22, 22)))
        {
            frame->Elements.RemoveAt(i);
            if (mode->m_SelectedElementIdx >= frame->Elements.Num())
                mode->m_SelectedElementIdx = frame->Elements.Num() - 1;
            mode->SaveUndoState();
            TimeGUI::PopID();
            break;
        }

        TimeGUI::PopID();
    }
}

void VectorEditorSubmode::DrawPartPresetsSection(SpriteMode *mode, VectorFrame *frame)
{
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "PART PRESETS");
    float availW = TimeGUI::GetContentRegionAvail().x;
    TimeGUI::SetNextItemWidth(availW - 68.0f);
    TimeGUI::InputText("##PresetName", m_NewPresetName);
    TimeGUI::SameLine(0.0f, 4.0f);
    if (EditorUtils::ButtonWithIcon("Save##Pr", SpriteIcons::Save, TEVector4(0, 0, 0, 0), TEVector2(62, 22)) && frame)
    {
        VectorPartPreset preset;
        preset.Name = m_NewPresetName.IsEmpty() ? TEString("Part") : m_NewPresetName;
        preset.Category = "Custom";
        if (mode->m_SelectedElementIdx >= 0 && mode->m_SelectedElementIdx < frame->Elements.Num())
        {
            preset.Elements.Add(frame->Elements[mode->m_SelectedElementIdx]);
        }
        else if (mode->m_SelectedGroupIdx >= 0)
        {
            for (const auto &e : frame->Elements)
                if (e.GroupIndex == mode->m_SelectedGroupIdx)
                    preset.Elements.Add(e);
        }
        if (!preset.Elements.IsEmpty())
        {
            mode->m_PartPresets.Add(preset);
            mode->SavePartPresetsToIni();
        }
    }
    if (TimeGUI::IsItemHovered())
        TimeGUI::SetTooltip("Save selected shape or group to Config/SpritePartPresets.ini so it persists across restarts.");

    for (int i = 0; i < mode->m_PartPresets.Num(); ++i)
    {
        TimeGUI::PushID(2000 + i);
        const auto &p = mode->m_PartPresets[i];
        TimeGUI::Text("%s", p.Name.c_str());
        bool isCustom = (p.Category != "Basic");
        TimeGUI::SameLine(availW - (isCustom ? 86.0f : 58.0f));
        if (EditorUtils::ButtonWithIcon("Add##Ins", SpriteIcons::Import, TEVector4(0, 0, 0, 0), TEVector2(54, 20)) &&
            frame)
        {
            for (auto elem : p.Elements)
            {
                elem.GroupIndex = Max(0, mode->m_SelectedGroupIdx);
                frame->Elements.Add(elem);
                mode->m_SelectedElementIdx = frame->Elements.Num() - 1;
            }
            mode->SaveUndoState();
        }
        if (isCustom)
        {
            TimeGUI::SameLine(0.0f, 4.0f);
            if (TimeGUI::Button("X##DelPr", TEVector2(24, 20)))
            {
                mode->m_PartPresets.RemoveAt(i);
                mode->SavePartPresetsToIni();
                TimeGUI::PopID();
                break;
            }
        }
        TimeGUI::PopID();
    }
}

void VectorEditorSubmode::DrawPropertiesSidebar(SpriteMode *mode)
{
    TimeGUI::BeginChild("##VecProps", TEVector2(0, 0), true);

    // 1. Live Animated Preview + Icon Preview Strip
    TimeGUI::TextColored(TEVector4(0.4f, 0.8f, 1.0f, 1.0f), "PREVIEW");
    TimeGUI::Separator();

    TEVector2 previewPos = TimeGUI::GetCursorScreenPos();
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    float previewBox = 64.0f;

    dl.PushClipRect(previewPos, TEVector2(previewPos.x + previewBox, previewPos.y + previewBox), true);
    dl.AddRectFilled(previewPos, TEVector2(previewPos.x + previewBox, previewPos.y + previewBox),
                     TIMEGUI_COL32(15, 15, 20, 255), 4.0f);
    if (!mode->m_VectorFrames.IsEmpty() && m_PreviewFrameIndex >= 0 &&
        m_PreviewFrameIndex < mode->m_VectorFrames.Num())
    {
        mode->RenderVectorShapes(dl, previewPos, TEVector2(previewBox, previewBox), 1.0f, TEVector2(0, 0), -1, -1,
                                 m_PreviewFrameIndex);
    }
    dl.PopClipRect();

    TimeGUI::Dummy(TEVector2(previewBox, previewBox));
    TimeGUI::SameLine(previewBox + 12.0f);
    TimeGUI::BeginGroup();
    TimeGUI::SetNextItemWidth(100);
    TimeGUI::SliderInt("FPS", &m_PreviewFPS, 1, 30);
    if (EditorUtils::ButtonWithIcon(m_IsPlayingPreview ? "Pause" : "Play",
                                    m_IsPlayingPreview ? SpriteIcons::Pause : SpriteIcons::Play,
                                    TEVector4(0, 0, 0, 0), TEVector2(92, 24)))
    {
        m_IsPlayingPreview = !m_IsPlayingPreview;
    }
    TimeGUI::EndGroup();

    TimeGUI::Spacing();
    DrawIconPreviewStrip(mode, dl);
    TimeGUI::Spacing();
    TimeGUI::Separator();

    VectorFrame *frame =
        (mode->m_ActiveVectorFrameIndex >= 0 && mode->m_ActiveVectorFrameIndex < mode->m_VectorFrames.Num())
            ? &mode->m_VectorFrames[mode->m_ActiveVectorFrameIndex]
            : nullptr;

    // 2. Selected Shape Inspector (when a shape is selected)
    if (frame && mode->m_SelectedElementIdx >= 0 && mode->m_SelectedElementIdx < frame->Elements.Num())
    {
        DrawSelectedShapeInspector(mode, frame, frame->Elements[mode->m_SelectedElementIdx]);
        TimeGUI::Spacing();
        TimeGUI::Separator();
    }

    // 3. Modular Groups & Shape Hierarchy
    DrawGroupsAndHierarchy(mode, frame);
    TimeGUI::Spacing();
    TimeGUI::Separator();

    // 4. Reusable Part Presets
    DrawPartPresetsSection(mode, frame);

    TimeGUI::EndChild();
}

// ============================================================================
// Pure CPU Rasterizer (Works Identically Across All RHI Backends + Export!)
// ============================================================================

static void BuildNormalizedPolyline(const VectorElement &elem, TEArray<TEVector2> &outPts, bool &outClosed)
{
    outPts.Clear();
    outClosed = elem.Closed;

    if (!elem.Anchors.IsEmpty())
    {
        int n = elem.Anchors.Num();
        int segCount = elem.Closed ? n : (n - 1);
        for (int i = 0; i < segCount; ++i)
        {
            const auto &a0 = elem.Anchors[i];
            const auto &a1 = elem.Anchors[(i + 1) % n];
            TEVector2 p0 = a0.Position;
            TEVector2 p1(a0.Position.x + a0.HandleOut.x, a0.Position.y + a0.HandleOut.y);
            TEVector2 p2(a1.Position.x + a1.HandleIn.x, a1.Position.y + a1.HandleIn.y);
            TEVector2 p3 = a1.Position;
            for (int s = (i == 0 ? 0 : 1); s <= 16; ++s)
            {
                float t = TECast<float>(s) / 16.0f;
                outPts.Add(SpriteGizmoHelper::EvalCubicBezier(p0, p1, p2, p3, t));
            }
        }
        return;
    }

    if (elem.Type == VectorShapeType::Rectangle && elem.Points.Num() >= 2)
    {
        outClosed = true;
        float x0 = Min(elem.Points[0].x, elem.Points[1].x);
        float y0 = Min(elem.Points[0].y, elem.Points[1].y);
        float x1 = Max(elem.Points[0].x, elem.Points[1].x);
        float y1 = Max(elem.Points[0].y, elem.Points[1].y);
        outPts.Add(TEVector2(x0, y0));
        outPts.Add(TEVector2(x1, y0));
        outPts.Add(TEVector2(x1, y1));
        outPts.Add(TEVector2(x0, y1));
    }
    else if (elem.Type == VectorShapeType::Triangle && elem.Points.Num() >= 3)
    {
        outClosed = true;
        outPts.Add(elem.Points[0]);
        outPts.Add(elem.Points[1]);
        outPts.Add(elem.Points[2]);
    }
    else if ((elem.Type == VectorShapeType::Circle || elem.Type == VectorShapeType::Semicircle) &&
             !elem.Points.IsEmpty())
    {
        outClosed = true;
        const int segs = 32;
        const float pi = 3.14159265f;
        TEVector2 c = elem.Points[0];
        if (elem.Type == VectorShapeType::Semicircle)
            outPts.Add(c);
        for (int i = 0; i < segs; ++i)
        {
            float a = (elem.Type == VectorShapeType::Circle) ? (2.0f * pi * i / segs) : (pi + pi * i / (segs - 1));
            outPts.Add(TEVector2(c.x + Cos(a) * elem.Radius, c.y + Sin(a) * elem.Radius));
        }
    }
    else if (elem.Type == VectorShapeType::Polygon && !elem.Points.IsEmpty())
    {
        outClosed = true;
        int sides = Clamp(elem.PolygonSides, 3, 24);
        const float pi = 3.14159265f;
        for (int i = 0; i < sides; ++i)
        {
            float a = -pi * 0.5f + 2.0f * pi * i / sides + elem.RotationDeg * (pi / 180.0f);
            outPts.Add(TEVector2(elem.Points[0].x + Cos(a) * elem.Radius, elem.Points[0].y + Sin(a) * elem.Radius));
        }
    }
    else if (elem.Type == VectorShapeType::CurveArc && elem.Points.Num() >= 3)
    {
        outClosed = false;
        for (int s = 0; s <= 24; ++s)
            outPts.Add(SpriteGizmoHelper::EvalQuadBezier(elem.Points[0], elem.Points[1], elem.Points[2],
                                                         TECast<float>(s) / 24.0f));
    }
    else
    {
        outPts = elem.Points;
    }
}

static bool PointInPolygon(const TEArray<TEVector2> &poly, const TEVector2 &p)
{
    bool inside = false;
    int n = poly.Num();
    for (int i = 0, j = n - 1; i < n; j = i++)
    {
        bool intersect = ((poly[i].y > p.y) != (poly[j].y > p.y)) &&
                         (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y + 1e-7f) +
                                    poly[i].x);
        if (intersect)
            inside = !inside;
    }
    return inside;
}

void VectorEditorSubmode::RasterizeElementMask(const VectorElement &elem, int width, int height,
                                               TEArray<bool> &outMask)
{
    outMask.Resize(width * height, false);
    TEArray<TEVector2> poly;
    bool closed = false;
    BuildNormalizedPolyline(elem, poly, closed);
    if (poly.Num() < 3)
        return;

    for (int y = 0; y < height; ++y)
    {
        float ny = (y + 0.5f) / TECast<float>(height);
        for (int x = 0; x < width; ++x)
        {
            float nx = (x + 0.5f) / TECast<float>(width);
            if (PointInPolygon(poly, TEVector2(nx, ny)))
                outMask[y * width + x] = true;
        }
    }
}

void VectorEditorSubmode::BakeBooleanWithPrevious(VectorFrame &frame, int selectedIdx, int gridSize)
{
    if (selectedIdx <= 0 || selectedIdx >= frame.Elements.Num())
        return;

    const VectorElement &a = frame.Elements[selectedIdx - 1];
    const VectorElement &b = frame.Elements[selectedIdx];
    VectorBooleanOp op = b.BooleanOp;
    if (op == VectorBooleanOp::None)
        op = b.Subtract ? VectorBooleanOp::Subtract : VectorBooleanOp::Union;

    TEArray<bool> maskA, maskB;
    RasterizeElementMask(a, gridSize, gridSize, maskA);
    RasterizeElementMask(b, gridSize, gridSize, maskB);

    TEArray<bool> res;
    res.Resize(gridSize * gridSize, false);
    for (int i = 0; i < gridSize * gridSize; ++i)
    {
        if (op == VectorBooleanOp::Union)
            res[i] = maskA[i] || maskB[i];
        else if (op == VectorBooleanOp::Subtract)
            res[i] = maskA[i] && !maskB[i];
        else if (op == VectorBooleanOp::Intersect)
            res[i] = maskA[i] && maskB[i];
        else if (op == VectorBooleanOp::Exclude)
            res[i] = (maskA[i] != maskB[i]);
    }

    // Extract boundary hull points (sorted around centroid) as a clean baked polygon
    float sumX = 0.0f, sumY = 0.0f;
    int count = 0;
    TEArray<TEVector2> boundary;
    for (int y = 1; y < gridSize - 1; ++y)
    {
        for (int x = 1; x < gridSize - 1; ++x)
        {
            int idx = y * gridSize + x;
            if (!res[idx])
                continue;
            if (!res[idx - 1] || !res[idx + 1] || !res[idx - gridSize] || !res[idx + gridSize])
            {
                TEVector2 p((x + 0.5f) / gridSize, (y + 0.5f) / gridSize);
                boundary.Add(p);
                sumX += p.x;
                sumY += p.y;
                count++;
            }
        }
    }

    if (count < 3)
        return;

    TEVector2 center(sumX / count, sumY / count);
    // Bucket into 48 angular sectors for a crisp, ordered contour path
    constexpr int sectors = 48;
    TEArray<TEVector2> contour;
    TEArray<bool> hasSector;
    contour.Resize(sectors, center);
    hasSector.Resize(sectors, false);
    TEArray<float> bestR;
    bestR.Resize(sectors, -1.0f);
    const float pi = 3.14159265f;

    for (const auto &p : boundary)
    {
        float ang = Atan2(p.y - center.y, p.x - center.x);
        int s = Clamp(TECast<int>(((ang + pi) / (2.0f * pi)) * sectors), 0, sectors - 1);
        float r = Hypot(p.x - center.x, p.y - center.y);
        if (r > bestR[s])
        {
            bestR[s] = r;
            contour[s] = p;
            hasSector[s] = true;
        }
    }

    VectorElement baked = a;
    baked.Type = VectorShapeType::Pen;
    baked.Name = "Baked Boolean";
    baked.Closed = true;
    baked.BooleanOp = VectorBooleanOp::None;
    baked.Subtract = false;
    baked.Points.Clear();
    baked.Anchors.Clear();
    for (int s = 0; s < sectors; ++s)
    {
        if (hasSector[s])
        {
            baked.Points.Add(contour[s]);
            VectorAnchor anc;
            anc.Position = contour[s];
            baked.Anchors.Add(anc);
        }
    }

    frame.Elements[selectedIdx - 1] = baked;
    frame.Elements.RemoveAt(selectedIdx);
}

void VectorEditorSubmode::RasterizeFrameToBuffer(const SpriteMode *mode, int frameIndex, int width, int height,
                                                 TEArray<TEVector4> &outPixels, int onlyGroupIdx)
{
    outPixels.Resize(width * height, TEVector4(0, 0, 0, 0));
    if (!mode || frameIndex < 0 || frameIndex >= mode->m_VectorFrames.Num() || width <= 0 || height <= 0)
        return;

    const auto &frame = mode->m_VectorFrames[frameIndex];
    float invRef = 1.0f / TECast<float>(Max(width, height));

    auto BlendPixel = [&](int idx, const TEVector4 &src)
    {
        float sa = Clamp(src.w, 0.0f, 1.0f);
        if (sa <= 0.001f)
            return;
        TEVector4 &dst = outPixels[idx];
        float outA = sa + dst.w * (1.0f - sa);
        if (outA > 0.001f)
        {
            dst.x = (src.x * sa + dst.x * dst.w * (1.0f - sa)) / outA;
            dst.y = (src.y * sa + dst.y * dst.w * (1.0f - sa)) / outA;
            dst.z = (src.z * sa + dst.z * dst.w * (1.0f - sa)) / outA;
            dst.w = outA;
        }
    };

    for (const auto &elem : frame.Elements)
    {
        if (!elem.Visible)
            continue;
        if (onlyGroupIdx >= 0 && elem.GroupIndex != onlyGroupIdx)
            continue;
        if (elem.GroupIndex >= 0 && elem.GroupIndex < frame.Groups.Num() && !frame.Groups[elem.GroupIndex].Visible)
            continue;

        TEArray<TEVector2> poly;
        bool closed = false;
        BuildNormalizedPolyline(elem, poly, closed);
        if (poly.Num() < 2)
            continue;

        TEVector2 bMin, bMax;
        ComputeElementBounds(elem, bMin, bMax);
        TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
        float maxR = Max(0.005f, Max(bMax.x - bMin.x, bMax.y - bMin.y) * 0.5f);

        float strokeHalf = Max(0.0f, elem.StrokeThickness * 0.5f * invRef);
        bool isCutout = (elem.Subtract || elem.BooleanOp == VectorBooleanOp::Subtract);
        bool isIntersect = (elem.BooleanOp == VectorBooleanOp::Intersect);

        for (int y = 0; y < height; ++y)
        {
            float ny = (y + 0.5f) / TECast<float>(height);
            for (int x = 0; x < width; ++x)
            {
                float nx = (x + 0.5f) / TECast<float>(width);
                TEVector2 np(nx, ny);
                int idx = y * width + x;

                bool insideFill = closed && poly.Num() >= 3 && PointInPolygon(poly, np);

                // Drop Shadow pass
                if (elem.EnableShadow && closed && poly.Num() >= 3)
                {
                    TEVector2 sp(nx - elem.ShadowOffset.x, ny - elem.ShadowOffset.y);
                    if (PointInPolygon(poly, sp))
                    {
                        TEVector4 sh = elem.ShadowColor;
                        sh.w *= elem.Opacity;
                        BlendPixel(idx, sh);
                    }
                }

                // Soft Glow pass
                if (elem.EnableGlow && elem.GlowColor.w > 0.001f && elem.GlowRadius > 0.1f)
                {
                    float glowNorm = elem.GlowRadius * invRef;
                    float minEdgeDist = 1e9f;
                    int segCount = closed ? poly.Num() : (poly.Num() - 1);
                    for (int s = 0; s < segCount; ++s)
                    {
                        float d = SpriteGizmoHelper::PointToSegmentDist(np, poly[s], poly[(s + 1) % poly.Num()]);
                        if (d < minEdgeDist)
                            minEdgeDist = d;
                    }
                    if (minEdgeDist < glowNorm)
                    {
                        float falloff = 1.0f - (minEdgeDist / glowNorm);
                        TEVector4 gc = elem.GlowColor;
                        gc.w *= (falloff * falloff) * elem.Opacity;
                        BlendPixel(idx, gc);
                    }
                }

                if (isCutout)
                {
                    if (insideFill)
                        outPixels[idx] = TEVector4(0, 0, 0, 0);
                    continue;
                }
                if (isIntersect)
                {
                    if (!insideFill)
                        outPixels[idx] = TEVector4(0, 0, 0, 0);
                    continue;
                }

                if (insideFill && elem.FillColor.w > 0.001f)
                {
                    TEVector4 fc = elem.FillColor;
                    if (elem.FillMode == VectorFillMode::LinearGradient)
                    {
                        float rad = elem.GradientAngleDeg * (3.14159265f / 180.0f);
                        float dirX = Cos(rad);
                        float dirY = Sin(rad);
                        float proj = (nx - center.x) * dirX + (ny - center.y) * dirY;
                        float t = Clamp(0.5f + proj / Max(0.001f, maxR * 2.0f), 0.0f, 1.0f);
                        fc = TEVector4(fc.x + (elem.GradientEndColor.x - fc.x) * t,
                                       fc.y + (elem.GradientEndColor.y - fc.y) * t,
                                       fc.z + (elem.GradientEndColor.z - fc.z) * t,
                                       fc.w + (elem.GradientEndColor.w - fc.w) * t);
                    }
                    else if (elem.FillMode == VectorFillMode::RadialGradient)
                    {
                        float t = Clamp(Hypot(nx - center.x, ny - center.y) / maxR, 0.0f, 1.0f);
                        fc = TEVector4(fc.x + (elem.GradientEndColor.x - fc.x) * t,
                                       fc.y + (elem.GradientEndColor.y - fc.y) * t,
                                       fc.z + (elem.GradientEndColor.z - fc.z) * t,
                                       fc.w + (elem.GradientEndColor.w - fc.w) * t);
                    }
                    fc.w *= elem.Opacity;
                    BlendPixel(idx, fc);
                }

                if (strokeHalf > 0.0001f && elem.StrokeColor.w > 0.001f)
                {
                    int segCount = closed ? poly.Num() : (poly.Num() - 1);
                    bool hitStroke = false;
                    for (int s = 0; s < segCount; ++s)
                    {
                        const TEVector2 &a = poly[s];
                        const TEVector2 &b = poly[(s + 1) % poly.Num()];
                        TEVector2 ab = TEVector2(b.x - a.x, b.y - a.y);
                        float abLenSq = ab.x * ab.x + ab.y * ab.y;
                        float t = (abLenSq > 1e-8f) ? (((np.x - a.x) * ab.x + (np.y - a.y) * ab.y) / abLenSq) : 0.0f;

                        // Stroke Cap handling on open endpoints
                        bool isStartCap = (!closed && s == 0 && t < 0.0f);
                        bool isEndCap = (!closed && s == segCount - 1 && t > 1.0f);
                        if (isStartCap || isEndCap)
                        {
                            if (elem.StrokeCap == VectorStrokeCap::Butt)
                                continue;
                            if (elem.StrokeCap == VectorStrokeCap::Square)
                            {
                                float abLen = Sqrt(Max(1e-8f, abLenSq));
                                float extT = strokeHalf / abLen;
                                if ((isStartCap && t < -extT) || (isEndCap && t > 1.0f + extT))
                                    continue;
                                TEVector2 proj(a.x + ab.x * t, a.y + ab.y * t);
                                if (Hypot(np.x - proj.x, np.y - proj.y) <= strokeHalf)
                                {
                                    hitStroke = true;
                                    break;
                                }
                                continue;
                            }
                        }

                        // Stroke Join handling (Bevel trims outer corner distance)
                        float limit = strokeHalf;
                        if (elem.StrokeJoin == VectorStrokeJoin::Bevel && (t < 0.0f || t > 1.0f))
                            limit = strokeHalf * 0.78f;

                        float d = SpriteGizmoHelper::PointToSegmentDist(np, a, b);
                        if (d <= limit)
                        {
                            hitStroke = true;
                            break;
                        }
                    }
                    if (hitStroke)
                    {
                        TEVector4 sc = elem.StrokeColor;
                        sc.w *= elem.Opacity;
                        BlendPixel(idx, sc);
                    }
                }
            }
        }
    }
}

void VectorEditorSubmode::StampFrameToPixelLayer(SpriteMode *mode)
{
    if (!mode || mode->m_PixelFrames.IsEmpty())
        return;

    int w = Max(1, mode->m_PixelGridWidth);
    int h = Max(1, mode->m_PixelGridHeight);
    TEArray<TEVector4> stamped;
    RasterizeFrameToBuffer(mode, mode->m_ActiveVectorFrameIndex, w, h, stamped, -1);

    auto &pFrame = mode->m_PixelFrames[Clamp(mode->m_ActiveFrameIndex, 0, TECast<int>(mode->m_PixelFrames.Num()) - 1)];
    if (pFrame.Layers.IsEmpty())
    {
        PixelLayer l;
        l.Name = "Layer 1";
        l.Pixels.Resize(w * h, TEVector4(0, 0, 0, 0));
        pFrame.Layers.Add(l);
        mode->m_ActiveLayerIndex = 0;
    }

    auto &layer = pFrame.Layers[Clamp(mode->m_ActiveLayerIndex, 0, TECast<int>(pFrame.Layers.Num()) - 1)];
    layer.Pixels.Resize(w * h, TEVector4(0, 0, 0, 0));

    for (int i = 0; i < w * h; ++i)
    {
        const TEVector4 &src = stamped[i];
        TEVector4 &dst = layer.Pixels[i];
        if (m_StampBoolOp == PixelBooleanOp::Replace)
        {
            dst = src;
        }
        else if (m_StampBoolOp == PixelBooleanOp::Add)
        {
            if (src.w > 0.001f)
            {
                float outA = src.w + dst.w * (1.0f - src.w);
                dst.x = (src.x * src.w + dst.x * dst.w * (1.0f - src.w)) / outA;
                dst.y = (src.y * src.w + dst.y * dst.w * (1.0f - src.w)) / outA;
                dst.z = (src.z * src.w + dst.z * dst.w * (1.0f - src.w)) / outA;
                dst.w = outA;
            }
        }
        else if (m_StampBoolOp == PixelBooleanOp::Subtract)
        {
            if (src.w > 0.001f)
                dst = TEVector4(0, 0, 0, 0);
        }
        else if (m_StampBoolOp == PixelBooleanOp::Intersect)
        {
            if (src.w <= 0.001f)
                dst = TEVector4(0, 0, 0, 0);
        }
    }

    mode->SaveUndoState();
}
