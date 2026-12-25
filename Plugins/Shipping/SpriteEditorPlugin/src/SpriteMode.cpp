#include "SpriteMode.hpp"
#include "SpriteGizmoHelper.hpp"
#include "Log.h"
#include "SpriteEditorLayer.hpp"
#include "Submodes/PixelPaintSubmode.hpp"
#include "Submodes/TScriptSubmode.hpp"
#include "Submodes/VectorEditorSubmode.hpp"
#include "MathUtils.hpp"
#include "Utils/TEFileSystem.hpp"

SpriteMode::SpriteMode()
{
    m_ExportLayer = CreateScope<SpriteExportLayer>(this);

    // Modular submodes
    m_Submodes.Add(CreateScope<PixelPaintSubmode>());
    m_Submodes.Add(CreateScope<VectorEditorSubmode>());
    m_Submodes.Add(CreateScope<TScriptSubmode>());
    m_ActiveSubmodeIndex = 0; // Default to Pixel Paint studio suite

    // Seed default color history
    m_ColorHistory.Add(TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.0f, 0.0f, 0.0f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.85f, 0.15f, 0.15f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.15f, 0.75f, 0.15f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.15f, 0.15f, 0.85f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.9f, 0.85f, 0.15f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.15f, 0.75f, 0.75f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.75f, 0.15f, 0.75f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.5f, 0.5f, 0.5f, 1.0f));
    m_ColorHistory.Add(TEVector4(0.75f, 0.75f, 0.75f, 1.0f));

    // Initialize initial pixel frame with default Layer 1
    PixelFrame initialFrame;
    PixelLayer initialLayer;
    initialLayer.Name = "Layer 1";
    initialLayer.Pixels.Resize(m_PixelGridWidth * m_PixelGridHeight, TEVector4(0, 0, 0, 0));
    initialFrame.Layers.Add(initialLayer);
    m_PixelFrames.Add(initialFrame);
    m_ActiveFrameIndex = 0;
    m_ActiveLayerIndex = 0;

    // Initialize initial vector frame with default modular layer group
    VectorFrame initialVecFrame;
    VectorGroup defaultGroup;
    defaultGroup.Name = "Layer 1";
    initialVecFrame.Groups.Add(defaultGroup);
    m_VectorFrames.Add(initialVecFrame);
    m_ActiveVectorFrameIndex = 0;

    // Seed starter modular part presets (Icons / Shapes)
    {
        VectorPartPreset star;
        star.Name = "Star";
        star.Category = "Icon";
        VectorElement e;
        e.Type = VectorShapeType::Pen;
        e.Name = "Star";
        e.Closed = true;
        e.FillColor = TEVector4(0.98f, 0.78f, 0.18f, 1.0f);
        e.StrokeColor = TEVector4(0.65f, 0.42f, 0.05f, 1.0f);
        e.StrokeThickness = 2.0f;
        const float pi = 3.14159265f;
        for (int i = 0; i < 10; ++i)
        {
            float a = -pi * 0.5f + (2.0f * pi * i) / 10.0f;
            float r = (i % 2 == 0) ? 0.22f : 0.095f;
            TEVector2 pt(0.5f + Cos(a) * r, 0.5f + Sin(a) * r);
            e.Points.Add(pt);
            VectorAnchor anc;
            anc.Position = pt;
            e.Anchors.Add(anc);
        }
        star.Elements.Add(e);
        m_PartPresets.Add(star);
    }
    {
        VectorPartPreset shield;
        shield.Name = "Shield";
        shield.Category = "Modular";
        VectorElement e;
        e.Type = VectorShapeType::Pen;
        e.Name = "Shield";
        e.Closed = true;
        e.FillColor = TEVector4(0.22f, 0.52f, 0.88f, 1.0f);
        e.StrokeColor = TEVector4(0.88f, 0.92f, 0.98f, 1.0f);
        e.StrokeThickness = 2.5f;
        TEVector2 pts[5] = {TEVector2(0.50f, 0.28f), TEVector2(0.68f, 0.34f), TEVector2(0.64f, 0.58f),
                            TEVector2(0.50f, 0.74f), TEVector2(0.36f, 0.58f)};
        for (int i = 0; i < 5; ++i)
        {
            e.Points.Add(pts[i]);
            VectorAnchor anc;
            anc.Position = pts[i];
            e.Anchors.Add(anc);
        }
        // Close top left symmetry point
        TEVector2 tl(0.32f, 0.34f);
        e.Points.Add(tl);
        VectorAnchor ancTl;
        ancTl.Position = tl;
        e.Anchors.Add(ancTl);
        shield.Elements.Add(e);
        m_PartPresets.Add(shield);
    }
    {
        VectorPartPreset arrow;
        arrow.Name = "Arrow";
        arrow.Category = "Icon";
        VectorElement e;
        e.Type = VectorShapeType::Pen;
        e.Name = "Arrow";
        e.Closed = true;
        e.FillColor = TEVector4(0.22f, 0.74f, 0.97f, 1.0f);
        e.StrokeColor = TEVector4(0.08f, 0.24f, 0.36f, 1.0f);
        e.StrokeThickness = 2.0f;
        TEVector2 pts[7] = {TEVector2(0.30f, 0.44f), TEVector2(0.52f, 0.44f), TEVector2(0.52f, 0.34f),
                            TEVector2(0.72f, 0.50f), TEVector2(0.52f, 0.66f), TEVector2(0.52f, 0.56f),
                            TEVector2(0.30f, 0.56f)};
        for (int i = 0; i < 7; ++i)
        {
            e.Points.Add(pts[i]);
            VectorAnchor anc;
            anc.Position = pts[i];
            e.Anchors.Add(anc);
        }
        arrow.Elements.Add(e);
        m_PartPresets.Add(arrow);
    }

    SaveUndoState();
}

SpriteMode::~SpriteMode() {}

void SpriteMode::SwitchSubmode(int newIdx)
{
    if (newIdx < 0 || newIdx >= (int)m_Submodes.Size() || m_ActiveSubmodeIndex == newIdx)
        return;

    if (m_ActiveSubmodeIndex >= 0 && m_ActiveSubmodeIndex < (int)m_Submodes.Size())
    {
        m_Submodes[m_ActiveSubmodeIndex]->OnExit(this);
    }
    m_ActiveSubmodeIndex = newIdx;
    m_Submodes[m_ActiveSubmodeIndex]->OnEnter(this);
}

void SpriteMode::OnEnter()
{
    LoadPartPresetsFromIni();
    if (m_ActiveSubmodeIndex >= 0 && m_ActiveSubmodeIndex < (int)m_Submodes.Size())
    {
        m_Submodes[m_ActiveSubmodeIndex]->OnEnter(this);
    }
}

void SpriteMode::SavePartPresetsToIni() const
{
    TEFileSystem::CreateDirectories("Config");
    TEString out;
    int savedIdx = 0;
    for (int i = 0; i < m_PartPresets.Num(); ++i)
    {
        const auto &p = m_PartPresets[i];
        if (p.Category == "Basic")
            continue; // Built-in defaults are always seeded in code

        out += "[Preset_" + TEString::FromInt(savedIdx++) + "]\n";
        out += "Name=" + p.Name + "\n";
        out += "Category=" + p.Category + "\n";
        out += "ElemCount=" + TEString::FromInt(p.Elements.Num()) + "\n";
        for (int ei = 0; ei < p.Elements.Num(); ++ei)
        {
            const auto &e = p.Elements[ei];
            TEString pref = "Elem" + TEString::FromInt(ei) + "_";
            out += pref + "Type=" + TEString::FromInt(TECast<int>(e.Type)) + "\n";
            out += pref + "Name=" + e.Name + "\n";
            out += pref + "Closed=" + TEString::FromInt(e.Closed ? 1 : 0) + "\n";
            out += pref + "Sides=" + TEString::FromInt(e.PolygonSides) + "\n";
            out += pref + "Radius=" + TEString::FromFloat(e.Radius) + "\n";
            out += pref + "Rot=" + TEString::FromFloat(e.RotationDeg) + "\n";
            out += pref + "Opacity=" + TEString::FromFloat(e.Opacity) + "\n";
            out += pref + "Fill=" + TEString::FromFloat(e.FillColor.x) + "," + TEString::FromFloat(e.FillColor.y) +
                   "," + TEString::FromFloat(e.FillColor.z) + "," + TEString::FromFloat(e.FillColor.w) + "\n";
            out += pref + "Stroke=" + TEString::FromFloat(e.StrokeColor.x) + "," +
                   TEString::FromFloat(e.StrokeColor.y) + "," + TEString::FromFloat(e.StrokeColor.z) + "," +
                   TEString::FromFloat(e.StrokeColor.w) + "\n";
            out += pref + "Thick=" + TEString::FromFloat(e.StrokeThickness) + "\n";
            out += pref + "Round=" + TEString::FromFloat(e.FillRounding) + "\n";
            out += pref + "Bool=" + TEString::FromInt(TECast<int>(e.BooleanOp)) + "\n";
            out += pref + "FillMode=" + TEString::FromInt(TECast<int>(e.FillMode)) + "\n";
            out += pref + "GradEnd=" + TEString::FromFloat(e.GradientEndColor.x) + "," +
                   TEString::FromFloat(e.GradientEndColor.y) + "," + TEString::FromFloat(e.GradientEndColor.z) + "," +
                   TEString::FromFloat(e.GradientEndColor.w) + "\n";

            TEString pts;
            for (int pi = 0; pi < e.Points.Num(); ++pi)
            {
                if (pi > 0)
                    pts += ";";
                pts += TEString::FromFloat(e.Points[pi].x) + "," + TEString::FromFloat(e.Points[pi].y);
            }
            out += pref + "Pts=" + pts + "\n";

            TEString ancs;
            for (int ai = 0; ai < e.Anchors.Num(); ++ai)
            {
                const auto &a = e.Anchors[ai];
                if (ai > 0)
                    ancs += ";";
                ancs += TEString::FromFloat(a.Position.x) + "," + TEString::FromFloat(a.Position.y) + "," +
                        TEString::FromFloat(a.HandleIn.x) + "," + TEString::FromFloat(a.HandleIn.y) + "," +
                        TEString::FromFloat(a.HandleOut.x) + "," + TEString::FromFloat(a.HandleOut.y) + "," +
                        TEString::FromInt(a.Smooth ? 1 : 0);
            }
            out += pref + "Anchors=" + ancs + "\n";
        }
        out += "\n";
    }
    TEFileSystem::WriteAllText("Config/SpritePartPresets.ini", out);
}

void SpriteMode::LoadPartPresetsFromIni()
{
    const TEString path = "Config/SpritePartPresets.ini";
    if (!TEFileSystem::Exists(path))
        return;

    auto SplitBy = [](const TEString &s, char delim) -> TEArray<TEString>
    {
        TEArray<TEString> out;
        if (s.IsEmpty())
            return out;
        int start = 0;
        for (int i = 0; i <= TECast<int>(s.Length()); ++i)
        {
            if (i == TECast<int>(s.Length()) || s[i] == delim)
            {
                out.Add(s.Substr(start, i - start));
                start = i + 1;
            }
        }
        return out;
    };

    auto ParseVec4 = [&](const TEString &v, const TEVector4 &fallback) -> TEVector4
    {
        auto parts = SplitBy(v, ',');
        if (parts.Num() < 4)
            return fallback;
        return TEVector4(parts[0].ToFloat(), parts[1].ToFloat(), parts[2].ToFloat(), parts[3].ToFloat());
    };

    // Strip any previously loaded custom presets before reloading
    for (int i = m_PartPresets.Num() - 1; i >= 0; --i)
    {
        if (m_PartPresets[i].Category != "Basic")
            m_PartPresets.RemoveAt(i);
    }

    VectorPartPreset current;
    bool hasPreset = false;
    auto Flush = [&]()
    {
        if (hasPreset && !current.Elements.IsEmpty())
            m_PartPresets.Add(current);
        current = VectorPartPreset();
        hasPreset = false;
    };

    TEFileSystem::ForEachLine(path,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = rawLine.Trim();
                                  if (line.IsEmpty() || line[0] == ';' || line[0] == '#')
                                      return true;

                                  if (line[0] == '[' && line[line.Length() - 1] == ']')
                                  {
                                      Flush();
                                      hasPreset = true;
                                      return true;
                                  }

                                  if (!hasPreset)
                                      return true;

                                  int eq = TECast<int>(line.Find("="));
                                  if (eq <= 0)
                                      return true;
                                  TEString key = line.Substr(0, eq).Trim();
                                  TEString val = line.Substr(eq + 1).Trim();

                                  if (key == "Name")
                                      current.Name = val;
                                  else if (key == "Category")
                                      current.Category = val.IsEmpty() ? TEString("Custom") : val;
                                  else if (key == "ElemCount")
                                  {
                                      int cnt = Clamp(val.ToInt(), 0, 256);
                                      current.Elements.Resize(cnt);
                                  }
                                  else if (key.StartsWith("Elem"))
                                  {
                                      int us = TECast<int>(key.Find("_"));
                                      if (us > 4)
                                      {
                                          int ei = key.Substr(4, us - 4).ToInt();
                                          TEString field = key.Substr(us + 1);
                                          if (ei >= 0 && ei < current.Elements.Num())
                                          {
                                              auto &e = current.Elements[ei];
                                              if (field == "Type")
                                                  e.Type = TECast<VectorShapeType>(val.ToInt());
                                              else if (field == "Name")
                                                  e.Name = val;
                                              else if (field == "Closed")
                                                  e.Closed = (val.ToInt() != 0);
                                              else if (field == "Sides")
                                                  e.PolygonSides = Clamp(val.ToInt(), 3, 24);
                                              else if (field == "Radius")
                                                  e.Radius = val.ToFloat();
                                              else if (field == "Rot")
                                                  e.RotationDeg = val.ToFloat();
                                              else if (field == "Opacity")
                                                  e.Opacity = Clamp(val.ToFloat(), 0.0f, 1.0f);
                                              else if (field == "Fill")
                                                  e.FillColor = ParseVec4(val, e.FillColor);
                                              else if (field == "Stroke")
                                                  e.StrokeColor = ParseVec4(val, e.StrokeColor);
                                              else if (field == "Thick")
                                                  e.StrokeThickness = val.ToFloat();
                                              else if (field == "Round")
                                              {
                                                  e.FillRounding = val.ToFloat();
                                                  e.StrokeRounding = e.FillRounding;
                                              }
                                              else if (field == "Bool")
                                              {
                                                  e.BooleanOp = TECast<VectorBooleanOp>(val.ToInt());
                                                  e.Subtract = (e.BooleanOp == VectorBooleanOp::Subtract);
                                              }
                                              else if (field == "FillMode")
                                                  e.FillMode = TECast<VectorFillMode>(val.ToInt());
                                              else if (field == "GradEnd")
                                                  e.GradientEndColor = ParseVec4(val, e.GradientEndColor);
                                              else if (field == "Pts" && !val.IsEmpty())
                                              {
                                                  auto pairs = SplitBy(val, ';');
                                                  for (const auto &pr : pairs)
                                                  {
                                                      auto xy = SplitBy(pr, ',');
                                                      if (xy.Num() >= 2)
                                                          e.Points.Add(TEVector2(xy[0].ToFloat(), xy[1].ToFloat()));
                                                  }
                                              }
                                              else if (field == "Anchors" && !val.IsEmpty())
                                              {
                                                  auto items = SplitBy(val, ';');
                                                  for (const auto &it : items)
                                                  {
                                                      auto f = SplitBy(it, ',');
                                                      if (f.Num() >= 7)
                                                      {
                                                          VectorAnchor a;
                                                          a.Position = TEVector2(f[0].ToFloat(), f[1].ToFloat());
                                                          a.HandleIn = TEVector2(f[2].ToFloat(), f[3].ToFloat());
                                                          a.HandleOut = TEVector2(f[4].ToFloat(), f[5].ToFloat());
                                                          a.Smooth = (f[6].ToInt() != 0);
                                                          e.Anchors.Add(a);
                                                      }
                                                  }
                                              }
                                          }
                                      }
                                  }
                                  return true;
                              });

    Flush();
}

void SpriteMode::OnUpdate(float dt)
{
    if (m_ActiveSubmodeIndex >= 0 && m_ActiveSubmodeIndex < (int)m_Submodes.Size())
    {
        m_Submodes[m_ActiveSubmodeIndex]->OnUpdate(dt, this);
    }

    if (m_ExportLayer && m_ExportLayer->IsOpen())
    {
        m_ExportLayer->OnUpdate(Timestep(dt));
    }
}

void SpriteMode::OnTimeGUIRender()
{
    TimeGUI::PushStyleVar(TimeGUIStyleVar_WindowPadding, TEVector2(8, 8));
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 6.0f);
    TimeGUI::PushStyleVar(TimeGUIStyleVar_ItemSpacing, TEVector2(8, 8));

    TimeGUI::SetNextWindowDockID(TimeGUI::GetID("MyDockSpace"), TimeGUICond_Always);
    TimeGUI::Begin("Sprite Studio", nullptr, TimeGUIWindowFlags_NoCollapse | TimeGUIWindowFlags_NoMove);

    // ── Top Submode Navigation Header ──────────────────────────────────────────
    TimeGUI::BeginChild("##SubmodeNavHeader", TEVector2(0, 38), false, TimeGUIWindowFlags_NoScrollbar);

    TEVector4 activeCol(0.20f, 0.45f, 0.85f, 1.0f);
    TEVector4 inactiveCol(0.18f, 0.18f, 0.22f, 1.0f);

    for (int i = 0; i < m_Submodes.Num(); i++)
    {
        const auto &submode = m_Submodes[i];
        if (!submode)
            continue;

        bool isActive = (m_ActiveSubmodeIndex == i);
        const char *iconKey = (i == 0) ? SpriteIcons::SubPixel : (i == 1 ? SpriteIcons::SubVector : SpriteIcons::SubCode);
        if (SpriteGizmoHelper::DrawHighlightButton(submode->GetName(), TEVector2(146, 30), isActive, iconKey))
        {
            SwitchSubmode(i);
        }
        TimeGUI::SameLine();
    }

    // Right-aligned Export Action
    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 140);
    if (EditorUtils::SuccessIconButton("Export PNG", SpriteIcons::Package, TEVector2(124, 30)))
    {
        if (m_ExportLayer)
            m_ExportLayer->Open(this);
    }

    TimeGUI::EndChild();
    TimeGUI::Separator();

    // ── Render Active Submode ──────────────────────────────────────────────────
    if (m_ActiveSubmodeIndex >= 0 && m_ActiveSubmodeIndex < m_Submodes.Num())
    {
        m_Submodes[m_ActiveSubmodeIndex]->OnTimeGUIRender(nullptr, this);
    }

    // ── Render Export Popup Modal Layer ───────────────────────────────────────
    if (m_ExportLayer && m_ExportLayer->IsOpen())
    {
        m_ExportLayer->OnTimeGUIRender();
    }

    TimeGUI::End();
    TimeGUI::PopStyleVar(3);
}

void SpriteMode::OnExit()
{
    if (m_ActiveSubmodeIndex >= 0 && m_ActiveSubmodeIndex < m_Submodes.Num())
    {
        m_Submodes[m_ActiveSubmodeIndex]->OnExit(this);
    }
}

bool SpriteMode::OnShortcut(const TEString &shortcutId)
{
    if (shortcutId == "Editor_Undo")
    {
        Undo();
        return true;
    }
    if (shortcutId == "Editor_Redo")
    {
        Redo();
        return true;
    }

    if (m_ActiveSubmodeIndex >= 0 && m_ActiveSubmodeIndex < m_Submodes.Num())
    {
        return m_Submodes[m_ActiveSubmodeIndex]->OnShortcut(shortcutId, this);
    }
    return false;
}

void SpriteMode::AddColorToHistory(TEVector4 color)
{
    if (color.w < 0.001f)
        return;
    m_ColorHistory.RemoveBy(
        [&](const TEVector4 &c)
        {
            return Abs(c.x - color.x) < 0.001f && Abs(c.y - color.y) < 0.001f && Abs(c.z - color.z) < 0.001f &&
                   Abs(c.w - color.w) < 0.001f;
        });
    m_ColorHistory.Insert(0, color);
    if (m_ColorHistory.Num() > 16)
        m_ColorHistory.RemoveAt(m_ColorHistory.Num() - 1);
}

void SpriteMode::SaveUndoState()
{
    if (m_IsUndoingRedoing)
        return;

    m_RedoStack.Clear();

    SpriteModeState state;
    state.VectorElements = m_VectorElements;
    state.VectorFrames = m_VectorFrames;
    state.ActiveVectorFrameIndex = m_ActiveVectorFrameIndex;
    state.PixelFrames = m_PixelFrames;
    state.ActiveFrameIndex = m_ActiveFrameIndex;
    state.ActiveLayerIndex = m_ActiveLayerIndex;
    state.PixelGridWidth = m_PixelGridWidth;
    state.PixelGridHeight = m_PixelGridHeight;

    m_UndoStack.Add(state);
    if (m_UndoStack.Num() > 50)
        m_UndoStack.RemoveAt(0);
}

void SpriteMode::Undo()
{
    if (m_UndoStack.Num() <= 1)
        return;

    m_IsUndoingRedoing = true;
    m_RedoStack.Add(m_UndoStack.Last());
    m_UndoStack.RemoveAt(m_UndoStack.Num() - 1);

    auto &state = m_UndoStack.Last();
    m_VectorElements = state.VectorElements;
    m_VectorFrames = state.VectorFrames;
    m_ActiveVectorFrameIndex = state.ActiveVectorFrameIndex;
    m_PixelFrames = state.PixelFrames;
    m_ActiveFrameIndex = state.ActiveFrameIndex;
    m_ActiveLayerIndex = state.ActiveLayerIndex;
    m_PixelGridWidth = Max(4, state.PixelGridWidth);
    m_PixelGridHeight = Max(4, state.PixelGridHeight);

    m_SelectedElementIdx = -1;
    m_PreviewDirty = true;
    m_IsUndoingRedoing = false;
}

void SpriteMode::Redo()
{
    if (m_RedoStack.IsEmpty())
        return;

    m_IsUndoingRedoing = true;
    auto state = m_RedoStack.Last();
    m_RedoStack.RemoveAt(m_RedoStack.Num() - 1);
    m_UndoStack.Add(state);

    m_VectorElements = state.VectorElements;
    m_VectorFrames = state.VectorFrames;
    m_ActiveVectorFrameIndex = state.ActiveVectorFrameIndex;
    m_PixelFrames = state.PixelFrames;
    m_ActiveFrameIndex = state.ActiveFrameIndex;
    m_ActiveLayerIndex = state.ActiveLayerIndex;
    m_PixelGridWidth = Max(4, state.PixelGridWidth);
    m_PixelGridHeight = Max(4, state.PixelGridHeight);

    m_SelectedElementIdx = -1;
    m_PreviewDirty = true;
    m_IsUndoingRedoing = false;
}

void SpriteMode::RefreshPreview() {}

void SpriteMode::PerformExport() {}

static float Cross2D(const TEVector2 &a, const TEVector2 &b, const TEVector2 &c)
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

static bool PointInTri2D(const TEVector2 &p, const TEVector2 &a, const TEVector2 &b, const TEVector2 &c)
{
    float d1 = Cross2D(a, b, p);
    float d2 = Cross2D(b, c, p);
    float d3 = Cross2D(c, a, p);
    bool hasNeg = (d1 < -1e-4f) || (d2 < -1e-4f) || (d3 < -1e-4f);
    bool hasPos = (d1 > 1e-4f) || (d2 > 1e-4f) || (d3 > 1e-4f);
    return !(hasNeg && hasPos);
}

/// Ear-clipping triangulator for arbitrary simple concave OR convex polygons (handles CW & CCW).
static void FillConcavePolygon(TimeGUI::TimeGUIDrawList &dl, const TEArray<TEVector2> &pts, unsigned int col)
{
    int n = TECast<int>(pts.Num());
    if (n < 3)
        return;
    if (n == 3)
    {
        dl.AddTriangleFilled(pts[0], pts[1], pts[2], col);
        return;
    }

    // Build index list excluding consecutive duplicate vertices
    TEArray<int> indices;
    indices.Reserve(n);
    for (int i = 0; i < n; ++i)
    {
        const auto &cur = pts[i];
        const auto &nxt = pts[(i + 1) % n];
        if (Hypot(nxt.x - cur.x, nxt.y - cur.y) > 0.05f)
            indices.Add(i);
    }
    if (indices.Num() < 3)
        return;

    // Ensure positive signed area (CCW in math coords; handle both screen orientations)
    float area2 = 0.0f;
    for (size_t i = 0; i < indices.Num(); ++i)
    {
        const auto &p0 = pts[indices[i]];
        const auto &p1 = pts[indices[(i + 1) % indices.Num()]];
        area2 += (p0.x * p1.y - p1.x * p0.y);
    }
    float sign = (area2 >= 0.0f) ? 1.0f : -1.0f;

    int guard = TECast<int>(indices.Num()) * TECast<int>(indices.Num()) + 16;
    while (indices.Num() > 3 && guard-- > 0)
    {
        bool clipped = false;
        int m = TECast<int>(indices.Num());
        for (int i = 0; i < m; ++i)
        {
            int iPrev = indices[(i + m - 1) % m];
            int iCurr = indices[i];
            int iNext = indices[(i + 1) % m];
            const TEVector2 &a = pts[iPrev];
            const TEVector2 &b = pts[iCurr];
            const TEVector2 &c = pts[iNext];

            // Must be a convex corner relative to polygon winding
            if (Cross2D(a, b, c) * sign <= 1e-4f)
                continue;

            bool containsOther = false;
            for (int j = 0; j < m; ++j)
            {
                int iTest = indices[j];
                if (iTest == iPrev || iTest == iCurr || iTest == iNext)
                    continue;
                if (PointInTri2D(pts[iTest], a, b, c))
                {
                    containsOther = true;
                    break;
                }
            }
            if (!containsOther)
            {
                dl.AddTriangleFilled(a, b, c, col);
                indices.RemoveAt(i);
                clipped = true;
                break;
            }
        }
        if (!clipped)
            break;
    }

    if (indices.Num() == 3)
        dl.AddTriangleFilled(pts[indices[0]], pts[indices[1]], pts[indices[2]], col);
}

static TEVector2 RotatePointAround(const TEVector2 &p, const TEVector2 &pivot, float deg)
{
    if (Abs(deg) < 0.01f)
        return p;
    float rad = deg * (3.14159265f / 180.0f);
    float c = Cos(rad);
    float s = Sin(rad);
    float dx = p.x - pivot.x;
    float dy = p.y - pivot.y;
    return TEVector2(pivot.x + dx * c - dy * s, pivot.y + dx * s + dy * c);
}

static void BuildElementScreenPolyline(const VectorElement &elem, const TEVector2 &origin, const TEVector2 &cellSize,
                                       float zoom, const TEVector2 &pan, const TEVector2 &offsetNorm,
                                       TEArray<TEVector2> &outPts, bool &outClosed)
{
    outPts.Clear();
    outClosed = elem.Closed;

    auto ToScreen = [&](const TEVector2 &norm) -> TEVector2
    {
        return TEVector2(origin.x + ((norm.x + offsetNorm.x) * cellSize.x + pan.x) * zoom,
                         origin.y + ((norm.y + offsetNorm.y) * cellSize.y + pan.y) * zoom);
    };

    // 1. Anchors take priority (Cubic Bezier editable paths)
    if (!elem.Anchors.IsEmpty())
    {
        int n = elem.Anchors.Num();
        if (n == 1)
        {
            outPts.Add(ToScreen(elem.Anchors[0].Position));
            return;
        }
        int segCount = elem.Closed ? n : (n - 1);
        constexpr int samplesPerSeg = 16;
        for (int i = 0; i < segCount; ++i)
        {
            const auto &a0 = elem.Anchors[i];
            const auto &a1 = elem.Anchors[(i + 1) % n];
            TEVector2 p0 = a0.Position;
            TEVector2 p1(a0.Position.x + a0.HandleOut.x, a0.Position.y + a0.HandleOut.y);
            TEVector2 p2(a1.Position.x + a1.HandleIn.x, a1.Position.y + a1.HandleIn.y);
            TEVector2 p3 = a1.Position;

            bool straight = (Abs(a0.HandleOut.x) < 1e-4f && Abs(a0.HandleOut.y) < 1e-4f && Abs(a1.HandleIn.x) < 1e-4f &&
                             Abs(a1.HandleIn.y) < 1e-4f);
            if (straight)
            {
                if (i == 0)
                    outPts.Add(ToScreen(p0));
                outPts.Add(ToScreen(p3));
            }
            else
            {
                for (int s = (i == 0 ? 0 : 1); s <= samplesPerSeg; ++s)
                {
                    float t = TECast<float>(s) / TECast<float>(samplesPerSeg);
                    outPts.Add(ToScreen(SpriteGizmoHelper::EvalCubicBezier(p0, p1, p2, p3, t)));
                }
            }
        }
        return;
    }

    // 2. Quadratic Curve / Arc (3 points: start, control, end)
    if (elem.Type == VectorShapeType::CurveArc && elem.Points.Num() >= 3)
    {
        outClosed = false;
        constexpr int samples = 24;
        for (int s = 0; s <= samples; ++s)
        {
            float t = TECast<float>(s) / TECast<float>(samples);
            outPts.Add(ToScreen(SpriteGizmoHelper::EvalQuadBezier(elem.Points[0], elem.Points[1], elem.Points[2], t)));
        }
        return;
    }

    // 3. Regular Polygon
    if (elem.Type == VectorShapeType::Polygon && !elem.Points.IsEmpty())
    {
        outClosed = true;
        int sides = Clamp(elem.PolygonSides, 3, 24);
        TEVector2 center = elem.Points[0];
        float r = Max(0.005f, elem.Radius);
        const float pi = 3.14159265f;
        for (int i = 0; i < sides; ++i)
        {
            float a =
                -pi * 0.5f + (2.0f * pi * TECast<float>(i)) / TECast<float>(sides) + elem.RotationDeg * (pi / 180.0f);
            outPts.Add(ToScreen(TEVector2(center.x + Cos(a) * r, center.y + Sin(a) * r)));
        }
        return;
    }

    // 4. Fallback raw points
    for (const auto &pt : elem.Points)
        outPts.Add(ToScreen(pt));
}

void SpriteMode::RenderVectorShapes(TimeGUI::TimeGUIDrawList dl, TEVector2 origin, TEVector2 cellSize, float zoom,
                                    TEVector2 pan, int hoveredIdx, int selectedIdx, int frameIndex, int onlyGroupIdx)
{
    const VectorFrame *frame = nullptr;
    const TEArray<VectorElement> *elementsToDraw = &m_VectorElements;
    int idx = (frameIndex >= 0) ? frameIndex : m_ActiveVectorFrameIndex;
    if (idx >= 0 && idx < m_VectorFrames.Num())
    {
        frame = &m_VectorFrames[idx];
        elementsToDraw = &frame->Elements;
    }

    if (!elementsToDraw)
        return;

    auto DrawSingleShapePass = [&](const VectorElement &elem, const TEVector2 &offNorm, bool isShadow)
    {
        float alphaMul = Clamp(elem.Opacity, 0.0f, 1.0f);
        TEVector4 fColVec = isShadow ? elem.ShadowColor : elem.FillColor;
        TEVector4 sColVec =
            isShadow ? TEVector4(elem.ShadowColor.x, elem.ShadowColor.y, elem.ShadowColor.z, elem.ShadowColor.w * 0.5f)
                     : elem.StrokeColor;
        fColVec.w *= alphaMul;
        sColVec.w *= alphaMul;

        bool isCutout = (!isShadow && (elem.Subtract || elem.BooleanOp == VectorBooleanOp::Subtract));
        if (isCutout)
        {
            // Cutout preview uses dark background mask tint + cyan dashed indicator
            fColVec = TEVector4(0.08f, 0.08f, 0.11f, 0.85f);
            sColVec = TEVector4(0.22f, 0.74f, 0.97f, 0.95f);
        }

        unsigned int fillCol = TimeGUI::ColorConvertFloat4ToU32(fColVec);
        unsigned int strokeCol = TimeGUI::ColorConvertFloat4ToU32(sColVec);
        float strokeW = Max(0.0f, elem.StrokeThickness * zoom);

        auto ToScreen = [&](const TEVector2 &norm) -> TEVector2
        {
            return TEVector2(origin.x + ((norm.x + offNorm.x) * cellSize.x + pan.x) * zoom,
                             origin.y + ((norm.y + offNorm.y) * cellSize.y + pan.y) * zoom);
        };

        auto DrawFilledWithMode = [&](const TEVector2 &bMin, const TEVector2 &bMax, float rounding)
        {
            if (fColVec.w <= 0.001f)
                return;
            if (!isShadow && !isCutout && elem.FillMode == VectorFillMode::LinearGradient)
            {
                const int bands = 12;
                TEVector4 endVec = elem.GradientEndColor;
                endVec.w *= alphaMul;
                for (int b = 0; b < bands; ++b)
                {
                    float t = TECast<float>(b) / TECast<float>(bands - 1);
                    TEVector4 mix(fColVec.x + (endVec.x - fColVec.x) * t, fColVec.y + (endVec.y - fColVec.y) * t,
                                  fColVec.z + (endVec.z - fColVec.z) * t, fColVec.w + (endVec.w - fColVec.w) * t);
                    float y0 = bMin.y + (bMax.y - bMin.y) * (TECast<float>(b) / TECast<float>(bands));
                    float y1 = bMin.y + (bMax.y - bMin.y) * (TECast<float>(b + 1) / TECast<float>(bands));
                    dl.AddRectFilled(TEVector2(bMin.x, y0), TEVector2(bMax.x, y1),
                                     TimeGUI::ColorConvertFloat4ToU32(mix),
                                     (b == 0 || b == bands - 1) ? rounding : 0.0f);
                }
            }
            else if (!isShadow && !isCutout && elem.FillMode == VectorFillMode::RadialGradient)
            {
                const int rings = 10;
                TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
                float maxR = Min(Abs(bMax.x - bMin.x), Abs(bMax.y - bMin.y)) * 0.5f;
                TEVector4 endVec = elem.GradientEndColor;
                endVec.w *= alphaMul;
                for (int r = rings; r >= 1; --r)
                {
                    float t = TECast<float>(r) / TECast<float>(rings);
                    TEVector4 mix(fColVec.x + (endVec.x - fColVec.x) * t, fColVec.y + (endVec.y - fColVec.y) * t,
                                  fColVec.z + (endVec.z - fColVec.z) * t, fColVec.w + (endVec.w - fColVec.w) * t);
                    dl.AddCircleFilled(center, maxR * t, TimeGUI::ColorConvertFloat4ToU32(mix), 32);
                }
            }
            else
            {
                dl.AddRectFilled(bMin, bMax, fillCol, rounding);
            }
        };

        // If element has edited Anchors (from Node Edit / Bezier Pen / Add Vertex), draw the anchor path!
        if (!elem.Anchors.IsEmpty())
        {
            TEArray<TEVector2> screenPts;
            bool closed = false;
            BuildElementScreenPolyline(elem, origin, cellSize, zoom, pan, offNorm, screenPts, closed);
            if (closed && fColVec.w > 0.001f && screenPts.Num() >= 3)
            {
                FillConcavePolygon(dl, screenPts, fillCol);
            }
            if (strokeW > 0.0f && screenPts.Num() >= 2)
            {
                dl.AddPolyline(screenPts.GetData(), screenPts.Num(), strokeCol, closed ? 1 : 0, strokeW);
            }
            return;
        }

        if (elem.Type == VectorShapeType::Rectangle && elem.Points.Num() >= 2)
        {
            TEVector2 p1 = ToScreen(elem.Points[0]);
            TEVector2 p2 = ToScreen(elem.Points[1]);
            TEVector2 bMin(Min(p1.x, p2.x), Min(p1.y, p2.y));
            TEVector2 bMax(Max(p1.x, p2.x), Max(p1.y, p2.y));
            if (Abs(elem.RotationDeg) > 0.01f)
            {
                TEVector2 center((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f);
                float hw = (bMax.x - bMin.x) * 0.5f;
                float hh = (bMax.y - bMin.y) * 0.5f;
                float rFill = Clamp(elem.FillRounding * zoom, 0.0f, Min(hw, hh));
                float rStroke = Clamp(elem.StrokeRounding * zoom, 0.0f, Min(hw, hh));

                auto BuildRoundedRectPts = [&](float r, TEArray<TEVector2> &outPts)
                {
                    outPts.Clear();
                    if (r < 0.5f)
                    {
                        outPts.Add(RotatePointAround(TEVector2(bMin.x, bMin.y), center, elem.RotationDeg));
                        outPts.Add(RotatePointAround(TEVector2(bMax.x, bMin.y), center, elem.RotationDeg));
                        outPts.Add(RotatePointAround(TEVector2(bMax.x, bMax.y), center, elem.RotationDeg));
                        outPts.Add(RotatePointAround(TEVector2(bMin.x, bMax.y), center, elem.RotationDeg));
                        return;
                    }
                    constexpr int segs = 6;
                    const float pi = 3.14159265f;
                    TEVector2 cornerCenters[4] = {
                        TEVector2(bMax.x - r, bMin.y + r), // TR
                        TEVector2(bMax.x - r, bMax.y - r), // BR
                        TEVector2(bMin.x + r, bMax.y - r), // BL
                        TEVector2(bMin.x + r, bMin.y + r)  // TL
                    };
                    float startAngles[4] = {-pi * 0.5f, 0.0f, pi * 0.5f, pi};
                    for (int c = 0; c < 4; ++c)
                    {
                        for (int s = 0; s <= segs; ++s)
                        {
                            float a = startAngles[c] + (pi * 0.5f) * (TECast<float>(s) / TECast<float>(segs));
                            TEVector2 p(cornerCenters[c].x + Cos(a) * r, cornerCenters[c].y + Sin(a) * r);
                            outPts.Add(RotatePointAround(p, center, elem.RotationDeg));
                        }
                    }
                };

                if (fColVec.w > 0.001f)
                {
                    TEArray<TEVector2> fillPts;
                    BuildRoundedRectPts(rFill, fillPts);
                    dl.AddConvexPolyFilled(fillPts.GetData(), fillPts.Num(), fillCol);
                }
                if (strokeW > 0.0f)
                {
                    TEArray<TEVector2> strokePts;
                    BuildRoundedRectPts(rStroke, strokePts);
                    dl.AddPolyline(strokePts.GetData(), strokePts.Num(), strokeCol, 1, strokeW);
                }
            }
            else
            {
                DrawFilledWithMode(bMin, bMax, elem.FillRounding * zoom);
                if (strokeW > 0.0f)
                    dl.AddRect(bMin, bMax, strokeCol, elem.StrokeRounding * zoom, 0, strokeW);
            }
        }
        else if (elem.Type == VectorShapeType::Circle && !elem.Points.IsEmpty())
        {
            TEVector2 center = ToScreen(elem.Points[0]);
            float r = elem.Radius * cellSize.x * zoom;
            if (!isShadow && !isCutout && elem.FillMode == VectorFillMode::RadialGradient && fColVec.w > 0.001f)
            {
                const int rings = 10;
                TEVector4 endVec = elem.GradientEndColor;
                endVec.w *= alphaMul;
                for (int ri = rings; ri >= 1; --ri)
                {
                    float t = TECast<float>(ri) / TECast<float>(rings);
                    TEVector4 mix(fColVec.x + (endVec.x - fColVec.x) * t, fColVec.y + (endVec.y - fColVec.y) * t,
                                  fColVec.z + (endVec.z - fColVec.z) * t, fColVec.w + (endVec.w - fColVec.w) * t);
                    dl.AddCircleFilled(center, r * t, TimeGUI::ColorConvertFloat4ToU32(mix), 32);
                }
            }
            else if (fColVec.w > 0.001f)
            {
                dl.AddCircleFilled(center, r, fillCol, 32);
            }
            if (strokeW > 0.0f)
                dl.AddCircle(center, r, strokeCol, 32, strokeW);
        }
        else if (elem.Type == VectorShapeType::Triangle && elem.Points.Num() >= 3)
        {
            TEVector2 p1 = ToScreen(elem.Points[0]);
            TEVector2 p2 = ToScreen(elem.Points[1]);
            TEVector2 p3 = ToScreen(elem.Points[2]);
            if (fColVec.w > 0.001f)
                dl.AddTriangleFilled(p1, p2, p3, fillCol);
            if (strokeW > 0.0f)
            {
                TEVector2 triPts[4] = {p1, p2, p3, p1};
                dl.AddPolyline(triPts, 4, strokeCol, 0, strokeW);
            }
        }
        else if (elem.Type == VectorShapeType::Semicircle && !elem.Points.IsEmpty())
        {
            TEVector2 center = ToScreen(elem.Points[0]);
            float r = elem.Radius * cellSize.x * zoom;
            const int segs = 32;
            TEArray<TEVector2> arcPts;
            arcPts.Reserve(segs + 2);
            arcPts.Add(center);
            float baseRad = 3.14159265f + elem.RotationDeg * (3.14159265f / 180.0f);
            for (int s = 0; s <= segs; s++)
            {
                float a = baseRad + (3.14159265f * (float)s / (float)segs);
                arcPts.Add(TEVector2(center.x + Cos(a) * r, center.y + Sin(a) * r));
            }
            if (fColVec.w > 0.001f)
                dl.AddConvexPolyFilled(arcPts.GetData(), arcPts.Num(), fillCol);
            if (strokeW > 0.0f)
            {
                arcPts.Add(center);
                dl.AddPolyline(arcPts.GetData(), arcPts.Num(), strokeCol, 0, strokeW);
            }
        }
        else if (elem.Type == VectorShapeType::Polygon || elem.Type == VectorShapeType::CurveArc ||
                 elem.Type == VectorShapeType::Pen)
        {
            TEArray<TEVector2> screenPts;
            bool closed = false;
            BuildElementScreenPolyline(elem, origin, cellSize, zoom, pan, offNorm, screenPts, closed);
            if (closed && fColVec.w > 0.001f && screenPts.Num() >= 3)
                FillConcavePolygon(dl, screenPts, fillCol);
            if (strokeW > 0.0f && screenPts.Num() >= 2)
                dl.AddPolyline(screenPts.GetData(), screenPts.Num(), strokeCol, closed ? 1 : 0, strokeW);
        }
    };

    for (int i = 0; i < elementsToDraw->Num(); i++)
    {
        const auto &elem = (*elementsToDraw)[i];
        if (!elem.Visible)
            continue;
        if (onlyGroupIdx >= 0 && elem.GroupIndex != onlyGroupIdx)
            continue;
        if (frame && elem.GroupIndex >= 0 && elem.GroupIndex < frame->Groups.Num() &&
            !frame->Groups[elem.GroupIndex].Visible)
            continue;

        if (elem.EnableShadow)
            DrawSingleShapePass(elem, elem.ShadowOffset, true);

        DrawSingleShapePass(elem, TEVector2(0.0f, 0.0f), false);

        if (i == selectedIdx)
        {
            // Highlight subtle selected marker; full dotted box + gizmos are drawn by VectorEditorSubmode
            if (!elem.Points.IsEmpty())
            {
                TEVector2 p1 = TEVector2(origin.x + (elem.Points[0].x * cellSize.x + pan.x) * zoom,
                                         origin.y + (elem.Points[0].y * cellSize.y + pan.y) * zoom);
                dl.AddCircle(p1, 5.0f, SpriteGizmoHelper::ActiveBorderCol, 0, 2.0f);
            }
        }
    }
}

void SpriteMode::RenderPixelGrid(TimeGUI::TimeGUIDrawList dl, TEVector2 origin, TEVector2 cellSize, float zoom,
                                 TEVector2 pan, int frameIndex)
{
    int idx = (frameIndex >= 0) ? frameIndex : m_ActiveFrameIndex;
    if (idx < 0 || idx >= m_PixelFrames.Num())
        return;

    const auto &frame = m_PixelFrames[idx];
    float pixelW = cellSize.x / m_PixelGridWidth;
    float pixelH = cellSize.y / m_PixelGridHeight;

    // Composite all visible layers
    for (const auto &layer : frame.Layers)
    {
        if (!layer.Visible || layer.Pixels.Num() < TECast<int>(m_PixelGridWidth * m_PixelGridHeight))
            continue;

        for (int y = 0; y < m_PixelGridHeight; y++)
        {
            for (int x = 0; x < m_PixelGridWidth; x++)
            {
                TEVector4 col = layer.Pixels[y * m_PixelGridWidth + x];
                if (col.w > 0.001f)
                {
                    col.w *= layer.Opacity;
                    TEVector2 p1 =
                        TEVector2(origin.x + (x * pixelW + pan.x) * zoom, origin.y + (y * pixelH + pan.y) * zoom);
                    TEVector2 p2 = TEVector2(origin.x + ((x + 1) * pixelW + pan.x) * zoom,
                                             origin.y + ((y + 1) * pixelH + pan.y) * zoom);
                    dl.AddRectFilled(p1, p2, TimeGUI::ColorConvertFloat4ToU32(col));
                }
            }
        }
    }
}
