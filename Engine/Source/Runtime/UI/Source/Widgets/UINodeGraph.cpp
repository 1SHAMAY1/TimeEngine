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

static float SnapValue(float v, float grid)
{
    if (grid <= 0.0f)
        return v;
    float q = v / grid;
    int32 qi = (q >= 0.0f) ? static_cast<int32>(q + 0.5f) : static_cast<int32>(q - 0.5f);
    return static_cast<float>(qi) * grid;
}

static bool IsPlainIntLiteral(const TEString &s, int32 &outVal)
{
    TEString trimmed = s.Trim();
    if (trimmed.IsEmpty())
    {
        outVal = 0;
        return true;
    }
    bool seenDigit = false;
    for (size_t i = 0; i < trimmed.Length(); ++i)
    {
        char c = trimmed[i];
        if (i == 0 && (c == '-' || c == '+'))
            continue;
        if (c >= '0' && c <= '9')
        {
            seenDigit = true;
            continue;
        }
        return false;
    }
    if (!seenDigit)
        return false;
    outVal = trimmed.ToInt();
    return true;
}

static bool IsPlainFloatLiteral(const TEString &s, float &outVal)
{
    TEString trimmed = s.Trim();
    if (trimmed.IsEmpty())
    {
        outVal = 0.0f;
        return true;
    }
    bool seenDigit = false;
    bool seenDot = false;
    for (size_t i = 0; i < trimmed.Length(); ++i)
    {
        char c = trimmed[i];
        if (i == 0 && (c == '-' || c == '+'))
            continue;
        if (c == '.' && !seenDot)
        {
            seenDot = true;
            continue;
        }
        if (c >= '0' && c <= '9')
        {
            seenDigit = true;
            continue;
        }
        return false;
    }
    if (!seenDigit)
        return false;
    outVal = trimmed.ToFloat();
    return true;
}

static bool ParseFloatTuple(const TEString &s, float *outArr, int32 count)
{
    for (int32 i = 0; i < count; ++i)
        outArr[i] = 0.0f;

    TEString inner = s.Trim();
    size_t lp = inner.Find("(");
    int32 rp = inner.FindLast(")");
    if (lp != TEString::npos && rp >= 0 && static_cast<size_t>(rp) > lp)
        inner = inner.Substr(lp + 1, static_cast<size_t>(rp) - lp - 1);

    TEArray<TEString> parts = inner.Split(",");
    if (parts.IsEmpty())
        return true;

    int32 parsed = 0;
    for (size_t i = 0; i < parts.Num() && parsed < count; ++i)
    {
        float v = 0.0f;
        if (!IsPlainFloatLiteral(parts[i], v))
            return false;
        outArr[parsed++] = v;
    }
    return true;
}

static TEString NormalizePinCategory(const TEString &typeName)
{
    TEString l = typeName.Trim().ToLower();
    if (l.IsEmpty() || l == "any" || l == "var" || l == "auto")
        return "any";
    if (l == "bool" || l == "boolean")
        return "bool";
    if (l == "int" || l == "int32" || l == "int64" || l == "uint32" || l == "uint64")
        return "int";
    if (l == "float" || l == "float32" || l == "float64" || l == "double" || l == "number")
        return "float";
    if (l == "string" || l == "testring" || l == "text")
        return "string";
    if (l == "vec2" || l == "tevector2")
        return "vec2";
    if (l == "vec3" || l == "tevector" || l == "vector")
        return "vec3";
    if (l == "color" || l == "tecolor")
        return "color";
    return l;
}

static bool AreDataPinTypesCompatible(const TEString &fromType, const TEString &toType)
{
    TEString a = NormalizePinCategory(fromType);
    TEString b = NormalizePinCategory(toType);
    if (a == "any" || b == "any" || a == b)
        return true;
    // Allow numeric promotion between int and float
    if ((a == "int" && b == "float") || (a == "float" && b == "int"))
        return true;
    return false;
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
    m_EditingNoteId = 0;
    m_ContextNodeId = 0;
    m_IsLinking = false;
    m_IsMarqueeSelecting = false;
    m_PendingWireConnect = false;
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
            if (m_EditingNoteId == nodeId)
                m_EditingNoteId = 0;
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

    if (a->Kind == ENodePinKind::Data && !AreDataPinTypesCompatible(a->TypeName, b->TypeName))
    {
        if (outReason)
            *outReason = "Type mismatch: cannot connect " + a->TypeName + " to " + b->TypeName + ".";
        return false;
    }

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

    // Replace any prior link on single-connection side (Exec output or Data input)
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

size_t UINodeGraph::BreakLinksForPin(uint64 nodeId, uint64 pinId)
{
    size_t removed = 0;
    for (int32 i = static_cast<int32>(m_Links.Num()) - 1; i >= 0; --i)
    {
        const GraphLink &l = m_Links[static_cast<size_t>(i)];
        if ((l.FromNodeId == nodeId && l.FromPinId == pinId) || (l.ToNodeId == nodeId && l.ToPinId == pinId))
        {
            m_Links.RemoveAt(static_cast<size_t>(i));
            ++removed;
        }
    }
    if (removed > 0)
        NotifyChanged();
    return removed;
}

size_t UINodeGraph::BreakLinksForNode(uint64 nodeId)
{
    size_t removed = 0;
    for (int32 i = static_cast<int32>(m_Links.Num()) - 1; i >= 0; --i)
    {
        const GraphLink &l = m_Links[static_cast<size_t>(i)];
        if (l.FromNodeId == nodeId || l.ToNodeId == nodeId)
        {
            m_Links.RemoveAt(static_cast<size_t>(i));
            ++removed;
        }
    }
    if (removed > 0)
        NotifyChanged();
    return removed;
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

bool UINodeGraph::WouldCreateExecCycle(uint64 fromNodeId, uint64 toNodeId) const
{
    if (fromNodeId == toNodeId)
        return true;
    // Check if fromNodeId is reachable from toNodeId via existing Exec links
    TEArray<uint64> stack;
    TESet<uint64> visited;
    stack.Add(toNodeId);
    while (!stack.IsEmpty())
    {
        uint64 cur = stack.Back();
        stack.PopBack();
        if (cur == fromNodeId)
            return true;
        if (visited.Contains(cur))
            continue;
        visited.Add(cur);
        for (size_t i = 0; i < m_Links.Num(); ++i)
        {
            if (m_Links[i].IsExec && m_Links[i].FromNodeId == cur && !visited.Contains(m_Links[i].ToNodeId))
                stack.Add(m_Links[i].ToNodeId);
        }
    }
    return false;
}

bool UINodeGraph::HasEventNode(const TEString &eventName) const
{
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->Role == EGraphNodeRole::Event && m_Nodes[i]->SymbolName == eventName)
            return true;
    }
    return false;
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
    constexpr float kXGap = 80.0f;
    constexpr float kYGap = 36.0f;
    constexpr float kEventGap = 72.0f;
    constexpr float kDataXGap = 48.0f;
    constexpr float kDataYGap = 20.0f;

    TESet<uint64> placed;

    // Measure incoming pure/data producer width recursively so consumer shifts right to avoid overlap
    TEFunction<float(uint64, TESet<uint64> &)> MeasureProducerSubtreeWidth = [&](uint64 consumerId,
                                                                                 TESet<uint64> &vis) -> float
    {
        const GraphNode *consumer = FindNode(consumerId);
        if (!consumer)
            return 0.0f;
        float maxW = 0.0f;
        for (size_t i = 0; i < consumer->Inputs.Num(); ++i)
        {
            if (consumer->Inputs[i].Kind != ENodePinKind::Data)
                continue;
            const GraphLink *inLink = GetIncomingLink(consumerId, consumer->Inputs[i].Id);
            if (!inLink || placed.Contains(inLink->FromNodeId) || vis.Contains(inLink->FromNodeId))
                continue;
            const GraphNode *prod = FindNode(inLink->FromNodeId);
            if (!prod || prod->IsCommentNote() || prod->Role == EGraphNodeRole::Event)
                continue;
            // Skip exec-bearing nodes (they live on the exec chain)
            bool hasExec = false;
            for (size_t p = 0; p < prod->Inputs.Num(); ++p)
                if (prod->Inputs[p].Kind == ENodePinKind::Exec)
                    hasExec = true;
            for (size_t p = 0; p < prod->Outputs.Num(); ++p)
                if (prod->Outputs[p].Kind == ENodePinKind::Exec)
                    hasExec = true;
            if (hasExec)
                continue;

            vis.Add(prod->Id);
            float w = prod->MeasureSize(1.0f).x + kDataXGap + MeasureProducerSubtreeWidth(prod->Id, vis);
            if (w > maxW)
                maxW = w;
        }
        return maxW;
    };

    // Place pure/data producer nodes cleanly to the left of their consumer without overlapping
    TEFunction<float(uint64, float, float)> PlaceDataProducers = [&](uint64 consumerId, float consumerX,
                                                                     float consumerTopY) -> float
    {
        GraphNode *consumer = FindNode(consumerId);
        if (!consumer)
            return consumerTopY;

        float dataY = consumerTopY + 38.0f;
        float maxBottomY = consumerTopY + consumer->MeasureSize(1.0f).y;

        for (size_t i = 0; i < consumer->Inputs.Num(); ++i)
        {
            if (consumer->Inputs[i].Kind != ENodePinKind::Data)
                continue;
            const GraphLink *inLink = GetIncomingLink(consumerId, consumer->Inputs[i].Id);
            if (!inLink || placed.Contains(inLink->FromNodeId))
                continue;
            GraphNode *prod = FindNode(inLink->FromNodeId);
            if (!prod || prod->IsCommentNote() || prod->Role == EGraphNodeRole::Event)
                continue;
            bool hasExec = false;
            for (size_t p = 0; p < prod->Inputs.Num(); ++p)
                if (prod->Inputs[p].Kind == ENodePinKind::Exec)
                    hasExec = true;
            for (size_t p = 0; p < prod->Outputs.Num(); ++p)
                if (prod->Outputs[p].Kind == ENodePinKind::Exec)
                    hasExec = true;
            if (hasExec)
                continue;

            placed.Add(prod->Id);
            TEVector2 pSz = prod->MeasureSize(1.0f);
            float px = consumerX - pSz.x - kDataXGap;
            prod->Position = TEVector2(px, dataY);
            float subBottom = PlaceDataProducers(prod->Id, px, dataY);
            dataY = Max(dataY + pSz.y, subBottom) + kDataYGap;
            if (dataY > maxBottomY)
                maxBottomY = dataY;
        }
        return maxBottomY;
    };

    // Recursively lay out an Exec subgraph starting at nodeId at (x, y); returns total bottom Y used
    TEFunction<float(uint64, float, float, int32)> LayoutExecSubtree = [&](uint64 nodeId, float x, float y,
                                                                         int32 depth) -> float
    {
        if (depth > 64 || placed.Contains(nodeId))
            return y;
        GraphNode *node = FindNode(nodeId);
        if (!node || node->IsCommentNote())
            return y;

        // Reserve horizontal space to the left if this node has unplaced data producers (e.g. > operator)
        TESet<uint64> vis;
        float leftNeed = MeasureProducerSubtreeWidth(nodeId, vis);
        float actualX = x + leftNeed;

        placed.Add(nodeId);
        node->Position = TEVector2(actualX, y);
        TEVector2 sz = node->MeasureSize(1.0f);
        float subtreeBottom = PlaceDataProducers(nodeId, actualX, y);
        if (y + sz.y > subtreeBottom)
            subtreeBottom = y + sz.y;

        // Collect all outgoing Exec targets in pin order
        TEArray<uint64> nextExecTargets;
        for (size_t o = 0; o < node->Outputs.Num(); ++o)
        {
            if (node->Outputs[o].Kind != ENodePinKind::Exec)
                continue;
            TEArray<GraphLink> outs = GetOutgoingLinks(nodeId, node->Outputs[o].Id);
            for (size_t l = 0; l < outs.Num(); ++l)
            {
                if (!placed.Contains(outs[l].ToNodeId))
                    nextExecTargets.Add(outs[l].ToNodeId);
            }
        }

        float childX = actualX + sz.x + kXGap;
        float branchY = y;
        for (size_t t = 0; t < nextExecTargets.Num(); ++t)
        {
            float branchBottom = LayoutExecSubtree(nextExecTargets[t], childX, branchY, depth + 1);
            if (branchBottom > subtreeBottom)
                subtreeBottom = branchBottom;
            branchY = branchBottom + kYGap;
        }

        return subtreeBottom;
    };

    float cursorY = 48.0f;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || n->IsCommentNote() || n->Role != EGraphNodeRole::Event || placed.Contains(n->Id))
            continue;
        float bottom = LayoutExecSubtree(n->Id, 48.0f, cursorY, 0);
        cursorY = bottom + kEventGap;
    }

    // Place any remaining orphan / disconnected nodes cleanly in a tidy row below
    float colX = 48.0f;
    float rowMaxH = 0.0f;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || placed.Contains(n->Id) || n->IsCommentNote())
            continue;
        placed.Add(n->Id);
        TEVector2 sz = n->MeasureSize(1.0f);
        n->Position = TEVector2(colX, cursorY);
        colX += sz.x + kXGap;
        if (sz.y > rowMaxH)
            rowMaxH = sz.y;
        if (colX > 1100.0f)
        {
            colX = 48.0f;
            cursorY += rowMaxH + kYGap;
            rowMaxH = 0.0f;
        }
    }
}

void UINodeGraph::ZoomToFit()
{
    if (m_Nodes.IsEmpty())
    {
        m_Pan = TEVector2(48.0f, 48.0f);
        m_Zoom = 1.0f;
        return;
    }

    float minX = 1e9f, minY = 1e9f;
    float maxX = -1e9f, maxY = -1e9f;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (!m_Nodes[i])
            continue;
        TEVector2 sz = m_Nodes[i]->MeasureSize(1.0f);
        if (m_Nodes[i]->Position.x < minX)
            minX = m_Nodes[i]->Position.x;
        if (m_Nodes[i]->Position.y < minY)
            minY = m_Nodes[i]->Position.y;
        if (m_Nodes[i]->Position.x + sz.x > maxX)
            maxX = m_Nodes[i]->Position.x + sz.x;
        if (m_Nodes[i]->Position.y + sz.y > maxY)
            maxY = m_Nodes[i]->Position.y + sz.y;
    }

    const float contentW = Max(120.0f, maxX - minX);
    const float contentH = Max(80.0f, maxY - minY);
    const float viewW = Max(200.0f, m_LastCanvasSize.x - 96.0f);
    const float viewH = Max(140.0f, m_LastCanvasSize.y - 96.0f);

    float fitZoom = Min(viewW / contentW, viewH / contentH);
    if (fitZoom > 1.15f)
        fitZoom = 1.15f;
    if (fitZoom < 0.35f)
        fitZoom = 0.35f;
    m_Zoom = fitZoom;

    float centerWorldX = (minX + maxX) * 0.5f;
    float centerWorldY = (minY + maxY) * 0.5f;
    m_Pan.x = (m_LastCanvasSize.x * 0.5f) / m_Zoom - centerWorldX;
    m_Pan.y = (m_LastCanvasSize.y * 0.5f) / m_Zoom - centerWorldY;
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

void UINodeGraph::DuplicateSelectedNodes()
{
    TEArray<TERef<GraphNode>> toAdd;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->Selected)
        {
            TERef<GraphNode> copy = m_Nodes[i]->Clone();
            copy->Id = 0;
            copy->Position.x += 32.0f;
            copy->Position.y += 32.0f;
            copy->LayoutKey = copy->LayoutKey + "_dup_" + TEString::FromUInt64(m_NextNodeId);
            for (size_t p = 0; p < copy->Inputs.Num(); ++p)
                copy->Inputs[p].Id = 0;
            for (size_t p = 0; p < copy->Outputs.Num(); ++p)
                copy->Outputs[p].Id = 0;
            toAdd.Add(copy);
        }
    }
    if (toAdd.IsEmpty())
        return;

    PushUndoSnapshot();
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i])
            m_Nodes[i]->Selected = false;

    for (size_t i = 0; i < toAdd.Num(); ++i)
    {
        toAdd[i]->Selected = true;
        m_SelectedNodeId = AddNode(toAdd[i]);
    }
    NotifyChanged();
}

void UINodeGraph::CopySelectedNodes()
{
    m_ClipboardNodes.Clear();
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->Selected)
            m_ClipboardNodes.Add(m_Nodes[i]->Clone());
    }
}

void UINodeGraph::PasteCopiedNodes()
{
    if (m_ClipboardNodes.IsEmpty())
        return;
    PushUndoSnapshot();
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i])
            m_Nodes[i]->Selected = false;

    for (size_t i = 0; i < m_ClipboardNodes.Num(); ++i)
    {
        TERef<GraphNode> copy = m_ClipboardNodes[i]->Clone();
        copy->Id = 0;
        copy->Position.x += 40.0f;
        copy->Position.y += 40.0f;
        copy->LayoutKey = copy->LayoutKey + "_paste_" + TEString::FromUInt64(m_NextNodeId);
        for (size_t p = 0; p < copy->Inputs.Num(); ++p)
            copy->Inputs[p].Id = 0;
        for (size_t p = 0; p < copy->Outputs.Num(); ++p)
            copy->Outputs[p].Id = 0;
        copy->Selected = true;
        m_SelectedNodeId = AddNode(copy);
    }
    NotifyChanged();
}

void UINodeGraph::DeleteSelectedNodes()
{
    TEArray<uint64> ids;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i] && m_Nodes[i]->Selected)
            ids.Add(m_Nodes[i]->Id);
    if (ids.IsEmpty())
        return;

    PushUndoSnapshot();
    for (size_t i = 0; i < ids.Num(); ++i)
        RemoveNode(ids[i]);
}

void UINodeGraph::DrawToolbar()
{
    auto IconBtn = [&](const char *id, const char *iconPath, const char *fallbackLabel, const char *tooltip) -> bool
    {
        bool clicked = false;
        if (m_TextureResolver)
        {
            GraphSpriteRef sprite = m_TextureResolver(iconPath);
            if (sprite.IsValid())
                clicked = TimeGUI::ImageButton(id, sprite.TextureID, TEVector2(18.0f, 18.0f), sprite.UVMin, sprite.UVMax);
            else
                clicked = TimeGUI::SmallButton(fallbackLabel);
        }
        else
        {
            clicked = TimeGUI::SmallButton(fallbackLabel);
        }
        if (tooltip && TimeGUI::IsItemHovered())
        {
            TimeGUI::BeginTooltip();
            TimeGUI::Text("%s", tooltip);
            TimeGUI::EndTooltip();
        }
        return clicked;
    };

    if (IconBtn("##GraphAutoLayout", "Graph/AutoLayoutIcon", "Auto Layout", "Auto-arrange nodes cleanly"))
    {
        PushUndoSnapshot();
        AutoLayout();
        NotifyChanged();
    }
    TimeGUI::SameLine();
    if (IconBtn("##GraphZoomFit", "Graph/ZoomFitIcon", "Fit", "Zoom to Fit all nodes (F / Home)"))
    {
        ZoomToFit();
    }
    TimeGUI::SameLine();
    if (IconBtn("##GraphAddNote", "Graph/NoteNodeIcon", "+ Note", "Add translucent comment note box"))
    {
        PushUndoSnapshot();
        auto note = CreateRef<NoteGraphNode>("Designer note...");
        note->Position = TEVector2(-m_Pan.x + 80.0f, -m_Pan.y + 80.0f);
        note->LayoutKey = "note:" + TEString::FromUInt64(m_NextNodeId);
        AddNode(note);
        NotifyChanged();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Checkbox("Snap##GraphSnap", &m_SnapToGrid))
    {
        // Snap toggled
    }
    if (TimeGUI::IsItemHovered())
    {
        TimeGUI::BeginTooltip();
        TimeGUI::Text("Snap dragged nodes to 16px grid (hold Shift to bypass)");
        TimeGUI::EndTooltip();
    }

    TimeGUI::SameLine();
    TimeGUI::TextDisabled("  %d%%  |  %zu nodes  %zu links  |  Right-click: Add  Alt+Click pin: Break",
                          static_cast<int32>(m_Zoom * 100.0f + 0.5f), m_Nodes.Num(), m_Links.Num());
    if (!m_DiagnosticsBanner.IsEmpty())
    {
        TimeGUI::SameLine();
        TimeGUI::TextColored(TEColor(1.0f, 0.78f, 0.25f, 1.0f), "  ! %s", m_DiagnosticsBanner.c_str());
    }
}

void UINodeGraph::DrawGrid(TimeGUIDrawList &dl, const TEVector2 &origin, const TEVector2 &size) const
{
    // Deep, calm UE5-inspired canvas charcoal-navy (#0E1117)
    dl.AddRectFilled(origin, TEVector2(origin.x + size.x, origin.y + size.y), TIMEGUI_COL32(14, 17, 23, 255));
    const float minor = 28.0f * m_Zoom;
    if (minor < 8.0f)
        return;

    const float offsetX = m_Pan.x * m_Zoom - static_cast<float>(static_cast<int32>((m_Pan.x * m_Zoom) / minor)) * minor;
    const float offsetY = m_Pan.y * m_Zoom - static_cast<float>(static_cast<int32>((m_Pan.y * m_Zoom) / minor)) * minor;
    const unsigned int minorCol = TIMEGUI_COL32(24, 28, 36, 255);
    const unsigned int majorCol = TIMEGUI_COL32(35, 41, 54, 255);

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
    const unsigned int haloCol = TIMEGUI_COL32(7, 9, 12, 190);

    for (size_t i = 0; i < m_Links.Num(); ++i)
    {
        const GraphLink &l = m_Links[i];
        const GraphNode *nFrom = FindNode(l.FromNodeId);
        const GraphNode *nTo = FindNode(l.ToNodeId);
        const GraphPin *pFrom = nFrom ? nFrom->FindPin(l.FromPinId) : nullptr;
        const GraphPin *pTo = nTo ? nTo->FindPin(l.ToPinId) : nullptr;
        if (!pFrom || !pTo)
            continue;

        TEVector2 a = pFrom->CachedCanvasPos;
        TEVector2 b = pTo->CachedCanvasPos;
        float dist = Abs(b.x - a.x) * 0.5f;
        if (dist < 44.0f * m_Zoom)
            dist = 44.0f * m_Zoom;
        TEVector2 cp1(a.x + dist, a.y);
        TEVector2 cp2(b.x - dist, b.y);

        const bool highlighted = (nFrom && nFrom->Selected) || (nTo && nTo->Selected);
        float baseWidth = (l.IsExec ? 3.0f : 2.4f) * m_Zoom;
        if (highlighted)
            baseWidth += 0.9f * m_Zoom;

        // Dark contrast halo beneath wire so it stays legible over any grid or node
        dl.AddBezierCubic(a, cp1, cp2, b, haloCol, baseWidth + 2.6f * m_Zoom, 24);
        dl.AddBezierCubic(a, cp1, cp2, b, PackGraphColor(pFrom->Color), baseWidth, 24);
    }

    if (m_IsLinking)
    {
        const GraphPin *start = FindPin(m_LinkStartNodeId, m_LinkStartPinId);
        if (start)
        {
            TEVector2 a = start->CachedCanvasPos;
            TEVector2 b = TimeGUI::GetMousePos();
            TEColor wireCol = start->Color;

            uint64 hoverN = 0, hoverP = 0;
            ENodePinDir hoverDir = ENodePinDir::Input;
            ENodePinKind hoverKind = ENodePinKind::Exec;
            if (HitTestPin(b, hoverN, hoverP, hoverDir, hoverKind))
            {
                uint64 fromN = (m_LinkStartDir == ENodePinDir::Output) ? m_LinkStartNodeId : hoverN;
                uint64 fromP = (m_LinkStartDir == ENodePinDir::Output) ? m_LinkStartPinId : hoverP;
                uint64 toN = (m_LinkStartDir == ENodePinDir::Output) ? hoverN : m_LinkStartNodeId;
                uint64 toP = (m_LinkStartDir == ENodePinDir::Output) ? hoverP : m_LinkStartPinId;
                const GraphPin *targetPin = FindPin(hoverN, hoverP);
                TEString reason;
                bool ok = CanConnectPins(fromN, fromP, toN, toP, &reason);
                if (ok && start->Kind == ENodePinKind::Exec && WouldCreateExecCycle(fromN, toN))
                    ok = false;
                if (ok)
                {
                    if (targetPin)
                    {
                        b = targetPin->CachedCanvasPos;
                        dl.AddCircle(b, 10.0f * m_Zoom, TIMEGUI_COL32(80, 235, 160, 240), 16, 2.2f);
                    }
                }
                else
                {
                    wireCol = TEColor(0.95f, 0.30f, 0.30f, 1.0f);
                    if (targetPin)
                        dl.AddCircle(targetPin->CachedCanvasPos, 10.0f * m_Zoom, TIMEGUI_COL32(245, 75, 75, 240), 16,
                                     2.2f);
                }
            }

            float sign = (m_LinkStartDir == ENodePinDir::Output) ? 1.0f : -1.0f;
            float dist = Max(Abs(b.x - a.x) * 0.5f, 44.0f * m_Zoom);
            dl.AddBezierCubic(a, TEVector2(a.x + sign * dist, a.y), TEVector2(b.x - sign * dist, b.y), b, haloCol,
                              5.0f * m_Zoom, 24);
            dl.AddBezierCubic(a, TEVector2(a.x + sign * dist, a.y), TEVector2(b.x - sign * dist, b.y), b,
                              PackGraphColor(wireCol), 2.6f * m_Zoom, 24);
        }
    }
}

bool UINodeGraph::DrawInlinePinWidgets(const TEVector2 &origin, const TEVector2 &canvasSize)
{
    if (m_Zoom < 0.60f)
        return false;

    bool anyInteracted = false;
    const TEVector2 cMax(origin.x + canvasSize.x, origin.y + canvasSize.y);
    auto &io = TimeGUI::GetIO();

    TimeGUI::PushStyleVar(TimeGUIStyleVar_FramePadding, TEVector2(4.0f, 1.5f));
    TimeGUI::PushStyleVar(TimeGUIStyleVar_FrameRounding, 3.0f);
    TimeGUI::PushStyleColor(TimeGUICol_FrameBg, TEColor(0.08f, 0.10f, 0.14f, 0.96f));
    TimeGUI::PushStyleColor(TimeGUICol_FrameBgHovered, TEColor(0.14f, 0.18f, 0.25f, 1.0f));
    TimeGUI::PushStyleColor(TimeGUICol_FrameBgActive, TEColor(0.17f, 0.24f, 0.35f, 1.0f));
    TimeGUI::PushStyleColor(TimeGUICol_Border, TEColor(0.28f, 0.35f, 0.46f, 0.90f));

    for (size_t ni = 0; ni < m_Nodes.Num(); ++ni)
    {
        GraphNode *node = m_Nodes[ni].get();
        if (!node)
            continue;

        // Inline Note header edit when double-clicked
        if (node->IsCommentNote() && node->Id == m_EditingNoteId)
        {
            auto *note = static_cast<NoteGraphNode *>(node);
            TEVector2 sMin = WorldToScreen(note->Position, origin);
            TEVector2 sz = note->MeasureSize(m_Zoom);
            if (sMin.x + sz.x >= origin.x && sMin.x <= cMax.x && sMin.y + sz.y >= origin.y && sMin.y <= cMax.y)
            {
                TimeGUI::SetCursorScreenPos(TEVector2(sMin.x + 28.0f * m_Zoom, sMin.y + 5.0f * m_Zoom));
                TimeGUI::SetNextItemWidth(Max(60.0f, sz.x - 38.0f * m_Zoom));
                TEString editId = "##InlineNote_" + TEString::FromUInt64(note->Id);
                if (TimeGUI::InputText(editId, note->NoteText))
                    NotifyChanged();
                if (TimeGUI::IsItemHovered() || TimeGUI::IsItemActive())
                    anyInteracted = true;
                if (TimeGUI::IsKeyPressed(TimeGUIKey_Enter) || TimeGUI::IsKeyPressed(TimeGUIKey_Escape))
                    m_EditingNoteId = 0;
            }
            continue;
        }

        if (node->IsCommentNote())
            continue;

        for (size_t pi = 0; pi < node->Inputs.Num(); ++pi)
        {
            GraphPin &pin = node->Inputs[pi];
            if (!pin.HasInlineWidgetRect || IsPinConnected(pin.Id))
                continue;

            // Skip widgets completely outside visible canvas
            if (pin.CachedInlinePos.x + pin.CachedInlineSize.x < origin.x || pin.CachedInlinePos.x > cMax.x ||
                pin.CachedInlinePos.y + pin.CachedInlineSize.y < origin.y || pin.CachedInlinePos.y > cMax.y)
                continue;

            TimeGUI::SetCursorScreenPos(pin.CachedInlinePos);
            TEString wid = "##PinW_" + TEString::FromUInt64(pin.Id);
            TEString lowerType = pin.TypeName.ToLower();

            if (!pin.EnumOptions.IsEmpty())
            {
                TimeGUI::SetNextItemWidth(pin.CachedInlineSize.x);
                if (TimeGUI::BeginCombo(wid, pin.InlineDefaultValue))
                {
                    anyInteracted = true;
                    for (size_t e = 0; e < pin.EnumOptions.Num(); ++e)
                    {
                        bool sel = (pin.InlineDefaultValue == pin.EnumOptions[e]);
                        if (TimeGUI::Selectable(pin.EnumOptions[e], sel))
                        {
                            PushUndoSnapshot();
                            pin.InlineDefaultValue = pin.EnumOptions[e];
                            NotifyChanged();
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
            else if (lowerType == "bool" || lowerType == "boolean")
            {
                TEString lv = pin.InlineDefaultValue.Trim().ToLower();
                bool bVal = (lv == "true" || lv == "1");
                if (TimeGUI::Checkbox(wid, &bVal))
                {
                    PushUndoSnapshot();
                    pin.InlineDefaultValue = bVal ? "true" : "false";
                    NotifyChanged();
                }
            }
            else if (lowerType == "int" || lowerType == "int32" || lowerType == "int64" || lowerType == "uint32" ||
                     lowerType == "uint64")
            {
                int32 iVal = 0;
                TimeGUI::SetNextItemWidth(pin.CachedInlineSize.x);
                if (IsPlainIntLiteral(pin.InlineDefaultValue, iVal))
                {
                    int32 prev = iVal;
                    if (TimeGUI::DragInt(wid, &iVal, io.KeyCtrl ? 5.0f : 0.5f))
                    {
                        if (iVal != prev)
                        {
                            pin.InlineDefaultValue = TEString::FromInt(iVal);
                            NotifyChanged();
                        }
                    }
                }
                else if (TimeGUI::InputText(wid, pin.InlineDefaultValue))
                {
                    NotifyChanged();
                }
            }
            else if (lowerType == "float" || lowerType == "float32" || lowerType == "float64" ||
                     lowerType == "double" || lowerType == "number")
            {
                float fVal = 0.0f;
                TimeGUI::SetNextItemWidth(pin.CachedInlineSize.x);
                if (IsPlainFloatLiteral(pin.InlineDefaultValue, fVal))
                {
                    float step = io.KeyShift ? 0.01f : (io.KeyCtrl ? 1.0f : 0.1f);
                    if (TimeGUI::DragFloat(wid, &fVal, step, 0.0f, 0.0f, "%.2f"))
                    {
                        pin.InlineDefaultValue = TEString::FromFloat(fVal, 2);
                        NotifyChanged();
                    }
                }
                else if (TimeGUI::InputText(wid, pin.InlineDefaultValue))
                {
                    NotifyChanged();
                }
            }
            else if (lowerType == "vec2" || lowerType == "tevector2")
            {
                float v[2] = {0.0f, 0.0f};
                if (ParseFloatTuple(pin.InlineDefaultValue, v, 2))
                {
                    float halfW = Max(28.0f, (pin.CachedInlineSize.x - 4.0f) * 0.5f);
                    TimeGUI::SetNextItemWidth(halfW);
                    bool changed = TimeGUI::DragFloat(wid + "_x", &v[0], 0.1f, 0.0f, 0.0f, "X:%.1f");
                    if (TimeGUI::IsItemHovered() || TimeGUI::IsItemActive())
                        anyInteracted = true;
                    TimeGUI::SameLine(0.0f, 4.0f);
                    TimeGUI::SetNextItemWidth(halfW);
                    changed |= TimeGUI::DragFloat(wid + "_y", &v[1], 0.1f, 0.0f, 0.0f, "Y:%.1f");
                    if (changed)
                    {
                        pin.InlineDefaultValue = "TEVector2(" + TEString::FromFloat(v[0], 2) + ", " +
                                                 TEString::FromFloat(v[1], 2) + ")";
                        NotifyChanged();
                    }
                }
                else
                {
                    TimeGUI::SetNextItemWidth(pin.CachedInlineSize.x);
                    if (TimeGUI::InputText(wid, pin.InlineDefaultValue))
                        NotifyChanged();
                }
            }
            else if (lowerType == "vec3" || lowerType == "tevector" || lowerType == "vector")
            {
                float v[3] = {0.0f, 0.0f, 0.0f};
                if (ParseFloatTuple(pin.InlineDefaultValue, v, 3))
                {
                    float thirdW = Max(24.0f, (pin.CachedInlineSize.x - 8.0f) / 3.0f);
                    TimeGUI::SetNextItemWidth(thirdW);
                    bool changed = TimeGUI::DragFloat(wid + "_x", &v[0], 0.1f, 0.0f, 0.0f, "X:%.1f");
                    if (TimeGUI::IsItemHovered() || TimeGUI::IsItemActive())
                        anyInteracted = true;
                    TimeGUI::SameLine(0.0f, 4.0f);
                    TimeGUI::SetNextItemWidth(thirdW);
                    changed |= TimeGUI::DragFloat(wid + "_y", &v[1], 0.1f, 0.0f, 0.0f, "Y:%.1f");
                    if (TimeGUI::IsItemHovered() || TimeGUI::IsItemActive())
                        anyInteracted = true;
                    TimeGUI::SameLine(0.0f, 4.0f);
                    TimeGUI::SetNextItemWidth(thirdW);
                    changed |= TimeGUI::DragFloat(wid + "_z", &v[2], 0.1f, 0.0f, 0.0f, "Z:%.1f");
                    if (changed)
                    {
                        pin.InlineDefaultValue = "TEVector(" + TEString::FromFloat(v[0], 2) + ", " +
                                                 TEString::FromFloat(v[1], 2) + ", " + TEString::FromFloat(v[2], 2) +
                                                 ")";
                        NotifyChanged();
                    }
                }
                else
                {
                    TimeGUI::SetNextItemWidth(pin.CachedInlineSize.x);
                    if (TimeGUI::InputText(wid, pin.InlineDefaultValue))
                        NotifyChanged();
                }
            }
            else if (lowerType == "color" || lowerType == "tecolor")
            {
                float col[4] = {1.0f, 1.0f, 1.0f, 1.0f};
                ParseFloatTuple(pin.InlineDefaultValue, col, 4);
                if (TimeGUI::ColorEdit4(wid, col, TimeGUIColorEditFlags_NoInputs | TimeGUIColorEditFlags_NoLabel))
                {
                    pin.InlineDefaultValue = "TEColor(" + TEString::FromFloat(col[0], 2) + ", " +
                                             TEString::FromFloat(col[1], 2) + ", " + TEString::FromFloat(col[2], 2) +
                                             ", " + TEString::FromFloat(col[3], 2) + ")";
                    NotifyChanged();
                }
            }
            else
            {
                TimeGUI::SetNextItemWidth(pin.CachedInlineSize.x);
                if (TimeGUI::InputText(wid, pin.InlineDefaultValue))
                    NotifyChanged();
            }

            if (TimeGUI::IsItemHovered())
            {
                anyInteracted = true;
                if (pin.InlineDefaultValue.Length() > 14)
                {
                    TimeGUI::BeginTooltip();
                    TimeGUI::Text("%s (%s): %s", pin.Name.c_str(), pin.TypeName.c_str(),
                                  pin.InlineDefaultValue.c_str());
                    TimeGUI::EndTooltip();
                }
            }
            if (TimeGUI::IsItemActive())
                anyInteracted = true;
        }
    }

    TimeGUI::PopStyleColor(4);
    TimeGUI::PopStyleVar(2);
    return anyInteracted;
}

bool UINodeGraph::HitTestPin(const TEVector2 &mousePos, uint64 &outNodeId, uint64 &outPinId, ENodePinDir &outDir,
                             ENodePinKind &outKind) const
{
    const float hitR = 11.5f * m_Zoom;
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
        if (m_PendingWireConnect)
            TimeGUI::TextColored(TEColor(0.45f, 0.85f, 1.0f, 1.0f), "Add Compatible Node (auto-connect)");
        else
            TimeGUI::TextDisabled("Add Node");

        TimeGUI::SetNextItemWidth(280.0f);
        TimeGUI::InputTextWithHint("##PaletteFilter", "Search reflected functions, vars, flow...", m_PaletteSearch);
        TimeGUI::Separator();

        TEString filterLower = m_PaletteSearch.ToLower();
        TEString lastCat;
        int32 shown = 0;
        const int32 kMaxShown = 64;

        for (size_t i = 0; i < m_Palette.Num() && shown < kMaxShown; ++i)
        {
            const GraphPaletteEntry &entry = m_Palette[i];
            if (m_PendingWireConnect)
            {
                // Filter out comment notes and pure-only nodes when dragging an Exec wire
                if (entry.Role == EGraphNodeRole::Note)
                    continue;
                if (m_PendingWireKind == ENodePinKind::Exec &&
                    (entry.IsPure || entry.Role == EGraphNodeRole::Operator || entry.Role == EGraphNodeRole::Literal ||
                     entry.Role == EGraphNodeRole::GetProperty))
                    continue;
            }

            if (!filterLower.IsEmpty() && !entry.Label.ToLower().Contains(filterLower) &&
                !entry.Category.ToLower().Contains(filterLower))
                continue;

            if (entry.Category != lastCat)
            {
                lastCat = entry.Category;
                TimeGUI::TextColored(TEColor(0.45f, 0.78f, 1.0f, 1.0f), "%s", lastCat.c_str());
            }

            bool dupEvent = false;
            if (entry.Role == EGraphNodeRole::Event)
            {
                TEString sym = entry.FactoryKey.StartsWith("event:") ? entry.FactoryKey.Mid(6) : entry.Label;
                dupEvent = HasEventNode(sym);
            }

            if (dupEvent)
                TimeGUI::BeginDisabled(true);
            TEString itemLabel = "  " + entry.Label + (dupEvent ? " (in graph)" : "") + "##" + entry.FactoryKey + "_" +
                                 TEString::FromInt(shown);
            bool picked = TimeGUI::Selectable(itemLabel);
            if (dupEvent)
                TimeGUI::EndDisabled();

            if (!dupEvent && picked)
            {
                PushUndoSnapshot();
                if (OnCreateNodeFromPalette)
                {
                    TERef<GraphNode> created = OnCreateNodeFromPalette(entry, m_PaletteWorldPos);
                    if (created)
                    {
                        created->Position = m_PaletteWorldPos;
                        uint64 newId = AddNode(created);

                        // Auto-connect if spawned by dragging a wire into empty canvas
                        if (m_PendingWireConnect)
                        {
                            const auto &targetPins =
                                (m_PendingWireDir == ENodePinDir::Output) ? created->Inputs : created->Outputs;
                            for (size_t p = 0; p < targetPins.Num(); ++p)
                            {
                                if (targetPins[p].Kind == m_PendingWireKind)
                                {
                                    uint64 fN = (m_PendingWireDir == ENodePinDir::Output) ? m_PendingWireNodeId : newId;
                                    uint64 fP =
                                        (m_PendingWireDir == ENodePinDir::Output) ? m_PendingWirePinId : targetPins[p].Id;
                                    uint64 tN = (m_PendingWireDir == ENodePinDir::Output) ? newId : m_PendingWireNodeId;
                                    uint64 tP =
                                        (m_PendingWireDir == ENodePinDir::Output) ? targetPins[p].Id : m_PendingWirePinId;
                                    AddLink(fN, fP, tN, tP);
                                    break;
                                }
                            }
                        }
                        NotifyChanged();
                    }
                }
                m_PendingWireConnect = false;
                TimeGUI::CloseCurrentPopup();
            }
            ++shown;
        }

        if (shown == 0)
            TimeGUI::TextDisabled("No matching nodes.");
        TimeGUI::EndPopup();
    }
    else
    {
        m_PendingWireConnect = false;
    }
}

void UINodeGraph::DrawNodeContextMenu()
{
    if (m_OpenNodeContextRequested)
    {
        TimeGUI::OpenPopup("##UINodeGraphNodeCtx");
        m_OpenNodeContextRequested = false;
    }

    if (TimeGUI::BeginPopup("##UINodeGraphNodeCtx"))
    {
        GraphNode *node = FindNode(m_ContextNodeId);
        if (!node)
        {
            TimeGUI::EndPopup();
            return;
        }

        TimeGUI::TextColored(node->HeaderColor, "%s", node->Title.c_str());
        TimeGUI::Separator();

        if (TimeGUI::MenuItem("Duplicate (Ctrl+D)"))
        {
            DuplicateSelectedNodes();
        }
        if (TimeGUI::MenuItem("Break All Links"))
        {
            PushUndoSnapshot();
            BreakLinksForNode(node->Id);
        }
        if (TimeGUI::MenuItem("Delete (Del)"))
        {
            DeleteSelectedNodes();
        }

        TimeGUI::Separator();
        TimeGUI::TextDisabled("Header Color Tint");
        struct TintPreset
        {
            const char *Name;
            TEColor Col;
        };
        static const TintPreset kPresets[] = {
            {"Default", TEColor(0, 0, 0, 0)},
            {"Crimson", TEColor(0.788f, 0.165f, 0.165f, 1.0f)},
            {"Cobalt", TEColor(0.098f, 0.443f, 0.761f, 1.0f)},
            {"Teal", TEColor(0.043f, 0.447f, 0.522f, 1.0f)},
            {"Slate-Blue", TEColor(0.212f, 0.310f, 0.780f, 1.0f)},
            {"Violet", TEColor(0.439f, 0.282f, 0.910f, 1.0f)},
            {"Forest", TEColor(0.169f, 0.541f, 0.243f, 1.0f)},
            {"Amber", TEColor(0.902f, 0.467f, 0.0f, 1.0f)},
        };
        for (size_t i = 0; i < sizeof(kPresets) / sizeof(kPresets[0]); ++i)
        {
            if (TimeGUI::MenuItem(kPresets[i].Name))
            {
                PushUndoSnapshot();
                if (i == 0)
                {
                    node->HasCustomColor = false;
                    node->HeaderColor = GetHeaderColorForRole(node->Role);
                }
                else
                {
                    node->HasCustomColor = true;
                    node->HeaderColor = kPresets[i].Col;
                }
                NotifyChanged();
            }
        }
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
    if (!sel->Subtitle.IsEmpty())
    {
        TimeGUI::SameLine();
        TimeGUI::TextDisabled("(%s)", sel->Subtitle.c_str());
    }
    if (!sel->WarningText.IsEmpty())
    {
        TimeGUI::SameLine();
        TimeGUI::TextColored(TEColor(1.0f, 0.80f, 0.28f, 1.0f), "  ! %s", sel->WarningText.c_str());
    }

    if (sel->IsCommentNote())
    {
        auto *note = static_cast<NoteGraphNode *>(sel);
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(260.0f);
        if (TimeGUI::InputText("##NoteEdit", note->NoteText))
            NotifyChanged();
    }
    TimeGUI::PopID();
}

void UINodeGraph::DrawSelf()
{
    TimeGUI::PushID(m_ID);
    DrawToolbar();

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float barReserve = m_SelectedNodeId != 0 ? 30.0f : 0.0f;
    TEVector2 canvasSize(avail.x > 64.0f ? avail.x : 64.0f,
                         (avail.y - barReserve) > 64.0f ? (avail.y - barReserve) : 64.0f);
    m_LastCanvasSize = canvasSize;

    // Deferred first-frame framing: open cleanly at 100% zoom (or >= 85% if wide) so inline controls are always active!
    if (m_PendingInitialFrame && canvasSize.x > 100.0f && canvasSize.y > 100.0f)
    {
        m_PendingInitialFrame = false;
        if (m_Nodes.IsEmpty())
        {
            m_Zoom = 1.0f;
            m_Pan = TEVector2(48.0f, 48.0f);
        }
        else
        {
            float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
            {
                if (!m_Nodes[i])
                    continue;
                TEVector2 nSz = m_Nodes[i]->MeasureSize(1.0f);
                if (m_Nodes[i]->Position.x < minX)
                    minX = m_Nodes[i]->Position.x;
                if (m_Nodes[i]->Position.y < minY)
                    minY = m_Nodes[i]->Position.y;
                if (m_Nodes[i]->Position.x + nSz.x > maxX)
                    maxX = m_Nodes[i]->Position.x + nSz.x;
                if (m_Nodes[i]->Position.y + nSz.y > maxY)
                    maxY = m_Nodes[i]->Position.y + nSz.y;
            }
            float contentW = Max(120.0f, maxX - minX);
            float contentH = Max(80.0f, maxY - minY);
            float fitZoom = Min((canvasSize.x - 64.0f) / contentW, (canvasSize.y - 64.0f) / contentH);
            if (fitZoom > 1.0f)
                fitZoom = 1.0f;
            if (fitZoom < 0.85f)
                fitZoom = 0.85f;
            m_Zoom = fitZoom;
            m_Pan.x = 36.0f / m_Zoom - minX;
            m_Pan.y = 36.0f / m_Zoom - minY;
        }
    }

    TEVector2 origin = TimeGUI::GetCursorScreenPos();
    TimeGUI::InvisibleButton("##GraphCanvas", canvasSize);
    const bool canvasHovered = TimeGUI::IsItemHovered();
    const bool canvasFocused = TimeGUI::IsItemFocused() || canvasHovered;

    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.PushClipRect(origin, TEVector2(origin.x + canvasSize.x, origin.y + canvasSize.y), true);

    DrawGrid(dl, origin, canvasSize);

    if (m_Nodes.IsEmpty())
    {
        TEString hint = "Right-click to add nodes or switch to Code View";
        TEVector2 hSz = TimeGUI::CalcTextSize(hint);
        dl.AddText(TEVector2(origin.x + (canvasSize.x - hSz.x) * 0.5f, origin.y + (canvasSize.y - hSz.y) * 0.5f),
                   TIMEGUI_COL32(125, 138, 158, 210), hint);
    }

    auto IsConnFn = [this](uint64 pinId) { return IsPinConnected(pinId); };

    // Pass 1: NoteGraphNode frames in background
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->IsCommentNote())
            m_Nodes[i]->Draw(dl, origin, m_Pan, m_Zoom, m_Nodes[i]->Id == m_HoveredNodeId, m_TextureResolver, IsConnFn);
    }

    // Pass 2: Dark-haloed high-contrast Bezier wires
    DrawLinks(dl, origin);

    // Pass 3: Foreground nodes (draws pins & caches pin + inline widget rects)
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && !m_Nodes[i]->IsCommentNote())
            m_Nodes[i]->Draw(dl, origin, m_Pan, m_Zoom, m_Nodes[i]->Id == m_HoveredNodeId, m_TextureResolver, IsConnFn);
    }

    // Pass 4: Marquee selection box overlay
    if (m_IsMarqueeSelecting)
    {
        TEVector2 rMin(Min(m_MarqueeStart.x, m_MarqueeEnd.x), Min(m_MarqueeStart.y, m_MarqueeEnd.y));
        TEVector2 rMax(Max(m_MarqueeStart.x, m_MarqueeEnd.x), Max(m_MarqueeStart.y, m_MarqueeEnd.y));
        dl.AddRectFilled(rMin, rMax, TIMEGUI_COL32(56, 152, 240, 42), 2.0f);
        dl.AddRect(rMin, rMax, TIMEGUI_COL32(72, 184, 255, 220), 2.0f, 0, 1.5f);
    }

    // Pass 5: Live interactive in-node value boxes & checkboxes (UE5 parity)
    const bool inlineWidgetUsed = DrawInlinePinWidgets(origin, canvasSize);

    // Interaction
    auto &io = TimeGUI::GetIO();
    const TEVector2 mouse = TimeGUI::GetMousePos();
    const bool mouseInCanvas = (mouse.x >= origin.x && mouse.x <= origin.x + canvasSize.x && mouse.y >= origin.y &&
                                mouse.y <= origin.y + canvasSize.y);

    if (canvasHovered && !inlineWidgetUsed && Abs(io.MouseWheel) > 0.001f)
    {
        TEVector2 before = ScreenToWorld(mouse, origin);
        SetZoom(m_Zoom + io.MouseWheel * 0.1f);
        TEVector2 after = ScreenToWorld(mouse, origin);
        m_Pan.x += (after.x - before.x);
        m_Pan.y += (after.y - before.y);
    }

    // Panning (middle mouse or Alt + left mouse when not clicking a pin)
    if (mouseInCanvas && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Middle))
    {
        m_IsPanning = true;
    }
    if (m_IsPanning)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Middle))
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
    auto FindNodeAtScreen = [&](const TEVector2 &pt, bool &outExpand, bool &outResize, bool &outHeader) -> GraphNode *
    {
        outExpand = false;
        outResize = false;
        outHeader = false;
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
                    if (pt.y <= sMin.y + 34.0f * m_Zoom)
                        outHeader = true;
                    if (n->IsCommentNote() && pt.x >= sMax.x - 20.0f * m_Zoom && pt.y >= sMax.y - 20.0f * m_Zoom)
                        outResize = true;
                    if (n->CanExpandPins() && pt.x >= n->CachedExpandBtnMin.x && pt.x <= n->CachedExpandBtnMax.x &&
                        pt.y >= n->CachedExpandBtnMin.y && pt.y <= n->CachedExpandBtnMax.y)
                        outExpand = true;
                    return n;
                }
            }
        }
        return nullptr;
    };

    bool hitExpand = false;
    bool hitResize = false;
    bool hitHeader = false;
    GraphNode *hoveredNode =
        (mouseInCanvas && !inlineWidgetUsed) ? FindNodeAtScreen(mouse, hitExpand, hitResize, hitHeader) : nullptr;
    if (hoveredNode)
        m_HoveredNodeId = hoveredNode->Id;

    // Hover pin tooltip (shows full type, default, and Alt+Click hint)
    if (mouseInCanvas && !inlineWidgetUsed && !m_IsLinking && m_DraggingNodeId == 0)
    {
        uint64 hNodeId = 0, hPinId = 0;
        ENodePinDir hDir = ENodePinDir::Input;
        ENodePinKind hKind = ENodePinKind::Data;
        if (HitTestPin(mouse, hNodeId, hPinId, hDir, hKind))
        {
            if (const GraphPin *hp = FindPin(hNodeId, hPinId))
            {
                TimeGUI::BeginTooltip();
                TimeGUI::Text("%s (%s)", hp->Name.c_str(), hp->TypeName.c_str());
                if (!hp->InlineDefaultValue.IsEmpty() && !IsPinConnected(hp->Id))
                    TimeGUI::TextDisabled("Default: %s", hp->InlineDefaultValue.c_str());
                if (IsPinConnected(hp->Id))
                    TimeGUI::TextDisabled("Alt + Left-Click to break link(s)");
                TimeGUI::EndTooltip();
            }
        }
    }

    // Left click: Alt+Click pin break, pin linking, double-click note edit, expand, resize, select/group-drag, marquee
    if (mouseInCanvas && !inlineWidgetUsed && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Left))
    {
        m_EditingNoteId = 0;

        uint64 pNodeId = 0, pPinId = 0;
        ENodePinDir pDir = ENodePinDir::Output;
        ENodePinKind pKind = ENodePinKind::Exec;
        if (HitTestPin(mouse, pNodeId, pPinId, pDir, pKind))
        {
            if (io.KeyAlt)
            {
                PushUndoSnapshot();
                BreakLinksForPin(pNodeId, pPinId);
            }
            else
            {
                m_IsLinking = true;
                m_LinkStartNodeId = pNodeId;
                m_LinkStartPinId = pPinId;
                m_LinkStartDir = pDir;
                m_LinkStartKind = pKind;
            }
        }
        else if (hoveredNode)
        {
            if (hoveredNode->IsCommentNote() && hitHeader && TimeGUI::IsMouseDoubleClicked(TimeGUIMouseButton_Left))
            {
                m_EditingNoteId = hoveredNode->Id;
            }
            else
            {
                if (io.KeyShift || io.KeyCtrl)
                {
                    hoveredNode->Selected = !hoveredNode->Selected;
                }
                else if (!hoveredNode->Selected)
                {
                    for (size_t i = 0; i < m_Nodes.Num(); ++i)
                        if (m_Nodes[i])
                            m_Nodes[i]->Selected = (m_Nodes[i]->Id == hoveredNode->Id);
                }
                m_SelectedNodeId = hoveredNode->Selected ? hoveredNode->Id : 0;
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
                    m_GroupDragStartPositions.Clear();
                    for (size_t i = 0; i < m_Nodes.Num(); ++i)
                        if (m_Nodes[i] && m_Nodes[i]->Selected)
                            m_GroupDragStartPositions[m_Nodes[i]->Id] = m_Nodes[i]->Position;
                    m_UndoPushedForDrag = false;
                }
            }
        }
        else
        {
            if (!io.KeyShift && !io.KeyCtrl)
            {
                for (size_t i = 0; i < m_Nodes.Num(); ++i)
                    if (m_Nodes[i])
                        m_Nodes[i]->Selected = false;
                m_SelectedNodeId = 0;
            }
            m_IsMarqueeSelecting = true;
            m_MarqueeStart = mouse;
            m_MarqueeEnd = mouse;
        }
    }

    // Marquee selection drag
    if (m_IsMarqueeSelecting)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
        {
            m_MarqueeEnd = mouse;
            TEVector2 rMin(Min(m_MarqueeStart.x, m_MarqueeEnd.x), Min(m_MarqueeStart.y, m_MarqueeEnd.y));
            TEVector2 rMax(Max(m_MarqueeStart.x, m_MarqueeEnd.x), Max(m_MarqueeStart.y, m_MarqueeEnd.y));
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
            {
                if (!m_Nodes[i])
                    continue;
                TEVector2 nMin = WorldToScreen(m_Nodes[i]->Position, origin);
                TEVector2 nSz = m_Nodes[i]->MeasureSize(m_Zoom);
                TEVector2 nMax(nMin.x + nSz.x, nMin.y + nSz.y);
                bool overlaps = !(nMax.x < rMin.x || nMin.x > rMax.x || nMax.y < rMin.y || nMin.y > rMax.y);
                m_Nodes[i]->Selected = overlaps;
                if (overlaps)
                    m_SelectedNodeId = m_Nodes[i]->Id;
            }
        }
        else
        {
            m_IsMarqueeSelecting = false;
        }
    }

    // Group node drag (with optional 16px grid snap; Shift temporarily bypasses)
    if (m_DraggingNodeId != 0)
    {
        if (TimeGUI::IsMouseDown(TimeGUIMouseButton_Left))
        {
            TEVector2 delta((mouse.x - m_DragStartMouse.x) / m_Zoom, (mouse.y - m_DragStartMouse.y) / m_Zoom);
            if (!m_UndoPushedForDrag && (Abs(delta.x) > 1.0f || Abs(delta.y) > 1.0f))
            {
                PushUndoSnapshot();
                m_UndoPushedForDrag = true;
            }
            const bool doSnap = m_SnapToGrid && !io.KeyShift;
            for (size_t i = 0; i < m_Nodes.Num(); ++i)
            {
                if (!m_Nodes[i])
                    continue;
                const TEVector2 *origPos = m_GroupDragStartPositions.Find(m_Nodes[i]->Id);
                if (!origPos)
                    continue;
                float nx = origPos->x + delta.x;
                float ny = origPos->y + delta.y;
                if (doSnap)
                {
                    nx = SnapValue(nx, kGridSnapSize);
                    ny = SnapValue(ny, kGridSnapSize);
                }
                m_Nodes[i]->Position = TEVector2(nx, ny);
            }
        }
        else
        {
            if (m_UndoPushedForDrag)
                NotifyChanged();
            m_DraggingNodeId = 0;
            m_GroupDragStartPositions.Clear();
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
                rn->Size = TEVector2(Max(140.0f, m_DragStartNoteSize.x + delta.x),
                                     Max(72.0f, m_DragStartNoteSize.y + delta.y));
            }
        }
        else
        {
            if (m_UndoPushedForDrag)
                NotifyChanged();
            m_ResizingNoteId = 0;
        }
    }

    // Wire release: connect to pin, OR drop on empty canvas to open compatible Add Node palette!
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
            bool ok = CanConnectPins(fromN, fromP, toN, toP, &reason);
            if (ok && m_LinkStartKind == ENodePinKind::Exec && WouldCreateExecCycle(fromN, toN))
            {
                ok = false;
                reason = "Cannot create an execution cycle.";
            }
            if (ok)
            {
                PushUndoSnapshot();
                if (AddLink(fromN, fromP, toN, toP, &reason))
                {
                    m_DiagnosticsBanner = "";
                    NotifyChanged();
                }
            }
            else if (!reason.IsEmpty())
            {
                m_DiagnosticsBanner = reason;
            }
        }
        else if (mouseInCanvas)
        {
            // UE5 workflow: drop wire into empty space -> filtered searchable Add Node palette + auto-connect
            m_PendingWireConnect = true;
            m_PendingWireNodeId = m_LinkStartNodeId;
            m_PendingWirePinId = m_LinkStartPinId;
            m_PendingWireDir = m_LinkStartDir;
            m_PendingWireKind = m_LinkStartKind;
            m_PaletteWorldPos = ScreenToWorld(mouse, origin);
            m_PaletteSearch = "";
            m_OpenPaletteRequested = true;
        }
        m_IsLinking = false;
    }

    // Right click: Node context menu (on node) or searchable Add Node palette (on empty canvas)
    if (mouseInCanvas && !inlineWidgetUsed && TimeGUI::IsMouseClicked(TimeGUIMouseButton_Right))
    {
        if (hoveredNode)
        {
            if (!hoveredNode->Selected)
            {
                for (size_t i = 0; i < m_Nodes.Num(); ++i)
                    if (m_Nodes[i])
                        m_Nodes[i]->Selected = (m_Nodes[i]->Id == hoveredNode->Id);
                m_SelectedNodeId = hoveredNode->Id;
            }
            m_ContextNodeId = hoveredNode->Id;
            m_OpenNodeContextRequested = true;
        }
        else
        {
            m_PendingWireConnect = false;
            m_PaletteWorldPos = ScreenToWorld(mouse, origin);
            m_PaletteSearch = "";
            m_OpenPaletteRequested = true;
        }
    }

    // Keyboard shortcuts (guarded by !io.WantTextInput)
    if (canvasFocused && !io.WantTextInput && m_EditingNoteId == 0)
    {
        if (TimeGUI::IsKeyPressed(TimeGUIKey_Delete))
        {
            DeleteSelectedNodes();
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_Z))
        {
            Undo();
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_Y))
        {
            Redo();
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_D))
        {
            DuplicateSelectedNodes();
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_C))
        {
            CopySelectedNodes();
        }
        else if (io.KeyCtrl && TimeGUI::IsKeyPressed(TimeGUIKey_V))
        {
            PasteCopiedNodes();
        }
        else if (TimeGUI::IsKeyPressed(TimeGUIKey_F) || TimeGUI::IsKeyPressed(TimeGUIKey_Home))
        {
            ZoomToFit();
        }
    }

    dl.PopClipRect();

    DrawPalettePopup();
    DrawNodeContextMenu();
    DrawSelectedNodeInspectorPopup();
    TimeGUI::PopID();
}
