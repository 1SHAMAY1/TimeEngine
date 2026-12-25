#include "PreRequisites.h"
#include "Widgets/UINodeGraph.hpp"
#include "EngineTypes/TESet.hpp"

namespace
{
static float DistSq(const TEVector2 &a, const TEVector2 &b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

static bool CheckExecCycleDFS(const UINodeGraph &graph, uint64 current, TESet<uint64> &visiting,
                              TESet<uint64> &visited)
{
    if (visiting.Contains(current))
        return true;
    if (visited.Contains(current))
        return false;

    visiting.Add(current);
    const auto &links = graph.GetLinks();
    for (size_t i = 0; i < links.Num(); ++i)
    {
        if (links[i].IsExec && links[i].FromNodeId == current)
        {
            if (CheckExecCycleDFS(graph, links[i].ToNodeId, visiting, visited))
                return true;
        }
    }
    visiting.Remove(current);
    visited.Add(current);
    return false;
}
} // namespace

UINodeGraph::UINodeGraph(const TEString &id) : UIWidget(id) {}

void UINodeGraph::Clear()
{
    m_Nodes.Clear();
    m_Links.Clear();
    m_NextNodeId = 1;
    m_NextPinId = 1;
    m_NextLinkId = 1;
    m_SelectedNodeId = 0;
    m_HoveredNodeId = 0;
    m_DraggingNodeId = 0;
    m_ResizingNoteId = 0;
    m_IsLinking = false;
    m_DiagnosticsBanner = "";
}

uint64 UINodeGraph::AddNode(TERef<GraphNode> node)
{
    if (!node)
        return 0;
    if (node->Id == 0)
        node->Id = m_NextNodeId++;
    else if (node->Id >= m_NextNodeId)
        m_NextNodeId = node->Id + 1;

    for (size_t i = 0; i < node->Inputs.Num(); ++i)
    {
        node->Inputs[i].NodeId = node->Id;
        if (node->Inputs[i].Id == 0)
            node->Inputs[i].Id = m_NextPinId++;
        else if (node->Inputs[i].Id >= m_NextPinId)
            m_NextPinId = node->Inputs[i].Id + 1;
    }
    for (size_t i = 0; i < node->Outputs.Num(); ++i)
    {
        node->Outputs[i].NodeId = node->Id;
        if (node->Outputs[i].Id == 0)
            node->Outputs[i].Id = m_NextPinId++;
        else if (node->Outputs[i].Id >= m_NextPinId)
            m_NextPinId = node->Outputs[i].Id + 1;
    }

    uint64 id = node->Id;
    m_Nodes.Add(TEMove(node));
    return id;
}

bool UINodeGraph::RemoveNode(uint64 nodeId)
{
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->Id == nodeId)
        {
            m_Nodes.RemoveAt(i);
            PruneDanglingLinks();
            if (m_SelectedNodeId == nodeId)
                m_SelectedNodeId = 0;
            NotifyChanged();
            return true;
        }
    }
    return false;
}

GraphPin UINodeGraph::AddPin(GraphNode &node, const TEString &name, const TEString &typeName, ENodePinKind kind,
                             ENodePinDir dir, const TEString &inlineDefault, bool editableInline)
{
    GraphPin pin;
    pin.Id = m_NextPinId++;
    pin.NodeId = node.Id;
    pin.Name = name;
    pin.TypeName = typeName;
    pin.Kind = kind;
    pin.Dir = dir;
    pin.Color = GetPinColorForType(typeName, kind);
    pin.InlineDefaultValue = inlineDefault;
    pin.EditableInline = editableInline;
    if (dir == ENodePinDir::Input)
        node.Inputs.Add(pin);
    else
        node.Outputs.Add(pin);
    return pin;
}

bool UINodeGraph::CanConnectPins(uint64 fromNodeId, uint64 fromPinId, uint64 toNodeId, uint64 toPinId,
                                 TEString *outReason) const
{
    if (fromNodeId == toNodeId)
    {
        if (outReason)
            *outReason = "Cannot connect a node to itself.";
        return false;
    }

    const GraphPin *a = FindPin(fromNodeId, fromPinId);
    const GraphPin *b = FindPin(toNodeId, toPinId);
    if (!a || !b)
    {
        if (outReason)
            *outReason = "Pin not found.";
        return false;
    }

    if (a->Dir != ENodePinDir::Output || b->Dir != ENodePinDir::Input)
    {
        if (outReason)
            *outReason = "Pins must connect Output -> Input.";
        return false;
    }

    if (a->Kind != b->Kind)
    {
        if (outReason)
            *outReason = "Cannot connect Exec pin to Data pin.";
        return false;
    }

    // Prevent duplicate link
    for (size_t i = 0; i < m_Links.Num(); ++i)
    {
        if (m_Links[i].FromNodeId == fromNodeId && m_Links[i].FromPinId == fromPinId &&
            m_Links[i].ToNodeId == toNodeId && m_Links[i].ToPinId == toPinId)
        {
            if (outReason)
                *outReason = "Link already exists.";
            return false;
        }
    }

    return true;
}

bool UINodeGraph::AddLink(uint64 fromNodeId, uint64 fromPinId, uint64 toNodeId, uint64 toPinId, TEString *outReason)
{
    if (!CanConnectPins(fromNodeId, fromPinId, toNodeId, toPinId, outReason))
        return false;

    const GraphPin *fromPin = FindPin(fromNodeId, fromPinId);
    const bool isExec = fromPin && (fromPin->Kind == ENodePinKind::Exec);

    // For Exec outputs and Data inputs, replace any prior link on that single-connection side.
    for (int32 i = static_cast<int32>(m_Links.Num()) - 1; i >= 0; --i)
    {
        const GraphLink &l = m_Links[static_cast<size_t>(i)];
        if (isExec && l.FromNodeId == fromNodeId && l.FromPinId == fromPinId)
            m_Links.RemoveAt(static_cast<size_t>(i));
        else if (!isExec && l.ToNodeId == toNodeId && l.ToPinId == toPinId)
            m_Links.RemoveAt(static_cast<size_t>(i));
    }

    GraphLink link;
    link.Id = m_NextLinkId++;
    link.FromNodeId = fromNodeId;
    link.FromPinId = fromPinId;
    link.ToNodeId = toNodeId;
    link.ToPinId = toPinId;
    link.IsExec = isExec;
    m_Links.Add(link);
    return true;
}

bool UINodeGraph::RemoveLink(uint64 linkId)
{
    for (size_t i = 0; i < m_Links.Num(); ++i)
    {
        if (m_Links[i].Id == linkId)
        {
            m_Links.RemoveAt(i);
            NotifyChanged();
            return true;
        }
    }
    return false;
}

size_t UINodeGraph::PruneDanglingLinks()
{
    size_t removed = 0;
    for (int32 i = static_cast<int32>(m_Links.Num()) - 1; i >= 0; --i)
    {
        const GraphLink &l = m_Links[static_cast<size_t>(i)];
        if (!FindPin(l.FromNodeId, l.FromPinId) || !FindPin(l.ToNodeId, l.ToPinId))
        {
            m_Links.RemoveAt(static_cast<size_t>(i));
            ++removed;
        }
    }
    return removed;
}

GraphNode *UINodeGraph::FindNode(uint64 nodeId)
{
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i] && m_Nodes[i]->Id == nodeId)
            return m_Nodes[i].get();
    return nullptr;
}

const GraphNode *UINodeGraph::FindNode(uint64 nodeId) const
{
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i] && m_Nodes[i]->Id == nodeId)
            return m_Nodes[i].get();
    return nullptr;
}

const GraphPin *UINodeGraph::FindPin(uint64 nodeId, uint64 pinId) const
{
    const GraphNode *n = FindNode(nodeId);
    return n ? n->FindPin(pinId) : nullptr;
}

bool UINodeGraph::IsPinConnected(uint64 pinId) const
{
    for (size_t i = 0; i < m_Links.Num(); ++i)
        if (m_Links[i].FromPinId == pinId || m_Links[i].ToPinId == pinId)
            return true;
    return false;
}

TEArray<GraphLink> UINodeGraph::GetOutgoingLinks(uint64 nodeId, uint64 pinId) const
{
    TEArray<GraphLink> out;
    for (size_t i = 0; i < m_Links.Num(); ++i)
        if (m_Links[i].FromNodeId == nodeId && m_Links[i].FromPinId == pinId)
            out.Add(m_Links[i]);
    return out;
}

const GraphLink *UINodeGraph::GetIncomingLink(uint64 nodeId, uint64 pinId) const
{
    for (size_t i = 0; i < m_Links.Num(); ++i)
        if (m_Links[i].ToNodeId == nodeId && m_Links[i].ToPinId == pinId)
            return &m_Links[i];
    return nullptr;
}

bool UINodeGraph::HasExecCycleFrom(uint64 startNodeId) const
{
    TESet<uint64> visiting;
    TESet<uint64> visited;
    return CheckExecCycleDFS(*this, startNodeId, visiting, visited);
}

void UINodeGraph::SetZoom(float zoom)
{
    if (zoom < 0.35f)
        zoom = 0.35f;
    if (zoom > 2.0f)
        zoom = 2.0f;
    m_Zoom = zoom;
}

void UINodeGraph::AutoLayout()
{
    float rowY = 40.0f;
    TESet<uint64> placed;

    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || n->IsCommentNote() || n->Role != EGraphNodeRole::Event)
            continue;

        float colX = 40.0f;
        uint64 curId = n->Id;
        int32 safety = 0;
        while (curId != 0 && !placed.Contains(curId) && safety < 128)
        {
            ++safety;
            GraphNode *cur = FindNode(curId);
            if (!cur)
                break;
            placed.Add(curId);
            cur->Position = TEVector2(colX, rowY);
            colX += 260.0f;

            uint64 nextId = 0;
            for (size_t l = 0; l < m_Links.Num(); ++l)
            {
                if (m_Links[l].IsExec && m_Links[l].FromNodeId == curId)
                {
                    nextId = m_Links[l].ToNodeId;
                    break;
                }
            }
            curId = nextId;
        }
        rowY += 180.0f;
    }

    // Place any remaining unplaced nodes cleanly below
    float colX = 40.0f;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || placed.Contains(n->Id) || n->IsCommentNote())
            continue;
        n->Position = TEVector2(colX, rowY);
        colX += 240.0f;
        if (colX > 1000.0f)
        {
            colX = 40.0f;
            rowY += 160.0f;
        }
    }
}

void UINodeGraph::ZoomToFit()
{
    if (m_Nodes.IsEmpty())
    {
        m_Pan = TEVector2(40.0f, 40.0f);
        m_Zoom = 1.0f;
        return;
    }
    float minX = 1e9f, minY = 1e9f;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (!m_Nodes[i])
            continue;
        if (m_Nodes[i]->Position.x < minX)
            minX = m_Nodes[i]->Position.x;
        if (m_Nodes[i]->Position.y < minY)
            minY = m_Nodes[i]->Position.y;
    }
    m_Pan = TEVector2(-minX + 40.0f, -minY + 40.0f);
    m_Zoom = 1.0f;
}

GraphSnapshot UINodeGraph::CaptureSnapshot() const
{
    GraphSnapshot snap;
    snap.Nodes.Reserve(m_Nodes.Num());
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i])
            snap.Nodes.Add(m_Nodes[i]->Clone());
    snap.Links = m_Links;
    snap.NextNodeId = m_NextNodeId;
    snap.NextPinId = m_NextPinId;
    snap.NextLinkId = m_NextLinkId;
    return snap;
}

void UINodeGraph::RestoreSnapshot(const GraphSnapshot &snap)
{
    m_Nodes.Clear();
    for (size_t i = 0; i < snap.Nodes.Num(); ++i)
        if (snap.Nodes[i])
            m_Nodes.Add(snap.Nodes[i]->Clone());
    m_Links = snap.Links;
    m_NextNodeId = snap.NextNodeId;
    m_NextPinId = snap.NextPinId;
    m_NextLinkId = snap.NextLinkId;
    NotifyChanged();
}

void UINodeGraph::PushUndoSnapshot()
{
    m_UndoStack.Add(CaptureSnapshot());
    if (m_UndoStack.Num() > kMaxUndo)
        m_UndoStack.RemoveAt(0);
    m_RedoStack.Clear();
}

bool UINodeGraph::Undo()
{
    if (m_UndoStack.IsEmpty())
        return false;
    m_RedoStack.Add(CaptureSnapshot());
    GraphSnapshot prev = m_UndoStack.Back();
    m_UndoStack.PopBack();
    RestoreSnapshot(prev);
    return true;
}

bool UINodeGraph::Redo()
{
    if (m_RedoStack.IsEmpty())
        return false;
    m_UndoStack.Add(CaptureSnapshot());
    GraphSnapshot next = m_RedoStack.Back();
    m_RedoStack.PopBack();
    RestoreSnapshot(next);
    return true;
}

void UINodeGraph::ClearUndoHistory()
{
    m_UndoStack.Clear();
    m_RedoStack.Clear();
}

void UINodeGraph::NotifyChanged()
{
    if (OnGraphChanged)
        OnGraphChanged();
}

TEVector2 UINodeGraph::ScreenToWorld(const TEVector2 &screenPos, const TEVector2 &origin) const
{
    return TEVector2((screenPos.x - origin.x) / m_Zoom - m_Pan.x, (screenPos.y - origin.y) / m_Zoom - m_Pan.y);
}

TEVector2 UINodeGraph::WorldToScreen(const TEVector2 &worldPos, const TEVector2 &origin) const
{
    return TEVector2(origin.x + (worldPos.x + m_Pan.x) * m_Zoom, origin.y + (worldPos.y + m_Pan.y) * m_Zoom);
}

void UINodeGraph::DrawToolbar()
{
    auto IconBtn = [&](const char *id, const char *iconPath, const char *fallbackLabel) -> bool
    {
        if (m_TextureResolver)
        {
            GraphSpriteRef sprite = m_TextureResolver(iconPath);
            if (sprite.IsValid())
                return TimeGUI::ImageButton(id, sprite.TextureID, TEVector2(18.0f, 18.0f), sprite.UVMin, sprite.UVMax);
        }
        return TimeGUI::SmallButton(fallbackLabel);
    };

    if (IconBtn("##GraphAutoLayout", "Graph/AutoLayoutIcon", "Auto Layout"))
    {
        PushUndoSnapshot();
        AutoLayout();
        NotifyChanged();
    }
    TimeGUI::SameLine();
    if (IconBtn("##GraphZoomFit", "Graph/ZoomFitIcon", "Fit"))
    {
        ZoomToFit();
    }
    TimeGUI::SameLine();
    if (IconBtn("##GraphAddNote", "Graph/NoteNodeIcon", "+ Note"))
    {
        PushUndoSnapshot();
        auto note = CreateRef<NoteGraphNode>("Designer note...");
        note->Position = TEVector2(-m_Pan.x + 80.0f, -m_Pan.y + 80.0f);
        note->LayoutKey = "note:" + TEString::FromUInt64(m_NextNodeId);
        AddNode(note);
        NotifyChanged();
    }
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("%d%%  |  %zu nodes  %zu links  (Right-click to add node)",
                          static_cast<int32>(m_Zoom * 100.0f + 0.5f), m_Nodes.Num(), m_Links.Num());
    if (!m_DiagnosticsBanner.IsEmpty())
    {
        TimeGUI::SameLine();
        TimeGUI::TextColored(TEColor(1.0f, 0.78f, 0.25f, 1.0f), "  ! %s", m_DiagnosticsBanner.c_str());
    }
}

void UINodeGraph::DrawGrid(TimeGUIDrawList &dl, const TEVector2 &origin, const TEVector2 &size) const
{
    dl.AddRectFilled(origin, TEVector2(origin.x + size.x, origin.y + size.y), TIMEGUI_COL32(22, 25, 31, 255));
    const float minor = 28.0f * m_Zoom;
    if (minor < 8.0f)
        return;

    const float offsetX = m_Pan.x * m_Zoom - static_cast<float>(static_cast<int32>((m_Pan.x * m_Zoom) / minor)) * minor;
    const float offsetY = m_Pan.y * m_Zoom - static_cast<float>(static_cast<int32>((m_Pan.y * m_Zoom) / minor)) * minor;
    const unsigned int minorCol = TIMEGUI_COL32(36, 41, 50, 255);
    const unsigned int majorCol = TIMEGUI_COL32(52, 59, 72, 255);

    int32 ix = 0;
    for (float x = origin.x + offsetX; x < origin.x + size.x; x += minor, ++ix)
        dl.AddLine(TEVector2(x, origin.y), TEVector2(x, origin.y + size.y), (ix % 4 == 0) ? majorCol : minorCol, 1.0f);

    int32 iy = 0;
    for (float y = origin.y + offsetY; y < origin.y + size.y; y += minor, ++iy)
        dl.AddLine(TEVector2(origin.x, y), TEVector2(origin.x + size.x, y), (iy % 4 == 0) ? majorCol : minorCol, 1.0f);
}

void UINodeGraph::DrawLinks(TimeGUIDrawList &dl, const TEVector2 &origin) const
{
    (void)origin;
    for (size_t i = 0; i < m_Links.Num(); ++i)
    {
        const GraphLink &l = m_Links[i];
        const GraphPin *pFrom = FindPin(l.FromNodeId, l.FromPinId);
        const GraphPin *pTo = FindPin(l.ToNodeId, l.ToPinId);
        if (!pFrom || !pTo)
            continue;
        TEVector2 a = pFrom->CachedCanvasPos;
        TEVector2 b = pTo->CachedCanvasPos;
        float dist = Abs(b.x - a.x) * 0.5f;
        if (dist < 40.0f * m_Zoom)
            dist = 40.0f * m_Zoom;
        TEVector2 cp1(a.x + dist, a.y);
        TEVector2 cp2(b.x - dist, b.y);
        dl.AddBezierCubic(a, cp1, cp2, b, PackGraphColor(pFrom->Color), (l.IsExec ? 2.6f : 2.0f) * m_Zoom, 24);
    }

    if (m_IsLinking)
    {
        const GraphPin *start = FindPin(m_LinkStartNodeId, m_LinkStartPinId);
        if (start)
        {
            TEVector2 a = start->CachedCanvasPos;
            TEVector2 b = TimeGUI::GetMousePos();
            float sign = (m_LinkStartDir == ENodePinDir::Output) ? 1.0f : -1.0f;
            float dist = Max(Abs(b.x - a.x) * 0.5f, 40.0f * m_Zoom);
            dl.AddBezierCubic(a, TEVector2(a.x + sign * dist, a.y), TEVector2(b.x - sign * dist, b.y), b,
                              PackGraphColor(start->Color), 2.2f * m_Zoom, 24);
        }
    }
}

bool UINodeGraph::HitTestPin(const TEVector2 &mousePos, uint64 &outNodeId, uint64 &outPinId, ENodePinDir &outDir,
                             ENodePinKind &outKind) const
{
    const float hitR = 11.0f * m_Zoom;
    const float hitRSq = hitR * hitR;
    for (int32 i = static_cast<int32>(m_Nodes.Num()) - 1; i >= 0; --i)
    {
        const auto &n = m_Nodes[static_cast<size_t>(i)];
        if (!n || n->IsCommentNote())
            continue;
        for (size_t p = 0; p < n->Inputs.Num(); ++p)
        {
            if (DistSq(mousePos, n->Inputs[p].CachedCanvasPos) <= hitRSq)
            {
                outNodeId = n->Id;
                outPinId = n->Inputs[p].Id;
                outDir = ENodePinDir::Input;
                outKind = n->Inputs[p].Kind;
                return true;
            }
        }
        for (size_t p = 0; p < n->Outputs.Num(); ++p)
        {
            if (DistSq(mousePos, n->Outputs[p].CachedCanvasPos) <= hitRSq)
            {
                outNodeId = n->Id;
                outPinId = n->Outputs[p].Id;
                outDir = ENodePinDir::Output;
                outKind = n->Outputs[p].Kind;
                return true;
            }
        }
    }
    return false;
}

void UINodeGraph::DrawPalettePopup()
{
    if (m_OpenPaletteRequested)
    {
        TimeGUI::OpenPopup("##UINodeGraphPalette");
        m_OpenPaletteRequested = false;
    }

    if (TimeGUI::BeginPopup("##UINodeGraphPalette"))
    {
        TimeGUI::TextDisabled("Add Node");
        TimeGUI::SetNextItemWidth(260.0f);
        TimeGUI::InputTextWithHint("##PaletteFilter", "Search reflected functions, vars, flow...", m_PaletteSearch);
        TimeGUI::Separator();

        TEString filterLower = m_PaletteSearch.ToLower();
        TEString lastCat;
        int32 shown = 0;
        const int32 kMaxShown = 60;

        for (size_t i = 0; i < m_Palette.Num() && shown < kMaxShown; ++i)
        {
            const GraphPaletteEntry &entry = m_Palette[i];
            if (!filterLower.IsEmpty() && !entry.Label.ToLower().Contains(filterLower) &&
                !entry.Category.ToLower().Contains(filterLower))
                continue;

            if (entry.Category != lastCat)
            {
                lastCat = entry.Category;
                TimeGUI::TextColored(TEColor(0.45f, 0.78f, 1.0f, 1.0f), "%s", lastCat.c_str());
            }

            TEString itemLabel = "  " + entry.Label + "##" + entry.FactoryKey + "_" + TEString::FromInt(shown);
            if (TimeGUI::Selectable(itemLabel))
            {
                PushUndoSnapshot();
                if (OnCreateNodeFromPalette)
                {
                    TERef<GraphNode> created = OnCreateNodeFromPalette(entry, m_PaletteWorldPos);
                    if (created)
                    {
                        created->Position = m_PaletteWorldPos;
                        AddNode(created);
                        NotifyChanged();
                    }
                }
                TimeGUI::CloseCurrentPopup();
            }
            ++shown;
        }

        if (shown == 0)
            TimeGUI::TextDisabled("No matching nodes.");
        TimeGUI::EndPopup();
    }
}

void UINodeGraph::DrawSelectedNodeInspectorPopup()
{
    GraphNode *sel = FindNode(m_SelectedNodeId);
    if (!sel)
        return;

    TimeGUI::Separator();
    TimeGUI::PushID("##SelectedGraphNodeBar");
    TimeGUI::TextColored(sel->HeaderColor, "%s", sel->Title.c_str());
    TimeGUI::SameLine();

    if (sel->IsCommentNote())
    {
        auto *note = static_cast<NoteGraphNode *>(sel);
        TimeGUI::SetNextItemWidth(220.0f);
        if (TimeGUI::InputText("##NoteEdit", note->NoteText))
            NotifyChanged();
    }
    else
    {
        for (size_t i = 0; i < sel->Inputs.Num(); ++i)
        {
            auto &pin = sel->Inputs[i];
            if (pin.Kind == ENodePinKind::Data && pin.EditableInline && !IsPinConnected(pin.Id))
            {
                TimeGUI::SameLine();
                TimeGUI::SetNextItemWidth(90.0f);
                if (TimeGUI::InputText(pin.Name + "##PinVal" + TEString::FromUInt64(pin.Id), pin.InlineDefaultValue))
                    NotifyChanged();
            }
        }
    }
    TimeGUI::PopID();
}

void UINodeGraph::DrawSelf()
{
    TimeGUI::PushID(m_ID);
    DrawToolbar();

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float barReserve = m_SelectedNodeId != 0 ? 32.0f : 0.0f;
    TEVector2 canvasSize(avail.x > 64.0f ? avail.x : 64.0f,
                         (avail.y - barReserve) > 64.0f ? (avail.y - barReserve) : 64.0f);

    TEVector2 origin = TimeGUI::GetCursorScreenPos();
    TimeGUI::InvisibleButton("##GraphCanvas", canvasSize);
    const bool canvasHovered = TimeGUI::IsItemHovered();
    const bool canvasFocused = TimeGUI::IsItemFocused() || canvasHovered;

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(origin, TEVector2(origin.x + canvasSize.x, origin.y + canvasSize.y), true);

    DrawGrid(dl, origin, canvasSize);

    auto IsConnFn = [this](uint64 pinId) { return IsPinConnected(pinId); };

    // Pass 1: NoteGraphNode frames in background
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->IsCommentNote())
            m_Nodes[i]->Draw(dl, origin, m_Pan, m_Zoom, m_Nodes[i]->Id == m_HoveredNodeId, m_TextureResolver, IsConnFn);
    }

    // Pass 2: Bezier wires
    DrawLinks(dl, origin);

    // Pass 3: Foreground nodes (draws pins & caches pin canvas positions)
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && !m_Nodes[i]->IsCommentNote())
            m_Nodes[i]->Draw(dl, origin, m_Pan, m_Zoom, m_Nodes[i]->Id == m_HoveredNodeId, m_TextureResolver, IsConnFn);
    }

    // Interaction
    auto &io = TimeGUI::GetIO();
    const TEVector2 mouse = TimeGUI::GetMousePos();

    if (canvasHovered && Abs(io.MouseWheel) > 0.001f)
    {
        TEVector2 before = ScreenToWorld(mouse, origin);
        SetZoom(m_Zoom + io.MouseWheel * 0.1f);
        TEVector2 after = ScreenToWorld(mouse, origin);
        m_Pan.x += (after.x - before.x);
        m_Pan.y += (after.y - before.y);
    }

    // Panning (middle mouse or Alt + left mouse)
    if (canvasHovered && (TimeGUI::IsMouseClicked(TimeGUIMouseButton_Middle) ||
                          (io.KeyAlt && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))))
    {
        m_IsPanning = true;
    }
    if (m_IsPanning)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Middle) || (io.KeyAlt && TimeGUI::IsMouseDown(TimeGUIMouseButton_Left)))
        {
            m_Pan.x += io.MouseDelta.x / m_Zoom;
            m_Pan.y += io.MouseDelta.y / m_Zoom;
        }
        else
        {
            m_IsPanning = false;
        }
    }

    // Hover node hit-test
    m_HoveredNodeId = 0;
    auto FindNodeAtScreen = [&](const TEVector2 &pt, bool &outExpand, bool &outResize) -> GraphNode *
    {
        outExpand = false;
        outResize = false;
        for (int32 pass = 0; pass < 2; ++pass)
        {
            for (int32 i = static_cast<int32>(m_Nodes.Num()) - 1; i >= 0; --i)
            {
                GraphNode *n = m_Nodes[static_cast<size_t>(i)].get();
                if (!n)
                    continue;
                if ((pass == 0 && n->IsCommentNote()) || (pass == 1 && !n->IsCommentNote()))
                    continue;
                TEVector2 sMin = WorldToScreen(n->Position, origin);
                TEVector2 sz = n->MeasureSize(m_Zoom);
                TEVector2 sMax(sMin.x + sz.x, sMin.y + sz.y);
                if (pt.x >= sMin.x && pt.x <= sMax.x && pt.y >= sMin.y && pt.y <= sMax.y)
                {
                    if (n->IsCommentNote() && pt.x >= sMax.x - 18.0f * m_Zoom && pt.y >= sMax.y - 18.0f * m_Zoom)
                        outResize = true;
                    if (n->CanExpandPins() && pt.x >= sMax.x - 96.0f * m_Zoom && pt.y >= sMax.y - 26.0f * m_Zoom)
                        outExpand = true;
                    return n;
                }
            }
        }
        return nullptr;
    };

    bool hitExpand = false;
    bool hitResize = false;
    GraphNode *hoveredNode = canvasHovered ? FindNodeAtScreen(mouse, hitExpand, hitResize) : nullptr;
    if (hoveredNode)
        m_HoveredNodeId = hoveredNode->Id;

    // Left click: pin linking, node expand, note resize, select & drag
    if (canvasHovered && !io.KeyAlt && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
    {
        uint64 pNodeId = 0, pPinId = 0;
        ENodePinDir pDir = ENodePinDir::Output;
        ENodePinKind pKind = ENodePinKind::Exec;
        if (HitTestPin(mouse, pNodeId, pPinId, pDir, pKind))
        {
            m_IsLinking = true;
            m_LinkStartNodeId = pNodeId;
            m_LinkStartPinId = pPinId;
            m_LinkStartDir = pDir;
            m_LinkStartKind = pKind;
        }
        else if (hoveredNode)
        {
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
                if (m_Nodes[i])
                    m_Nodes[i]->Selected = (m_Nodes[i]->Id == hoveredNode->Id);
            m_SelectedNodeId = hoveredNode->Id;
            if (OnNodeSelected)
                OnNodeSelected(m_SelectedNodeId);

            if (hitExpand)
            {
                PushUndoSnapshot();
                hoveredNode->ExpandDynamicPin(m_NextPinId);
                NotifyChanged();
            }
            else if (hitResize && hoveredNode->IsCommentNote())
            {
                m_ResizingNoteId = hoveredNode->Id;
                m_DragStartMouse = mouse;
                m_DragStartNoteSize = hoveredNode->Size;
                m_UndoPushedForDrag = false;
            }
            else
            {
                m_DraggingNodeId = hoveredNode->Id;
                m_DragStartMouse = mouse;
                m_DragStartNodePos = hoveredNode->Position;
                m_UndoPushedForDrag = false;
            }
        }
        else
        {
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
                if (m_Nodes[i])
                    m_Nodes[i]->Selected = false;
            m_SelectedNodeId = 0;
        }
    }

    if (m_DraggingNodeId != 0)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
        {
            if (GraphNode *dn = FindNode(m_DraggingNodeId))
            {
                TEVector2 delta((mouse.x - m_DragStartMouse.x) / m_Zoom, (mouse.y - m_DragStartMouse.y) / m_Zoom);
                if (!m_UndoPushedForDrag && (Abs(delta.x) > 1.0f || Abs(delta.y) > 1.0f))
                {
                    PushUndoSnapshot();
                    m_UndoPushedForDrag = true;
                }
                dn->Position = TEVector2(m_DragStartNodePos.x + delta.x, m_DragStartNodePos.y + delta.y);
            }
        }
        else
        {
            if (m_UndoPushedForDrag)
                NotifyChanged();
            m_DraggingNodeId = 0;
        }
    }

    if (m_ResizingNoteId != 0)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
        {
            if (GraphNode *rn = FindNode(m_ResizingNoteId))
            {
                TEVector2 delta((mouse.x - m_DragStartMouse.x) / m_Zoom, (mouse.y - m_DragStartMouse.y) / m_Zoom);
                if (!m_UndoPushedForDrag && (Abs(delta.x) > 1.0f || Abs(delta.y) > 1.0f))
                {
                    PushUndoSnapshot();
                    m_UndoPushedForDrag = true;
                }
                rn->Size = TEVector2(Max(120.0f, m_DragStartNoteSize.x + delta.x),
                                     Max(64.0f, m_DragStartNoteSize.y + delta.y));
            }
        }
        else
        {
            if (m_UndoPushedForDrag)
                NotifyChanged();
            m_ResizingNoteId = 0;
        }
    }

    if (m_IsLinking && TimeGUI::IsMouseReleased(TimeGUIMouseButton_Left))
    {
        uint64 endNodeId = 0, endPinId = 0;
        ENodePinDir endDir = ENodePinDir::Input;
        ENodePinKind endKind = ENodePinKind::Exec;
        if (HitTestPin(mouse, endNodeId, endPinId, endDir, endKind))
        {
            uint64 fromN = (m_LinkStartDir == ENodePinDir::Output) ? m_LinkStartNodeId : endNodeId;
            uint64 fromP = (m_LinkStartDir == ENodePinDir::Output) ? m_LinkStartPinId : endPinId;
            uint64 toN = (m_LinkStartDir == ENodePinDir::Output) ? endNodeId : m_LinkStartNodeId;
            uint64 toP = (m_LinkStartDir == ENodePinDir::Output) ? endPinId : m_LinkStartPinId;
            TEString reason;
            if (CanConnectPins(fromN, fromP, toN, toP, &reason))
            {
                PushUndoSnapshot();
                if (AddLink(fromN, fromP, toN, toP, &reason))
                    NotifyChanged();
            }
            else if (!reason.IsEmpty())
            {
                m_DiagnosticsBanner = reason;
            }
        }
        m_IsLinking = false;
    }

    // Right click opens searchable Add Node palette
    if (canvasHovered && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Right))
    {
        m_PaletteWorldPos = ScreenToWorld(mouse, origin);
        m_PaletteSearch = "";
        m_OpenPaletteRequested = true;
    }

    // Keyboard shortcuts
    if (canvasFocused && !io.WantTextInput)
    {
        if (TimeGUI::IsKeyPressed(TimeGUIKey_Delete) && m_SelectedNodeId != 0)
        {
            PushUndoSnapshot();
            RemoveNode(m_SelectedNodeId);
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_Z))
        {
            Undo();
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_Y))
        {
            Redo();
        }
    }

    dl.PopClipRect();

    DrawPalettePopup();
    DrawSelectedNodeInspectorPopup();
    TimeGUI::PopID();
}
