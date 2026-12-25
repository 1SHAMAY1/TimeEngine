#include "PreRequisites.h"
#include "Widgets/GraphNodes.hpp"

namespace
{
static constexpr const char *kNodeBodyTex = "Graph/Nodes/NodeBody";
static constexpr const char *kNodeHeaderTex = "Graph/Nodes/NodeHeader";
static constexpr const char *kNodeGlowTex = "Graph/Nodes/NodeGlow";
static constexpr const char *kNodeOpBadgeTex = "Graph/Nodes/NodeOperatorBadge";
static constexpr const char *kNoteFrameTex = "Graph/Nodes/NoteFrame";
static constexpr const char *kExecPinTex = "Graph/Pins/ExecPin";
static constexpr const char *kExecPinFilledTex = "Graph/Pins/ExecPinFilled";
static constexpr const char *kDataPinTex = "Graph/Pins/DataPin";
static constexpr const char *kDataPinFilledTex = "Graph/Pins/DataPinFilled";

static GraphSpriteRef ResolveTex(const GraphTextureResolverFn &resolver, const char *path)
{
    return resolver ? resolver(path) : GraphSpriteRef{};
}

static GraphSpriteRef ResolveTexStr(const GraphTextureResolverFn &resolver, const TEString &path)
{
    return (resolver && !path.IsEmpty()) ? resolver(path) : GraphSpriteRef{};
}

static void DrawTintedNineSliceOrRect(TimeGUIDrawList &dl, const GraphTextureResolverFn &resolver, const char *path,
                                      const TEVector2 &pos, const TEVector2 &size, const TEVector4 &margins,
                                      const TEVector2 &texSize, const TEColor &tint, float fallbackRounding)
{
    GraphSpriteRef sprite = ResolveTex(resolver, path);
    if (sprite.IsValid())
    {
        TimeGUI::DrawImageNineSlice(sprite.TextureID, pos, size, margins,
                                    sprite.PixelSize.x > 0.0f ? sprite.PixelSize : texSize,
                                    TEVector4(tint.r, tint.g, tint.b, tint.a), sprite.UVMin, sprite.UVMax);
    }
    else
    {
        dl.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), PackGraphColor(tint), fallbackRounding);
    }
}
} // namespace

uint32 PackGraphColor(const TEColor &c, float alphaScale)
{
    auto ToByte = [](float v) -> unsigned int
    {
        if (v < 0.0f)
            v = 0.0f;
        if (v > 1.0f)
            v = 1.0f;
        return static_cast<unsigned int>(v * 255.0f + 0.5f);
    };
    return TIMEGUI_COL32(ToByte(c.r), ToByte(c.g), ToByte(c.b), ToByte(c.a * alphaScale));
}

TEColor GetPinColorForType(const TEString &typeName, ENodePinKind kind)
{
    if (kind == ENodePinKind::Exec)
        return TEColor(0.97f, 0.98f, 0.99f, 1.0f); // Crisp white

    TEString lower = typeName.ToLower();
    if (lower == "bool" || lower == "boolean")
        return TEColor(0.90f, 0.24f, 0.24f, 1.0f); // Red
    if (lower == "int" || lower == "int32" || lower == "int64" || lower == "uint32" || lower == "uint64")
        return TEColor(0.22f, 0.70f, 0.67f, 1.0f); // Cyan
    if (lower == "float" || lower == "float32" || lower == "float64" || lower == "double" || lower == "number")
        return TEColor(0.28f, 0.73f, 0.47f, 1.0f); // Green
    if (lower == "string" || lower == "testring" || lower == "text")
        return TEColor(0.84f, 0.25f, 0.55f, 1.0f); // Magenta
    if (lower == "vec2" || lower == "tevector2" || lower == "vec3" || lower == "tevector" || lower == "vector")
        return TEColor(0.93f, 0.79f, 0.29f, 1.0f); // Amber
    if (lower == "entity" || lower == "object" || lower == "asset" || lower == "class")
        return TEColor(0.26f, 0.60f, 0.88f, 1.0f); // Sky Blue
    return TEColor(0.63f, 0.68f, 0.75f, 1.0f);     // Neutral light gray
}

void GraphNode::CopyBaseTo(GraphNode &dst) const
{
    dst.Id = Id;
    dst.LayoutKey = LayoutKey;
    dst.Title = Title;
    dst.Subtitle = Subtitle;
    dst.Category = Category;
    dst.IconPath = IconPath;
    dst.SymbolName = SymbolName;
    dst.OwnerType = OwnerType;
    dst.Metadata = Metadata;
    dst.WarningText = WarningText;
    dst.Kind = Kind;
    dst.Role = Role;
    dst.HeaderColor = HeaderColor;
    dst.Position = Position;
    dst.Size = Size;
    dst.Selected = Selected;
    dst.HasCustomColor = HasCustomColor;
    dst.Inputs = Inputs;
    dst.Outputs = Outputs;
}

TERef<GraphNode> GraphNode::Clone() const
{
    auto copy = CreateRef<GraphNode>();
    CopyBaseTo(*copy);
    return copy;
}

GraphPin *GraphNode::FindPin(uint64 pinId)
{
    for (size_t i = 0; i < Inputs.Num(); ++i)
        if (Inputs[i].Id == pinId)
            return &Inputs[i];
    for (size_t i = 0; i < Outputs.Num(); ++i)
        if (Outputs[i].Id == pinId)
            return &Outputs[i];
    return nullptr;
}

const GraphPin *GraphNode::FindPin(uint64 pinId) const
{
    for (size_t i = 0; i < Inputs.Num(); ++i)
        if (Inputs[i].Id == pinId)
            return &Inputs[i];
    for (size_t i = 0; i < Outputs.Num(); ++i)
        if (Outputs[i].Id == pinId)
            return &Outputs[i];
    return nullptr;
}

GraphPin *GraphNode::FindPinByName(const TEString &name, ENodePinDir dir)
{
    auto &list = (dir == ENodePinDir::Input) ? Inputs : Outputs;
    for (size_t i = 0; i < list.Num(); ++i)
        if (list[i].Name == name)
            return &list[i];
    return nullptr;
}

const GraphPin *GraphNode::FindPinByName(const TEString &name, ENodePinDir dir) const
{
    const auto &list = (dir == ENodePinDir::Input) ? Inputs : Outputs;
    for (size_t i = 0; i < list.Num(); ++i)
        if (list[i].Name == name)
            return &list[i];
    return nullptr;
}

TEVector2 GraphNode::MeasureSize(float zoom) const
{
    const size_t maxRows = Inputs.Num() > Outputs.Num() ? Inputs.Num() : Outputs.Num();
    float baseW = 190.0f;
    float titleEst = static_cast<float>(Title.Length()) * 8.2f + 54.0f;
    if (titleEst > baseW)
        baseW = titleEst;
    if (baseW > 360.0f)
        baseW = 360.0f;

    float extraH = CanExpandPins() ? 24.0f : 0.0f;
    if (!WarningText.IsEmpty())
        extraH += 18.0f;
    float baseH = 34.0f + 12.0f + static_cast<float>(maxRows > 0 ? maxRows : 1) * 22.0f + extraH;
    return TEVector2(baseW * zoom, baseH * zoom);
}

void GraphNode::DrawPins(TimeGUIDrawList &dl, const TEVector2 &screenMin, float headerH, float zoom,
                         const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected)
{
    const float rowH = 22.0f * zoom;
    const float pinRadius = 6.0f * zoom;
    const float startY = screenMin.y + headerH + 14.0f * zoom;
    const TEVector2 nodeSize = MeasureSize(zoom);

    auto DrawOnePin = [&](GraphPin &pin, float x, float y, bool alignRight)
    {
        pin.CachedCanvasPos = TEVector2(x, y);
        const bool connected = isPinConnected ? isPinConnected(pin.Id) : false;
        const TEColor pCol = pin.Color;

        const char *texPath = (pin.Kind == ENodePinKind::Exec) ? (connected ? kExecPinFilledTex : kExecPinTex)
                                                               : (connected ? kDataPinFilledTex : kDataPinTex);
        GraphSpriteRef sprite = ResolveTex(texResolver, texPath);
        if (sprite.IsValid())
        {
            const float half = 7.5f * zoom;
            dl.AddImage(sprite.TextureID, TEVector2(x - half, y - half), TEVector2(x + half, y + half), sprite.UVMin,
                        sprite.UVMax, PackGraphColor(pCol));
        }
        else if (pin.Kind == ENodePinKind::Exec)
        {
            TEVector2 p1(x - pinRadius * 0.8f, y - pinRadius);
            TEVector2 p2(x + pinRadius, y);
            TEVector2 p3(x - pinRadius * 0.8f, y + pinRadius);
            if (connected)
                dl.AddTriangleFilled(p1, p2, p3, PackGraphColor(pCol));
            else
            {
                dl.AddLine(p1, p2, PackGraphColor(pCol), 1.6f);
                dl.AddLine(p2, p3, PackGraphColor(pCol), 1.6f);
                dl.AddLine(p3, p1, PackGraphColor(pCol), 1.6f);
            }
        }
        else
        {
            if (connected)
                dl.AddCircleFilled(TEVector2(x, y), pinRadius, PackGraphColor(pCol), 12);
            else
                dl.AddCircle(TEVector2(x, y), pinRadius, PackGraphColor(pCol), 12, 1.8f);
        }

        TEString label = pin.Name;
        if (!connected && pin.Dir == ENodePinDir::Input && pin.Kind == ENodePinKind::Data &&
            !pin.InlineDefaultValue.IsEmpty())
        {
            label += " [" + pin.InlineDefaultValue + "]";
        }
        if (!label.IsEmpty())
        {
            float tx = alignRight ? (x - 10.0f * zoom - static_cast<float>(label.Length()) * 6.5f * zoom)
                                  : (x + 12.0f * zoom);
            if (alignRight && tx < screenMin.x + 8.0f * zoom)
                tx = screenMin.x + 8.0f * zoom;
            dl.AddText(TEVector2(tx, y - 7.0f * zoom), TIMEGUI_COL32(230, 235, 242, 255), label);
        }
    };

    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        DrawOnePin(Inputs[i], screenMin.x + 14.0f * zoom, startY + static_cast<float>(i) * rowH, false);
    }
    for (size_t i = 0; i < Outputs.Num(); ++i)
    {
        DrawOnePin(Outputs[i], screenMin.x + nodeSize.x - 14.0f * zoom, startY + static_cast<float>(i) * rowH, true);
    }
}

void GraphNode::Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom, bool hovered,
                     const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected)
{
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const TEVector2 screenMax(screenMin.x + sz.x, screenMin.y + sz.y);
    const float headerH = 28.0f * zoom;

    // Selection / hover glow
    if (Selected || hovered)
    {
        TEColor glowCol = Selected ? TEColor(0.25f, 0.78f, 1.0f, 0.95f) : TEColor(0.65f, 0.82f, 0.95f, 0.45f);
        DrawTintedNineSliceOrRect(dl, texResolver, kNodeGlowTex,
                                  TEVector2(screenMin.x - 6.0f * zoom, screenMin.y - 6.0f * zoom),
                                  TEVector2(sz.x + 12.0f * zoom, sz.y + 12.0f * zoom),
                                  TEVector4(20.0f, 20.0f, 20.0f, 20.0f), TEVector2(256.0f, 128.0f), glowCol,
                                  10.0f * zoom);
    }

    // Body frame (grayscale NodeBody tinted dark neutral so user colors work cleanly)
    DrawTintedNineSliceOrRect(dl, texResolver, kNodeBodyTex, screenMin, sz, TEVector4(18.0f, 18.0f, 18.0f, 18.0f),
                              TEVector2(256.0f, 128.0f), TEColor(0.14f, 0.16f, 0.20f, 0.96f), 8.0f * zoom);

    // Header bar (grayscale NodeHeader tinted with HeaderColor)
    TEColor hdrTint = HeaderColor;
    if (!WarningText.IsEmpty())
        hdrTint = TEColor(0.75f, 0.48f, 0.12f, 1.0f);
    DrawTintedNineSliceOrRect(dl, texResolver, kNodeHeaderTex, screenMin, TEVector2(sz.x, headerH),
                              TEVector4(18.0f, 16.0f, 18.0f, 10.0f), TEVector2(256.0f, 64.0f), hdrTint, 7.0f * zoom);

    // Subtle crisp outline
    dl.AddRect(screenMin, screenMax,
               Selected ? TIMEGUI_COL32(72, 198, 255, 255) : TIMEGUI_COL32(60, 70, 86, 220), 8.0f * zoom, 0,
               Selected ? 2.0f : 1.0f);

    // Header icon (colored Graph icon suite)
    float textStartX = screenMin.x + 10.0f * zoom;
    TEString iconPath = GetIconPath();
    GraphSpriteRef iconSprite = ResolveTexStr(texResolver, iconPath);
    if (iconSprite.IsValid())
    {
        float icSz = 18.0f * zoom;
        dl.AddImage(iconSprite.TextureID, TEVector2(textStartX, screenMin.y + (headerH - icSz) * 0.5f),
                    TEVector2(textStartX + icSz, screenMin.y + (headerH + icSz) * 0.5f), iconSprite.UVMin,
                    iconSprite.UVMax);
        textStartX += icSz + 6.0f * zoom;
    }

    dl.AddText(TEVector2(textStartX, screenMin.y + 6.0f * zoom), TIMEGUI_COL32(244, 247, 252, 255), Title);

    DrawPins(dl, screenMin, headerH, zoom, texResolver, isPinConnected);

    if (!WarningText.IsEmpty())
    {
        dl.AddText(TEVector2(screenMin.x + 10.0f * zoom, screenMax.y - 20.0f * zoom),
                   TIMEGUI_COL32(255, 200, 72, 255), "! " + WarningText);
    }
    else if (CanExpandPins())
    {
        dl.AddText(TEVector2(screenMax.x - 90.0f * zoom, screenMax.y - 22.0f * zoom),
                   TIMEGUI_COL32(150, 195, 255, 255), GetExpandButtonLabel());
    }
}

// ── FlowControlGraphNode ────────────────────────────────────────────────────

FlowControlGraphNode::FlowControlGraphNode(EFlowControlKind flowKind) : FlowKind(flowKind)
{
    Kind = EGraphNodeKind::FlowControl;
    Role = EGraphNodeRole::FlowControl;
    Category = "Flow Control";
    HeaderColor = TEColor(0.29f, 0.33f, 0.41f, 1.0f); // Slate gray

    switch (FlowKind)
    {
    case EFlowControlKind::Branch:
        Title = "Branch (If / Else)";
        SymbolName = "if";
        break;
    case EFlowControlKind::Switch:
        Title = "Switch";
        SymbolName = "switch";
        break;
    case EFlowControlKind::While:
        Title = "While Loop";
        SymbolName = "while";
        break;
    case EFlowControlKind::ForRange:
        Title = "For Range";
        SymbolName = "for_range";
        break;
    case EFlowControlKind::For:
        Title = "For Loop";
        SymbolName = "for";
        break;
    case EFlowControlKind::Sequence:
        Title = "Sequence";
        SymbolName = "sequence";
        break;
    case EFlowControlKind::Parallel:
        Title = "Parallel";
        SymbolName = "parallel";
        HeaderColor = TEColor(0.45f, 0.25f, 0.65f, 1.0f);
        break;
    case EFlowControlKind::Break:
        Title = "Break";
        SymbolName = "break";
        break;
    case EFlowControlKind::Return:
        Title = "Return";
        SymbolName = "return";
        break;
    }
}

TEString FlowControlGraphNode::GetIconPath() const
{
    if (!IconPath.IsEmpty())
        return IconPath;
    switch (FlowKind)
    {
    case EFlowControlKind::Branch:
    case EFlowControlKind::Switch:
        return "Graph/BranchNodeIcon";
    case EFlowControlKind::While:
    case EFlowControlKind::For:
    case EFlowControlKind::ForRange:
        return "Graph/LoopNodeIcon";
    case EFlowControlKind::Sequence:
        return "Graph/SequenceNodeIcon";
    case EFlowControlKind::Parallel:
        return "Graph/ParallelNodeIcon";
    default:
        return "Graph/BranchNodeIcon";
    }
}

bool FlowControlGraphNode::CanExpandPins() const
{
    return FlowKind == EFlowControlKind::Switch || FlowKind == EFlowControlKind::Sequence ||
           FlowKind == EFlowControlKind::Parallel;
}

TEString FlowControlGraphNode::GetExpandButtonLabel() const
{
    switch (FlowKind)
    {
    case EFlowControlKind::Switch:
        return "+ Add Case";
    case EFlowControlKind::Sequence:
        return "+ Add Then";
    case EFlowControlKind::Parallel:
        return "+ Add Branch";
    default:
        return "";
    }
}

void FlowControlGraphNode::ExpandDynamicPin(uint64 &nextPinId)
{
    if (FlowKind == EFlowControlKind::Switch)
    {
        int32 idx = static_cast<int32>(CaseValues.Num());
        CaseValues.Add(TEString::FromInt(idx));
        GraphPin pin;
        pin.Id = nextPinId++;
        pin.NodeId = Id;
        pin.Name = "Case " + TEString::FromInt(idx);
        pin.TypeName = "exec";
        pin.Kind = ENodePinKind::Exec;
        pin.Dir = ENodePinDir::Output;
        pin.Color = GetPinColorForType("exec", ENodePinKind::Exec);
        // Keep Default at bottom
        if (!Outputs.IsEmpty() && Outputs.Back().Name == "Default")
            Outputs.Insert(Outputs.Num() - 1, pin);
        else
            Outputs.Add(pin);
    }
    else if (FlowKind == EFlowControlKind::Sequence)
    {
        GraphPin pin;
        pin.Id = nextPinId++;
        pin.NodeId = Id;
        pin.Name = "Then " + TEString::FromInt(DynamicBranchCount++);
        pin.TypeName = "exec";
        pin.Kind = ENodePinKind::Exec;
        pin.Dir = ENodePinDir::Output;
        pin.Color = GetPinColorForType("exec", ENodePinKind::Exec);
        Outputs.Add(pin);
    }
    else if (FlowKind == EFlowControlKind::Parallel)
    {
        GraphPin pin;
        pin.Id = nextPinId++;
        pin.NodeId = Id;
        pin.Name = "Branch " + TEString::FromInt(DynamicBranchCount++);
        pin.TypeName = "exec";
        pin.Kind = ENodePinKind::Exec;
        pin.Dir = ENodePinDir::Output;
        pin.Color = GetPinColorForType("exec", ENodePinKind::Exec);
        if (!Outputs.IsEmpty() && Outputs.Back().Name == "Completed")
            Outputs.Insert(Outputs.Num() - 1, pin);
        else
            Outputs.Add(pin);
    }
}

TERef<GraphNode> FlowControlGraphNode::Clone() const
{
    auto copy = CreateRef<FlowControlGraphNode>(FlowKind);
    CopyBaseTo(*copy);
    copy->DynamicBranchCount = DynamicBranchCount;
    copy->CaseValues = CaseValues;
    return copy;
}

// ── OperatorGraphNode ───────────────────────────────────────────────────────

OperatorGraphNode::OperatorGraphNode(const TEString &op, bool isUnary) : Operator(op), IsUnary(isUnary)
{
    Kind = EGraphNodeKind::Operator;
    Role = EGraphNodeRole::Operator;
    Title = op;
    SymbolName = op;
    Category = "Operators";
    HeaderColor = TEColor(0.30f, 0.42f, 0.26f, 1.0f); // Muted olive
}

TEVector2 OperatorGraphNode::MeasureSize(float zoom) const
{
    const float h = IsUnary ? 44.0f : 58.0f;
    const float w = 112.0f;
    return TEVector2(w * zoom, h * zoom);
}

void OperatorGraphNode::Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                             bool hovered, const GraphTextureResolverFn &texResolver,
                             const TEFunction<bool(uint64)> &isPinConnected)
{
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const TEVector2 screenMax(screenMin.x + sz.x, screenMin.y + sz.y);

    if (Selected || hovered)
    {
        TEColor glowCol = Selected ? TEColor(0.25f, 0.78f, 1.0f, 0.90f) : TEColor(0.65f, 0.82f, 0.95f, 0.45f);
        DrawTintedNineSliceOrRect(dl, texResolver, kNodeGlowTex,
                                  TEVector2(screenMin.x - 5.0f * zoom, screenMin.y - 5.0f * zoom),
                                  TEVector2(sz.x + 10.0f * zoom, sz.y + 10.0f * zoom),
                                  TEVector4(18.0f, 18.0f, 18.0f, 18.0f), TEVector2(256.0f, 128.0f), glowCol,
                                  12.0f * zoom);
    }

    DrawTintedNineSliceOrRect(dl, texResolver, kNodeOpBadgeTex, screenMin, sz, TEVector4(20.0f, 20.0f, 20.0f, 20.0f),
                              TEVector2(128.0f, 96.0f), HeaderColor, 12.0f * zoom);
    dl.AddRect(screenMin, screenMax,
               Selected ? TIMEGUI_COL32(72, 198, 255, 255) : TIMEGUI_COL32(105, 130, 96, 220), 12.0f * zoom, 0,
               Selected ? 2.0f : 1.0f);

    // Center operator symbol
    dl.AddText(TEVector2(screenMin.x + sz.x * 0.5f - static_cast<float>(Operator.Length()) * 4.0f * zoom,
                         screenMin.y + sz.y * 0.5f - 7.0f * zoom),
               TIMEGUI_COL32(246, 250, 240, 255), Operator);

    // Pins without verbose labels
    const float pinR = 5.5f * zoom;
    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        float py = screenMin.y + sz.y * ((static_cast<float>(i) + 1.0f) / static_cast<float>(Inputs.Num() + 1));
        float px = screenMin.x + 12.0f * zoom;
        Inputs[i].CachedCanvasPos = TEVector2(px, py);
        bool connected = isPinConnected ? isPinConnected(Inputs[i].Id) : false;
        if (connected)
            dl.AddCircleFilled(Inputs[i].CachedCanvasPos, pinR, PackGraphColor(Inputs[i].Color), 12);
        else
            dl.AddCircle(Inputs[i].CachedCanvasPos, pinR, PackGraphColor(Inputs[i].Color), 12, 1.8f);
    }
    for (size_t i = 0; i < Outputs.Num(); ++i)
    {
        float py = screenMin.y + sz.y * ((static_cast<float>(i) + 1.0f) / static_cast<float>(Outputs.Num() + 1));
        float px = screenMax.x - 12.0f * zoom;
        Outputs[i].CachedCanvasPos = TEVector2(px, py);
        bool connected = isPinConnected ? isPinConnected(Outputs[i].Id) : false;
        if (connected)
            dl.AddCircleFilled(Outputs[i].CachedCanvasPos, pinR, PackGraphColor(Outputs[i].Color), 12);
        else
            dl.AddCircle(Outputs[i].CachedCanvasPos, pinR, PackGraphColor(Outputs[i].Color), 12, 1.8f);
    }
}

TERef<GraphNode> OperatorGraphNode::Clone() const
{
    auto copy = CreateRef<OperatorGraphNode>(Operator, IsUnary);
    CopyBaseTo(*copy);
    return copy;
}

// ── NoteGraphNode ───────────────────────────────────────────────────────────

NoteGraphNode::NoteGraphNode(const TEString &text) : NoteText(text)
{
    Kind = EGraphNodeKind::Note;
    Role = EGraphNodeRole::Note;
    Title = "Note";
    Category = "Annotations";
    HeaderColor = TEColor(0.84f, 0.62f, 0.18f, 0.25f); // Warm amber translucent
    Size = TEVector2(260.0f, 120.0f);
}

TEString NoteGraphNode::GetIconPath() const { return IconPath.IsEmpty() ? "Graph/NoteNodeIcon" : IconPath; }

TEVector2 NoteGraphNode::MeasureSize(float zoom) const
{
    float w = Size.x < 120.0f ? 120.0f : Size.x;
    float h = Size.y < 64.0f ? 64.0f : Size.y;
    return TEVector2(w * zoom, h * zoom);
}

void NoteGraphNode::Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                         bool hovered, const GraphTextureResolverFn &texResolver,
                         const TEFunction<bool(uint64)> &isPinConnected)
{
    (void)isPinConnected;
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const TEVector2 screenMax(screenMin.x + sz.x, screenMin.y + sz.y);

    TEColor tint = HeaderColor;
    if (Selected || hovered)
        tint.a = tint.a + 0.12f;
    DrawTintedNineSliceOrRect(dl, texResolver, kNoteFrameTex, screenMin, sz, TEVector4(16.0f, 34.0f, 16.0f, 16.0f),
                              TEVector2(256.0f, 128.0f), TEColor(tint.r, tint.g, tint.b, 0.90f), 8.0f * zoom);
    dl.AddRect(screenMin, screenMax,
               Selected ? TIMEGUI_COL32(255, 224, 96, 255) : TIMEGUI_COL32(214, 158, 46, 175), 8.0f * zoom, 0,
               Selected ? 2.0f : 1.0f);

    float tx = screenMin.x + 8.0f * zoom;
    GraphSpriteRef iconSprite = ResolveTexStr(texResolver, GetIconPath());
    if (iconSprite.IsValid())
    {
        float ic = 16.0f * zoom;
        dl.AddImage(iconSprite.TextureID, TEVector2(tx, screenMin.y + 5.0f * zoom),
                    TEVector2(tx + ic, screenMin.y + 5.0f * zoom + ic), iconSprite.UVMin, iconSprite.UVMax);
        tx += ic + 5.0f * zoom;
    }
    dl.AddText(TEVector2(tx, screenMin.y + 6.0f * zoom), TIMEGUI_COL32(254, 240, 138, 255), NoteText);
}

TERef<GraphNode> NoteGraphNode::Clone() const
{
    auto copy = CreateRef<NoteGraphNode>(NoteText);
    CopyBaseTo(*copy);
    return copy;
}
