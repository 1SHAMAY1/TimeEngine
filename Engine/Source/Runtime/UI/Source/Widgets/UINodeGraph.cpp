#include "PreRequisites.h"
#include "Widgets/UINodeGraph.hpp"
#include "EngineTypes/TESet.hpp"
#include "Input.hpp"

// =============================================================================
// Flattened Non-Virtual POD GraphNode Implementation
// =============================================================================
static constexpr const char *kNodeBodyTex = "Graph/Nodes/NodeBody";
static constexpr const char *kNodeHeaderTex = "Graph/Nodes/NodeHeader";
static constexpr const char *kNodeGlowTex = "Graph/Nodes/NodeGlow";
static constexpr const char *kNodeOpBadgeTex = "Graph/Nodes/NodeOperatorBadge";
static constexpr const char *kNoteFrameTex = "Graph/Nodes/NoteFrame";
static constexpr const char *kLatentClockTex = "Graph/LatentClockIcon";
static constexpr const char *kExecPinTex = "Graph/Pins/ExecPin";
static constexpr const char *kExecPinFilledTex = "Graph/Pins/ExecPinFilled";
static constexpr const char *kDataPinTex = "Graph/Pins/DataPin";
static constexpr const char *kDataPinFilledTex = "Graph/Pins/DataPinFilled";

static TEVector2 ApproxTextSize(const TEString &text, float fontSize = 13.0f)
{
    return TEVector2(TECast<float>(text.Length()) * (fontSize * 0.54f), fontSize + 2.0f);
}

static GraphSpriteRef ResolveTex(const GraphTextureResolverFn &resolver, const char *path)
{
    return resolver ? resolver(path) : GraphSpriteRef{};
}

static GraphSpriteRef ResolveTexStr(const GraphTextureResolverFn &resolver, const TEString &path)
{
    return (resolver && !path.IsEmpty()) ? resolver(path) : GraphSpriteRef{};
}

static void DrawTintedNineSlice(TimeGUIDrawList &dl, const GraphTextureResolverFn &resolver, const char *path,
                                const TEVector2 &pos, const TEVector2 &size, const TEVector4 &margins,
                                const TEVector2 &texSize, const TEColor &tint, float marginScale)
{
    GraphSpriteRef sprite = ResolveTex(resolver, path);
    if (!sprite.IsValid())
        return;

    const float invW = texSize.x > 0.0f ? (1.0f / texSize.x) : 0.0f;
    const float invH = texSize.y > 0.0f ? (1.0f / texSize.y) : 0.0f;
    const float uvSpanX = sprite.UVMax.x - sprite.UVMin.x;
    const float uvSpanY = sprite.UVMax.y - sprite.UVMin.y;
    UINineSlice slice;
    slice.Texture = sprite.TextureID;
    slice.UVMin = sprite.UVMin;
    slice.UVMax = sprite.UVMax;
    slice.BorderPx =
        TEVector4(margins.x * marginScale, margins.y * marginScale, margins.z * marginScale, margins.w * marginScale);
    slice.BorderUV = TEVector4(margins.x * invW * uvSpanX, margins.y * invH * uvSpanY, margins.z * invW * uvSpanX,
                               margins.w * invH * uvSpanY);
    slice.Tint = tint;
    dl.AddNineSlice(slice, pos, TEVector2(pos.x + size.x, pos.y + size.y));
}

static TEString TruncateToWidth(const TEString &text, float maxWidth)
{
    if (text.IsEmpty() || maxWidth <= 14.0f)
        return text;
    if (ApproxTextSize(text).x <= maxWidth)
        return text;

    TEString out = text;
    while (out.Length() > 3)
    {
        out = out.Substr(0, out.Length() - 1);
        TEString candidate = out + "...";
        if (ApproxTextSize(candidate).x <= maxWidth)
            return candidate;
    }
    return "...";
}

static bool IsBoolType(const TEString &typeName)
{
    TEString lower = typeName.ToLower();
    return lower == "bool" || lower == "boolean";
}

static bool IsVec2Type(const TEString &typeName)
{
    TEString lower = typeName.ToLower();
    return lower == "vec2" || lower == "tevector2";
}

static bool IsVec3Type(const TEString &typeName)
{
    TEString lower = typeName.ToLower();
    return lower == "vec3" || lower == "tevector" || lower == "vector";
}

static bool IsColorType(const TEString &typeName)
{
    TEString lower = typeName.ToLower();
    return lower == "color" || lower == "tecolor";
}

uint32 PackGraphColor(const TEColor &c, float alphaScale)
{
    auto ToByte = [](float v) -> uint32
    {
        if (v < 0.0f)
            v = 0.0f;
        if (v > 1.0f)
            v = 1.0f;
        return TECast<uint32>(v * 255.0f + 0.5f);
    };
    const uint32 r = ToByte(c.r);
    const uint32 g = ToByte(c.g);
    const uint32 b = ToByte(c.b);
    const uint32 a = ToByte(c.a * alphaScale);
    return (a << 24) | (b << 16) | (g << 8) | r;
}

TEColor GetPinColorForType(const TEString &typeName, ENodePinKind kind)
{
    if (kind == ENodePinKind::Exec)
        return TEColor(1.0f, 1.0f, 1.0f, 1.0f);

    TEString lower = typeName.ToLower();
    if (lower == "bool" || lower == "boolean")
        return TEColor(0.98f, 0.32f, 0.32f, 1.0f);
    if (lower == "int" || lower == "int32" || lower == "int64" || lower == "uint32" || lower == "uint64")
        return TEColor(0.13f, 0.79f, 0.59f, 1.0f);
    if (lower == "float" || lower == "float32" || lower == "float64" || lower == "double" || lower == "number")
        return TEColor(0.32f, 0.81f, 0.40f, 1.0f);
    if (lower == "string" || lower == "testring" || lower == "text")
        return TEColor(0.94f, 0.40f, 0.58f, 1.0f);
    if (lower == "vec2" || lower == "tevector2" || lower == "vec3" || lower == "tevector" || lower == "vector")
        return TEColor(0.99f, 0.77f, 0.10f, 1.0f);
    if (lower == "entity" || lower == "object" || lower == "asset" || lower == "class")
        return TEColor(0.20f, 0.60f, 0.94f, 1.0f);
    if (lower == "color" || lower == "tecolor")
        return TEColor(0.95f, 0.55f, 0.98f, 1.0f);
    return TEColor(0.80f, 0.84f, 0.89f, 1.0f);
}

TEColor GetHeaderColorForRole(EGraphNodeRole role, EFlowControlKind flowKind)
{
    switch (role)
    {
    case EGraphNodeRole::Event:
        return TEColor(0.788f, 0.165f, 0.165f, 1.0f);
    case EGraphNodeRole::Call:
    case EGraphNodeRole::PureCall:
        return TEColor(0.098f, 0.443f, 0.761f, 1.0f);
    case EGraphNodeRole::GetProperty:
        return TEColor(0.047f, 0.522f, 0.600f, 1.0f);
    case EGraphNodeRole::SetProperty:
    case EGraphNodeRole::VarDecl:
        return TEColor(0.043f, 0.447f, 0.522f, 1.0f);
    case EGraphNodeRole::FlowControl:
        if (flowKind == EFlowControlKind::Parallel)
            return TEColor(0.439f, 0.282f, 0.910f, 1.0f);
        return TEColor(0.212f, 0.310f, 0.780f, 1.0f);
    case EGraphNodeRole::Operator:
    case EGraphNodeRole::Literal:
        return TEColor(0.169f, 0.541f, 0.243f, 1.0f);
    case EGraphNodeRole::Unresolved:
        return TEColor(0.902f, 0.467f, 0.0f, 1.0f);
    case EGraphNodeRole::Note:
        return TEColor(0.961f, 0.624f, 0.0f, 1.0f);
    case EGraphNodeRole::FunctionEntry:
    case EGraphNodeRole::FunctionReturn:
        return TEColor(0.494f, 0.294f, 0.784f, 1.0f); // #7E4BC8 purple function lane
    default:
        return TEColor(0.098f, 0.443f, 0.761f, 1.0f);
    }
}

float GetInlineWidgetWidthForType(const TEString &typeName)
{
    if (IsBoolType(typeName))
        return 22.0f;
    if (IsVec3Type(typeName))
        return 146.0f;
    if (IsVec2Type(typeName))
        return 102.0f;
    if (IsColorType(typeName))
        return 26.0f;
    TEString lower = typeName.ToLower();
    if (lower == "int" || lower == "int32" || lower == "int64" || lower == "uint32" || lower == "uint64" ||
        lower == "float" || lower == "float32" || lower == "float64" || lower == "double" || lower == "number")
        return 68.0f;
    if (lower == "string" || lower == "testring" || lower == "text")
        return 118.0f;
    return 96.0f;
}

TERef<GraphNode> GraphNode::MakeFlowControl(EFlowControlKind flowKind)
{
    auto node = CreateRef<GraphNode>();
    node->Kind = EGraphNodeKind::FlowControl;
    node->Role = EGraphNodeRole::FlowControl;
    node->FlowKind = flowKind;
    node->Category = "Flow Control";
    node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::FlowControl, flowKind);

    switch (flowKind)
    {
    case EFlowControlKind::Branch:
        node->Title = "Branch (If / Else)";
        node->SymbolName = "if";
        break;
    case EFlowControlKind::Switch:
        node->Title = "Switch";
        node->SymbolName = "switch";
        break;
    case EFlowControlKind::While:
        node->Title = "While Loop";
        node->SymbolName = "while";
        break;
    case EFlowControlKind::ForRange:
        node->Title = "For Range";
        node->SymbolName = "for_range";
        break;
    case EFlowControlKind::For:
        node->Title = "For Loop";
        node->SymbolName = "for";
        break;
    case EFlowControlKind::Sequence:
        node->Title = "Sequence";
        node->SymbolName = "sequence";
        break;
    case EFlowControlKind::Parallel:
        node->Title = "Parallel";
        node->SymbolName = "parallel";
        break;
    case EFlowControlKind::Break:
        node->Title = "Break";
        node->SymbolName = "break";
        break;
    case EFlowControlKind::Return:
        node->Title = "Return";
        node->SymbolName = "return";
        break;
    }
    return node;
}

TERef<GraphNode> GraphNode::MakeOperator(const TEString &op, bool isUnary)
{
    auto node = CreateRef<GraphNode>();
    node->Kind = EGraphNodeKind::Operator;
    node->Role = EGraphNodeRole::Operator;
    node->Operator = op;
    node->IsUnary = isUnary;
    node->Title = op;
    node->SymbolName = op;
    node->Category = "Operators";
    node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Operator);
    return node;
}

TERef<GraphNode> GraphNode::MakeNote(const TEString &text)
{
    auto node = CreateRef<GraphNode>();
    node->Kind = EGraphNodeKind::Note;
    node->Role = EGraphNodeRole::Note;
    node->NoteText = text;
    node->Title = "Note";
    node->Category = "Annotations";
    node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Note);
    node->Size = TEVector2(280.0f, 130.0f);
    return node;
}

TEString GraphNode::GetIconPath() const
{
    if (!IconPath.IsEmpty())
        return IconPath;
    if (Kind == EGraphNodeKind::Note)
        return "Graph/NoteNodeIcon";
    if (Role == EGraphNodeRole::FunctionEntry || Role == EGraphNodeRole::FunctionReturn)
        return "Graph/FunctionNodeIcon";
    if (Kind == EGraphNodeKind::FlowControl)
    {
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
    return IconPath;
}

bool GraphNode::CanExpandPins() const
{
    if (Kind != EGraphNodeKind::FlowControl)
        return false;
    return FlowKind == EFlowControlKind::Switch || FlowKind == EFlowControlKind::Sequence ||
           FlowKind == EFlowControlKind::Parallel;
}

TEString GraphNode::GetExpandButtonLabel() const
{
    if (Kind != EGraphNodeKind::FlowControl)
        return "";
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

void GraphNode::ExpandDynamicPin(uint64 &nextPinId)
{
    if (Kind != EGraphNodeKind::FlowControl)
        return;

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
        size_t insertIdx = Outputs.Num();
        for (size_t i = 0; i < Outputs.Num(); ++i)
        {
            if (Outputs[i].Name == "Default" || Outputs[i].Name == "Completed")
            {
                insertIdx = i;
                break;
            }
        }
        if (insertIdx < Outputs.Num())
            Outputs.Insert(insertIdx, pin);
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

TERef<GraphNode> GraphNode::Clone() const { return CreateRef<GraphNode>(*this); }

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
    if (Kind == EGraphNodeKind::Note)
    {
        float w = Size.x < 140.0f ? 140.0f : Size.x;
        float h = Size.y < 40.0f ? 40.0f : Size.y;
        return TEVector2(w * zoom, h * zoom);
    }
    if (Kind == EGraphNodeKind::Operator)
    {
        const size_t rows = Inputs.Num() > 0 ? Inputs.Num() : (IsUnary ? 1 : 2);
        const float h = Max(IsUnary ? 44.0f : 62.0f, static_cast<float>(rows) * 26.0f + 12.0f);
        float symW = ApproxTextSize(Operator).x;
        bool hasEditableInput = false;
        for (size_t i = 0; i < Inputs.Num(); ++i)
        {
            if (Inputs[i].EditableInline && !Inputs[i].InlineDefaultValue.IsEmpty())
                hasEditableInput = true;
        }
        float w = Max(hasEditableInput ? 136.0f : 96.0f, symW + (hasEditableInput ? 96.0f : 64.0f));
        return TEVector2(w * zoom, h * zoom);
    }

    const size_t maxRows = Inputs.Num() > Outputs.Num() ? Inputs.Num() : Outputs.Num();
    const float headerH = 34.0f;
    const float rowH = 26.0f;
    float titleW = ApproxTextSize(Title).x + 56.0f + (IsLatent ? 24.0f : 0.0f);

    float leftColW = 0.0f;
    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        const GraphPin &pin = Inputs[i];
        float w = 26.0f + ApproxTextSize(pin.Name).x;
        if (pin.Kind == ENodePinKind::Data && pin.EditableInline)
        {
            float widgetW = !pin.EnumOptions.IsEmpty() ? 104.0f : GetInlineWidgetWidthForType(pin.TypeName);
            w += 8.0f + widgetW;
        }
        if (w > leftColW)
            leftColW = w;
    }

    float rightColW = 0.0f;
    for (size_t i = 0; i < Outputs.Num(); ++i)
    {
        float w = 26.0f + ApproxTextSize(Outputs[i].Name).x;
        if (w > rightColW)
            rightColW = w;
    }

    bool hasOverlapRow = false;
    const size_t minRows = Inputs.Num() < Outputs.Num() ? Inputs.Num() : Outputs.Num();
    if (minRows > 0)
        hasOverlapRow = true;
    float bodyW = hasOverlapRow ? (leftColW + rightColW + 28.0f) : (Max(leftColW, rightColW) + 20.0f);
    float baseW = Max(190.0f, Max(titleW, bodyW));
    if (baseW > 460.0f)
        baseW = 460.0f;

    float extraH = 0.0f;
    if (CanExpandPins())
        extraH += 28.0f;
    if (!WarningText.IsEmpty())
        extraH += 22.0f;

    float baseH = headerH + 10.0f + static_cast<float>(maxRows > 0 ? maxRows : 1) * rowH + 8.0f + extraH;
    return TEVector2(baseW * zoom, baseH * zoom);
}

void GraphNode::DrawPins(TimeGUIDrawList &dl, const TEVector2 &screenMin, float headerH, float zoom,
                         const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected)
{
    const float rowH = 26.0f * zoom;
    const float pinRadius = 6.0f * zoom;
    const float startY = screenMin.y + headerH + 10.0f * zoom + rowH * 0.5f;
    const TEVector2 nodeSize = MeasureSize(zoom);
    const float textH = ApproxTextSize("Ay").y;

    auto DrawPinSprite = [&](const GraphPin &pin, float x, float y, bool connected)
    {
        const TEColor pCol = pin.Color;
        const char *texPath = (pin.Kind == ENodePinKind::Exec) ? (connected ? kExecPinFilledTex : kExecPinTex)
                                                               : (connected ? kDataPinFilledTex : kDataPinTex);
        GraphSpriteRef sprite = ResolveTex(texResolver, texPath);
        if (sprite.IsValid())
        {
            const float half = 7.5f * zoom;
            dl.AddImage(sprite.TextureID, TEVector2(x - half, y - half), TEVector2(x + half, y + half), sprite.UVMin,
                        sprite.UVMax, pCol);
        }
        else if (pin.Kind == ENodePinKind::Exec)
        {
            TEVector2 pts[3] = {TEVector2(x - pinRadius * 0.8f, y - pinRadius), TEVector2(x + pinRadius, y),
                                TEVector2(x - pinRadius * 0.8f, y + pinRadius)};
            dl.AddPolyline(pts, 3, pCol, connected ? 2.6f : 1.8f, true);
        }
        else
        {
            if (connected)
                dl.AddCircleFilled(TEVector2(x, y), pinRadius, pCol);
            else
                dl.AddRect(TEVector2(x - pinRadius, y - pinRadius), TEVector2(x + pinRadius, y + pinRadius), pCol,
                           pinRadius, 1.8f);
        }
    };

    float rightMinTextX = screenMin.x + nodeSize.x - 14.0f * zoom;
    for (size_t i = 0; i < Outputs.Num(); ++i)
    {
        GraphPin &pin = Outputs[i];
        float px = screenMin.x + nodeSize.x - 14.0f * zoom;
        float py = startY + static_cast<float>(i) * rowH;
        pin.CachedCanvasPos = TEVector2(px, py);
        pin.HasInlineWidgetRect = false;

        bool connected = isPinConnected ? isPinConnected(pin.Id) : false;
        DrawPinSprite(pin, px, py, connected);

        if (!pin.Name.IsEmpty())
        {
            float maxLabelW = (i >= Inputs.Num()) ? Max(24.0f, nodeSize.x - 38.0f * zoom)
                                                  : Max(24.0f, nodeSize.x * 0.45f - 24.0f * zoom);
            TEString label = TruncateToWidth(pin.Name, maxLabelW);
            float lw = ApproxTextSize(label).x;
            float tx = px - 12.0f * zoom - lw;
            if (tx < rightMinTextX)
                rightMinTextX = tx;
            dl.AddText(TEVector2(tx, py - textH * 0.5f), label, TEColor(0.929f, 0.949f, 0.969f, 1.0f), 13.0f);
        }
    }

    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        GraphPin &pin = Inputs[i];
        float px = screenMin.x + 14.0f * zoom;
        float py = startY + static_cast<float>(i) * rowH;
        pin.CachedCanvasPos = TEVector2(px, py);
        pin.HasInlineWidgetRect = false;

        bool connected = isPinConnected ? isPinConnected(pin.Id) : false;
        DrawPinSprite(pin, px, py, connected);

        float labelStartX = px + 12.0f * zoom;
        float availRight =
            (i < Outputs.Num() ? (rightMinTextX - 10.0f * zoom) : (screenMin.x + nodeSize.x - 12.0f * zoom));
        float labelW = 0.0f;
        if (!pin.Name.IsEmpty())
        {
            float reserveWidget =
                (!connected && pin.Kind == ENodePinKind::Data && pin.EditableInline) ? 28.0f * zoom : 0.0f;
            float maxLabelW = Max(22.0f, availRight - labelStartX - reserveWidget);
            TEString label = TruncateToWidth(pin.Name, maxLabelW);
            labelW = ApproxTextSize(label).x;
            dl.AddText(TEVector2(labelStartX, py - textH * 0.5f), label, TEColor(0.929f, 0.949f, 0.969f, 1.0f), 13.0f);
        }

        if (!connected && pin.Kind == ENodePinKind::Data && pin.EditableInline)
        {
            float widgetX = labelStartX + (labelW > 0.0f ? (labelW + 8.0f * zoom) : 0.0f);
            float rawWidgetW = (!pin.EnumOptions.IsEmpty() ? 104.0f : GetInlineWidgetWidthForType(pin.TypeName)) * zoom;
            float maxW = availRight - widgetX;
            if (maxW >= 20.0f * zoom)
            {
                float finalW = rawWidgetW < maxW ? rawWidgetW : maxW;
                float finalH = 20.0f * zoom;
                float widgetY = py - finalH * 0.5f;
                pin.CachedInlinePos = TEVector2(widgetX, widgetY);
                pin.CachedInlineSize = TEVector2(finalW, finalH);
                pin.HasInlineWidgetRect = true;

                if (zoom < 0.60f)
                {
                    dl.AddRectFilled(pin.CachedInlinePos, pin.CachedInlinePos + pin.CachedInlineSize,
                                     TEColor(0.09f, 0.11f, 0.15f, 0.95f), 4.0f * zoom);
                    TEString disp = TruncateToWidth(pin.InlineDefaultValue, finalW - 6.0f);
                    dl.AddText(TEVector2(widgetX + 4.0f * zoom, py - textH * 0.5f), disp,
                               TEColor(0.839f, 0.878f, 0.925f, 1.0f), 12.0f);
                }
            }
        }
    }
}

void GraphNode::Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom, bool hovered,
                     const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected)
{
    if (Kind == EGraphNodeKind::Operator)
        DrawOperator(dl, canvasOrigin, pan, zoom, hovered, texResolver, isPinConnected);
    else if (Kind == EGraphNodeKind::Note)
        DrawNote(dl, canvasOrigin, pan, zoom, hovered, texResolver);
    else
        DrawGeneric(dl, canvasOrigin, pan, zoom, hovered, texResolver, isPinConnected);
}

void GraphNode::DrawGeneric(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                            bool hovered, const GraphTextureResolverFn &texResolver,
                            const TEFunction<bool(uint64)> &isPinConnected)
{
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const TEVector2 screenMax(screenMin.x + sz.x, screenMin.y + sz.y);
    const float headerH = 34.0f * zoom;
    CachedExpandBtnMin = TEVector2(0.0f, 0.0f);
    CachedExpandBtnMax = TEVector2(0.0f, 0.0f);

    if (Selected || hovered)
    {
        TEColor glowCol = Selected ? TEColor(0.28f, 0.78f, 1.0f, 0.95f) : TEColor(0.75f, 0.87f, 0.98f, 0.50f);
        const float pad = 8.0f * zoom;
        DrawTintedNineSlice(dl, texResolver, kNodeGlowTex, TEVector2(screenMin.x - pad, screenMin.y - pad),
                            TEVector2(sz.x + pad * 2.0f, sz.y + pad * 2.0f), TEVector4(22.0f, 22.0f, 22.0f, 22.0f),
                            TEVector2(256.0f, 128.0f), glowCol, zoom);
    }

    DrawTintedNineSlice(dl, texResolver, kNodeBodyTex, screenMin, sz, TEVector4(16.0f, 16.0f, 16.0f, 16.0f),
                        TEVector2(256.0f, 128.0f), TEColor(0.118f, 0.137f, 0.173f, 0.96f), zoom);

    TEColor hdrTint = !WarningText.IsEmpty() ? GetHeaderColorForRole(EGraphNodeRole::Unresolved) : HeaderColor;
    DrawTintedNineSlice(dl, texResolver, kNodeHeaderTex, screenMin, TEVector2(sz.x, headerH),
                        TEVector4(16.0f, 16.0f, 16.0f, 6.0f), TEVector2(256.0f, 64.0f), hdrTint, zoom);

    float textStartX = screenMin.x + 10.0f * zoom;
    TEString iconPath = GetIconPath();
    GraphSpriteRef iconSprite = ResolveTexStr(texResolver, iconPath);
    if (iconSprite.IsValid())
    {
        float icSz = 18.0f * zoom;
        dl.AddImage(iconSprite.TextureID, TEVector2(textStartX, screenMin.y + (headerH - icSz) * 0.5f),
                    TEVector2(textStartX + icSz, screenMin.y + (headerH + icSz) * 0.5f), iconSprite.UVMin,
                    iconSprite.UVMax);
        textStartX += icSz + 8.0f * zoom;
    }

    float rightReserve = 10.0f * zoom + (IsLatent ? 24.0f * zoom : 0.0f);
    float maxTitleW = Max(24.0f, screenMax.x - textStartX - rightReserve);
    TEString dispTitle = TruncateToWidth(Title, maxTitleW);
    float titleH = ApproxTextSize(dispTitle).y;
    dl.AddText(TEVector2(textStartX, screenMin.y + (headerH - titleH) * 0.5f), dispTitle,
               TEColor(0.973f, 0.980f, 0.988f, 1.0f), 13.0f);

    if (IsLatent)
    {
        GraphSpriteRef clockSp = ResolveTex(texResolver, kLatentClockTex);
        float cSz = 18.0f * zoom;
        TEVector2 cMin(screenMax.x - cSz - 8.0f * zoom, screenMin.y + (headerH - cSz) * 0.5f);
        TEVector2 cMax(cMin.x + cSz, cMin.y + cSz);
        if (clockSp.IsValid())
            dl.AddImage(clockSp.TextureID, cMin, cMax, clockSp.UVMin, clockSp.UVMax);
        else
            dl.AddCircle(TEVector2((cMin.x + cMax.x) * 0.5f, (cMin.y + cMax.y) * 0.5f), cSz * 0.42f,
                         TEColor(0.99f, 0.78f, 0.25f, 1.0f), 16, 1.8f);
    }

    DrawPins(dl, screenMin, headerH, zoom, texResolver, isPinConnected);

    if (!WarningText.IsEmpty())
    {
        TEString warnStr = TruncateToWidth("! " + WarningText, sz.x - 20.0f * zoom);
        float warnH = ApproxTextSize(warnStr).y;
        dl.AddText(TEVector2(screenMin.x + 10.0f * zoom, screenMax.y - 11.0f * zoom - warnH * 0.5f), warnStr,
                   TEColor(1.0f, 0.831f, 0.322f, 1.0f), 12.0f);
    }
    else if (CanExpandPins())
    {
        TEString btnLabel = GetExpandButtonLabel();
        TEVector2 lblSz = ApproxTextSize(btnLabel);
        float btnW = lblSz.x + 16.0f * zoom;
        float btnH = 20.0f * zoom;
        TEVector2 bMin(screenMax.x - btnW - 10.0f * zoom, screenMax.y - btnH - 6.0f * zoom);
        TEVector2 bMax(bMin.x + btnW, bMin.y + btnH);
        CachedExpandBtnMin = bMin;
        CachedExpandBtnMax = bMax;

        dl.AddRectFilled(bMin, bMax, TEColor(0.20f, 0.30f, 0.48f, 0.95f), 5.0f * zoom);
        dl.AddText(TEVector2(bMin.x + (btnW - lblSz.x) * 0.5f, bMin.y + (btnH - lblSz.y) * 0.5f), btnLabel,
                   TEColor(0.922f, 0.961f, 1.0f, 1.0f), 12.0f);
    }
}

void GraphNode::DrawOperator(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                             bool hovered, const GraphTextureResolverFn &texResolver,
                             const TEFunction<bool(uint64)> &isPinConnected)
{
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const TEVector2 screenMax(screenMin.x + sz.x, screenMin.y + sz.y);

    if (Selected || hovered)
    {
        TEColor glowCol = Selected ? TEColor(0.28f, 0.78f, 1.0f, 0.92f) : TEColor(0.75f, 0.92f, 0.80f, 0.50f);
        const float pad = 7.0f * zoom;
        DrawTintedNineSlice(dl, texResolver, kNodeGlowTex, TEVector2(screenMin.x - pad, screenMin.y - pad),
                            TEVector2(sz.x + pad * 2.0f, sz.y + pad * 2.0f), TEVector4(22.0f, 22.0f, 22.0f, 22.0f),
                            TEVector2(256.0f, 128.0f), glowCol, zoom);
    }

    DrawTintedNineSlice(dl, texResolver, kNodeOpBadgeTex, screenMin, sz, TEVector4(20.0f, 20.0f, 20.0f, 20.0f),
                        TEVector2(128.0f, 96.0f), HeaderColor, zoom);

    const float textH = ApproxTextSize("Ay").y;
    bool anyInlineDrawn = false;
    auto DrawOpPin = [&](GraphPin &pin, float px, float py, bool isInput)
    {
        pin.CachedCanvasPos = TEVector2(px, py);
        pin.HasInlineWidgetRect = false;
        bool connected = isPinConnected ? isPinConnected(pin.Id) : false;
        GraphSpriteRef sp = ResolveTex(texResolver, connected ? kDataPinFilledTex : kDataPinTex);
        if (sp.IsValid())
        {
            const float half = 6.5f * zoom;
            dl.AddImage(sp.TextureID, TEVector2(px - half, py - half), TEVector2(px + half, py + half), sp.UVMin,
                        sp.UVMax, pin.Color);
        }
        else
        {
            const float r = 5.5f * zoom;
            if (connected)
                dl.AddCircleFilled(pin.CachedCanvasPos, r, pin.Color);
            else
                dl.AddRect(TEVector2(px - r, py - r), TEVector2(px + r, py + r), pin.Color, r, 1.8f);
        }

        if (isInput && !connected && pin.EditableInline)
        {
            float wx = px + 10.0f * zoom;
            float ww = Min(56.0f * zoom, sz.x * 0.44f);
            float wh = 20.0f * zoom;
            if (ww >= 20.0f * zoom)
            {
                pin.CachedInlinePos = TEVector2(wx, py - wh * 0.5f);
                pin.CachedInlineSize = TEVector2(ww, wh);
                pin.HasInlineWidgetRect = true;
                anyInlineDrawn = true;
                if (zoom < 0.60f)
                {
                    dl.AddRectFilled(pin.CachedInlinePos, pin.CachedInlinePos + pin.CachedInlineSize,
                                     TEColor(0.09f, 0.11f, 0.15f, 0.95f), 4.0f * zoom);
                    TEString disp = TruncateToWidth(pin.InlineDefaultValue, ww - 6.0f);
                    dl.AddText(TEVector2(wx + 4.0f * zoom, py - textH * 0.5f), disp,
                               TEColor(0.886f, 0.925f, 0.961f, 1.0f), 12.0f);
                }
            }
        }
    };

    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        float py = screenMin.y + sz.y * ((static_cast<float>(i) + 1.0f) / static_cast<float>(Inputs.Num() + 1));
        DrawOpPin(Inputs[i], screenMin.x + 13.0f * zoom, py, true);
    }
    for (size_t i = 0; i < Outputs.Num(); ++i)
    {
        float py = screenMin.y + sz.y * ((static_cast<float>(i) + 1.0f) / static_cast<float>(Outputs.Num() + 1));
        DrawOpPin(Outputs[i], screenMax.x - 13.0f * zoom, py, false);
    }

    TEVector2 opSz = ApproxTextSize(Operator);
    float symCenterX = anyInlineDrawn ? (screenMin.x + sz.x * 0.66f) : (screenMin.x + sz.x * 0.5f);
    dl.AddText(TEVector2(symCenterX - opSz.x * 0.5f, screenMin.y + (sz.y - opSz.y) * 0.5f), Operator,
               TEColor(0.973f, 1.0f, 0.941f, 1.0f), 14.0f);
}

void GraphNode::DrawNote(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom,
                         bool hovered, const GraphTextureResolverFn &texResolver)
{
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const float headerH = 32.0f * zoom;

    if (Selected || hovered)
    {
        const float pad = 6.0f * zoom;
        TEColor glowCol = Selected ? TEColor(1.0f, 0.85f, 0.30f, 0.90f) : TEColor(1.0f, 0.88f, 0.45f, 0.40f);
        DrawTintedNineSlice(dl, texResolver, kNodeGlowTex, TEVector2(screenMin.x - pad, screenMin.y - pad),
                            TEVector2(sz.x + pad * 2.0f, sz.y + pad * 2.0f), TEVector4(22.0f, 22.0f, 22.0f, 22.0f),
                            TEVector2(256.0f, 128.0f), glowCol, zoom);
    }

    TEColor frameTint(HeaderColor.r * 0.45f, HeaderColor.g * 0.42f, HeaderColor.b * 0.35f + 0.08f, 0.94f);
    DrawTintedNineSlice(dl, texResolver, kNoteFrameTex, screenMin, sz, TEVector4(16.0f, 36.0f, 16.0f, 18.0f),
                        TEVector2(256.0f, 128.0f), frameTint, zoom);

    float tx = screenMin.x + 10.0f * zoom;
    GraphSpriteRef iconSprite = ResolveTexStr(texResolver, GetIconPath());
    if (iconSprite.IsValid())
    {
        float ic = 16.0f * zoom;
        dl.AddImage(iconSprite.TextureID, TEVector2(tx, screenMin.y + (headerH - ic) * 0.5f),
                    TEVector2(tx + ic, screenMin.y + (headerH + ic) * 0.5f), iconSprite.UVMin, iconSprite.UVMax);
        tx += ic + 6.0f * zoom;
    }

    float maxTextW = Max(24.0f, sz.x - (tx - screenMin.x) - 10.0f * zoom);
    TEString dispNote = TruncateToWidth(NoteText, maxTextW);
    float textH = ApproxTextSize(dispNote).y;
    dl.AddText(TEVector2(tx, screenMin.y + (headerH - textH) * 0.5f), dispNote, TEColor(1.0f, 0.953f, 0.749f, 1.0f),
               13.0f);
}

// =============================================================================
// UINodeGraph Canvas Widget
// =============================================================================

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

static bool CheckExecCycleDFS(const UINodeGraph &graph, uint64 current, TESet<uint64> &visiting, TESet<uint64> &visited)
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

UINodeGraph::UINodeGraph(const TEString &id) : m_ID(id) {}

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

GraphNode *UINodeGraph::FindFunctionEntry(const TEString &fnName)
{
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->Role == EGraphNodeRole::FunctionEntry && m_Nodes[i]->SymbolName == fnName)
            return m_Nodes[i].get();
    }
    return nullptr;
}

const GraphNode *UINodeGraph::FindFunctionEntry(const TEString &fnName) const
{
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (m_Nodes[i] && m_Nodes[i]->Role == EGraphNodeRole::FunctionEntry && m_Nodes[i]->SymbolName == fnName)
            return m_Nodes[i].get();
    }
    return nullptr;
}

uint64 UINodeGraph::FindOwningFunctionNodeId(uint64 nodeId) const
{
    if (nodeId == 0)
        return 0;
    const GraphNode *start = FindNode(nodeId);
    if (!start)
        return 0;
    if (start->Role == EGraphNodeRole::FunctionEntry)
        return start->Id;

    TEArray<uint64> stack;
    TESet<uint64> visited;
    stack.Add(nodeId);
    while (!stack.IsEmpty())
    {
        uint64 cur = stack.Back();
        stack.PopBack();
        if (visited.Contains(cur))
            continue;
        visited.Add(cur);
        const GraphNode *n = FindNode(cur);
        if (!n)
            continue;
        if (n->Role == EGraphNodeRole::FunctionEntry)
            return n->Id;
        if (n->Role == EGraphNodeRole::Event)
            continue;
        for (size_t i = 0; i < m_Links.Num(); ++i)
        {
            if (m_Links[i].ToNodeId == cur && !visited.Contains(m_Links[i].FromNodeId))
                stack.Add(m_Links[i].FromNodeId);
        }
    }
    return 0;
}

bool UINodeGraph::IsNodeHiddenByCollapse(uint64 nodeId) const
{
    const GraphNode *n = FindNode(nodeId);
    if (!n || n->Role == EGraphNodeRole::FunctionEntry || n->Role == EGraphNodeRole::Event || n->IsCommentNote())
        return false;
    uint64 ownerId = FindOwningFunctionNodeId(nodeId);
    if (ownerId == 0)
        return false;
    const GraphNode *owner = FindNode(ownerId);
    return owner && owner->Collapsed;
}

void UINodeGraph::FocusNode(uint64 nodeId)
{
    GraphNode *n = FindNode(nodeId);
    if (!n)
        return;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
        if (m_Nodes[i])
            m_Nodes[i]->Selected = (m_Nodes[i]->Id == nodeId);
    m_SelectedNodeId = nodeId;
    if (n->Role == EGraphNodeRole::FunctionEntry)
        n->Collapsed = false;

    TEVector2 sz = n->MeasureSize(1.0f);
    m_Pan.x = (m_LastCanvasSize.x * 0.5f) / m_Zoom - (n->Position.x + sz.x * 0.5f);
    m_Pan.y = (m_LastCanvasSize.y * 0.5f) / m_Zoom - (n->Position.y + sz.y * 0.5f);
    if (OnNodeSelected)
        OnNodeSelected(m_SelectedNodeId);
    uint64 activeFunc = FindOwningFunctionNodeId(m_SelectedNodeId);
    if (activeFunc != m_LastActiveFuncId)
    {
        m_LastActiveFuncId = activeFunc;
        if (OnActiveFunctionChanged)
            OnActiveFunctionChanged(activeFunc);
    }
}

void UINodeGraph::SyncFunctionSignature(uint64 funcEntryId, const TEString &oldSymbolName)
{
    GraphNode *entry = FindNode(funcEntryId);
    if (!entry || entry->Role != EGraphNodeRole::FunctionEntry)
        return;

    const TEString matchName = oldSymbolName.IsEmpty() ? entry->SymbolName : oldSymbolName;
    entry->Title = TEString("\xc6\x92 ") + entry->SymbolName; // UTF-8 'ƒ '
    entry->Subtitle = entry->IsPureFunction ? "Pure" : (entry->ReturnType.IsEmpty() ? "void" : entry->ReturnType);

    auto SyncExecPins = [&](GraphNode &node, bool wantsExec)
    {
        bool hasExecIn = node.FindPinByName("Exec", ENodePinDir::Input) != nullptr;
        bool hasThenOut = node.FindPinByName("Then", ENodePinDir::Output) != nullptr;
        if (!wantsExec)
        {
            for (int32 i = static_cast<int32>(node.Inputs.Num()) - 1; i >= 0; --i)
            {
                if (node.Inputs[static_cast<size_t>(i)].Kind == ENodePinKind::Exec)
                {
                    BreakLinksForPin(node.Id, node.Inputs[static_cast<size_t>(i)].Id);
                    node.Inputs.RemoveAt(static_cast<size_t>(i));
                }
            }
            for (int32 i = static_cast<int32>(node.Outputs.Num()) - 1; i >= 0; --i)
            {
                if (node.Outputs[static_cast<size_t>(i)].Kind == ENodePinKind::Exec)
                {
                    BreakLinksForPin(node.Id, node.Outputs[static_cast<size_t>(i)].Id);
                    node.Outputs.RemoveAt(static_cast<size_t>(i));
                }
            }
        }
        else
        {
            if (!hasExecIn && node.Role != EGraphNodeRole::FunctionEntry)
            {
                GraphPin p;
                p.Id = m_NextPinId++;
                p.NodeId = node.Id;
                p.Name = "Exec";
                p.TypeName = "exec";
                p.Kind = ENodePinKind::Exec;
                p.Dir = ENodePinDir::Input;
                p.Color = GetPinColorForType("exec", ENodePinKind::Exec);
                node.Inputs.Insert(0, p);
            }
            if (!hasThenOut && node.Role != EGraphNodeRole::FunctionReturn)
            {
                GraphPin p;
                p.Id = m_NextPinId++;
                p.NodeId = node.Id;
                p.Name = "Then";
                p.TypeName = "exec";
                p.Kind = ENodePinKind::Exec;
                p.Dir = ENodePinDir::Output;
                p.Color = GetPinColorForType("exec", ENodePinKind::Exec);
                node.Outputs.Insert(0, p);
            }
        }
    };

    SyncExecPins(*entry, !entry->IsPureFunction);

    // Sync ReturnType summary from FunctionReturns if populated
    if (!entry->FunctionReturns.IsEmpty())
        entry->ReturnType = entry->FunctionReturns[0].TypeName;

    // Collect owned FunctionReturn nodes and all matching local call-sites
    TEArray<uint64> retNodeIds;
    TEArray<uint64> callSiteIds;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        if (!m_Nodes[i])
            continue;
        if (m_Nodes[i]->Role == EGraphNodeRole::FunctionReturn &&
            FindOwningFunctionNodeId(m_Nodes[i]->Id) == funcEntryId)
            retNodeIds.Add(m_Nodes[i]->Id);
        else if ((m_Nodes[i]->Role == EGraphNodeRole::Call || m_Nodes[i]->Role == EGraphNodeRole::PureCall) &&
                 m_Nodes[i]->SymbolName == matchName)
            callSiteIds.Add(m_Nodes[i]->Id);
    }

    // Re-snapshot param names/types from entry's Data outputs
    TEArray<TEPair<TEString, TEString>> params;
    for (size_t i = 0; i < entry->Outputs.Num(); ++i)
    {
        if (entry->Outputs[i].Kind == ENodePinKind::Data)
            params.Add(TEPair<TEString, TEString>(entry->Outputs[i].Name, entry->Outputs[i].TypeName));
    }

    // Update owned FunctionReturn nodes
    for (size_t r = 0; r < retNodeIds.Num(); ++r)
    {
        GraphNode *retNode = FindNode(retNodeIds[r]);
        if (!retNode)
            continue;
        retNode->IsPureFunction = entry->IsPureFunction;
        retNode->ReturnType = entry->ReturnType;
        SyncExecPins(*retNode, !entry->IsPureFunction);

        // Remove old data input pins not in FunctionReturns
        for (int32 i = static_cast<int32>(retNode->Inputs.Num()) - 1; i >= 0; --i)
        {
            const auto &pin = retNode->Inputs[static_cast<size_t>(i)];
            if (pin.Kind != ENodePinKind::Data)
                continue;
            bool keep = false;
            for (size_t k = 0; k < entry->FunctionReturns.Num(); ++k)
                if (entry->FunctionReturns[k].Name == pin.Name)
                    keep = true;
            if (!keep)
            {
                BreakLinksForPin(retNode->Id, pin.Id);
                retNode->Inputs.RemoveAt(static_cast<size_t>(i));
            }
        }
        for (size_t k = 0; k < entry->FunctionReturns.Num(); ++k)
        {
            const auto &rv = entry->FunctionReturns[k];
            if (GraphPin *existing = retNode->FindPinByName(rv.Name, ENodePinDir::Input))
            {
                existing->TypeName = rv.TypeName;
                existing->Color = GetPinColorForType(rv.TypeName, ENodePinKind::Data);
            }
            else
            {
                AddPin(*retNode, rv.Name, rv.TypeName, ENodePinKind::Data, ENodePinDir::Input, rv.DefaultValue, true);
            }
        }
    }

    // Update matching call-site nodes
    for (size_t c = 0; c < callSiteIds.Num(); ++c)
    {
        GraphNode *call = FindNode(callSiteIds[c]);
        if (!call)
            continue;
        call->SymbolName = entry->SymbolName;
        call->Title = entry->SymbolName;
        call->IsPureFunction = entry->IsPureFunction;
        call->IsLatent = entry->IsLatent;
        call->Role = entry->IsPureFunction ? EGraphNodeRole::PureCall : EGraphNodeRole::Call;
        SyncExecPins(*call, !entry->IsPureFunction);

        // Sync call-site Data inputs to match FunctionEntry params
        for (int32 i = static_cast<int32>(call->Inputs.Num()) - 1; i >= 0; --i)
        {
            const auto &pin = call->Inputs[static_cast<size_t>(i)];
            if (pin.Kind != ENodePinKind::Data)
                continue;
            bool keep = false;
            for (size_t k = 0; k < params.Num(); ++k)
                if (params[k].Key == pin.Name)
                    keep = true;
            if (!keep)
            {
                BreakLinksForPin(call->Id, pin.Id);
                call->Inputs.RemoveAt(static_cast<size_t>(i));
            }
        }
        for (size_t k = 0; k < params.Num(); ++k)
        {
            if (GraphPin *existing = call->FindPinByName(params[k].Key, ENodePinDir::Input))
            {
                existing->TypeName = params[k].Value;
                existing->Color = GetPinColorForType(params[k].Value, ENodePinKind::Data);
            }
            else
            {
                AddPin(*call, params[k].Key, params[k].Value, ENodePinKind::Data, ENodePinDir::Input, "", true);
            }
        }

        // Sync call-site Data outputs to match FunctionReturns
        for (int32 i = static_cast<int32>(call->Outputs.Num()) - 1; i >= 0; --i)
        {
            const auto &pin = call->Outputs[static_cast<size_t>(i)];
            if (pin.Kind != ENodePinKind::Data)
                continue;
            bool keep = false;
            for (size_t k = 0; k < entry->FunctionReturns.Num(); ++k)
                if (entry->FunctionReturns[k].Name == pin.Name)
                    keep = true;
            if (!keep)
            {
                BreakLinksForPin(call->Id, pin.Id);
                call->Outputs.RemoveAt(static_cast<size_t>(i));
            }
        }
        for (size_t k = 0; k < entry->FunctionReturns.Num(); ++k)
        {
            const auto &rv = entry->FunctionReturns[k];
            if (GraphPin *existing = call->FindPinByName(rv.Name, ENodePinDir::Output))
            {
                existing->TypeName = rv.TypeName;
                existing->Color = GetPinColorForType(rv.TypeName, ENodePinKind::Data);
            }
            else
            {
                AddPin(*call, rv.Name, rv.TypeName, ENodePinKind::Data, ENodePinDir::Output);
            }
        }
    }
    NotifyChanged();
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
    constexpr float kSectionGap = 96.0f;
    constexpr float kDataXGap = 24.0f;
    constexpr float kDataYGap = 16.0f;

    TESet<uint64> placed;

    auto IsPureDataNode = [](const GraphNode *n) -> bool
    {
        if (!n || n->IsCommentNote() || n->Role == EGraphNodeRole::Event || n->Role == EGraphNodeRole::FunctionEntry ||
            n->Role == EGraphNodeRole::FunctionReturn)
            return false;
        for (size_t p = 0; p < n->Inputs.Num(); ++p)
            if (n->Inputs[p].Kind == ENodePinKind::Exec)
                return false;
        for (size_t p = 0; p < n->Outputs.Num(); ++p)
            if (n->Outputs[p].Kind == ENodePinKind::Exec)
                return false;
        return true;
    };

    auto ResolveVerticalOverlap = [&](float px, float py, float pw, float ph) -> float
    {
        constexpr float kPad = 16.0f;
        bool moved = true;
        int32 guard = 0;
        while (moved && guard < 32)
        {
            moved = false;
            ++guard;
            for (size_t k = 0; k < m_Nodes.Num(); ++k)
            {
                const auto &other = m_Nodes[k];
                if (!other || other->IsCommentNote() || !placed.Contains(other->Id))
                    continue;
                TEVector2 oSz = other->MeasureSize(1.0f);
                const bool xOverlap = !(px + pw + kPad <= other->Position.x || px >= other->Position.x + oSz.x + kPad);
                const bool yOverlap = !(py + ph + kPad <= other->Position.y || py >= other->Position.y + oSz.y + kPad);
                if (xOverlap && yOverlap)
                {
                    py = other->Position.y + oSz.y + kPad;
                    moved = true;
                }
            }
        }
        return py;
    };

    // Place pure/data producer nodes on a dedicated lower sub-row below their consumer
    // so Exec wires never pass behind data nodes (Get <Var>, Operator, pure getters).
    TEFunction<float(uint64, float, float)> PlaceDataProducers = [&](uint64 consumerId, float consumerX,
                                                                     float consumerTopY) -> float
    {
        GraphNode *consumer = FindNode(consumerId);
        if (!consumer)
            return consumerTopY;

        const float consumerH = consumer->MeasureSize(1.0f).y;
        float dataY = consumerTopY + Max(consumerH + 24.0f, 104.0f);
        float maxBottomY = consumerTopY + consumerH;

        for (size_t i = 0; i < consumer->Inputs.Num(); ++i)
        {
            if (consumer->Inputs[i].Kind != ENodePinKind::Data)
                continue;
            const GraphLink *inLink = GetIncomingLink(consumerId, consumer->Inputs[i].Id);
            if (!inLink || placed.Contains(inLink->FromNodeId))
                continue;
            GraphNode *prod = FindNode(inLink->FromNodeId);
            if (!IsPureDataNode(prod))
                continue;

            TEVector2 pSz = prod->MeasureSize(1.0f);
            float px = Max(48.0f, consumerX - pSz.x * 0.45f);
            float py = ResolveVerticalOverlap(px, dataY, pSz.x, pSz.y);
            prod->Position = TEVector2(px, py);
            placed.Add(prod->Id);
            if (py + pSz.y > maxBottomY)
                maxBottomY = py + pSz.y;

            float subRight = px - kDataXGap;
            float subY = py;
            for (size_t sp = 0; sp < prod->Inputs.Num(); ++sp)
            {
                if (prod->Inputs[sp].Kind != ENodePinKind::Data)
                    continue;
                const GraphLink *subLink = GetIncomingLink(prod->Id, prod->Inputs[sp].Id);
                if (!subLink || placed.Contains(subLink->FromNodeId))
                    continue;
                GraphNode *subProd = FindNode(subLink->FromNodeId);
                if (!IsPureDataNode(subProd))
                    continue;
                TEVector2 sSz = subProd->MeasureSize(1.0f);
                float spx = Max(48.0f, subRight - sSz.x);
                float spy = ResolveVerticalOverlap(spx, subY, sSz.x, sSz.y);
                subProd->Position = TEVector2(spx, spy);
                placed.Add(subProd->Id);
                subY = spy + sSz.y + kDataYGap;
                if (spy + sSz.y > maxBottomY)
                    maxBottomY = spy + sSz.y;
            }
            dataY = Max(py + pSz.y + kDataYGap, subY);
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

        placed.Add(nodeId);
        node->Position = TEVector2(x, y);
        TEVector2 sz = node->MeasureSize(1.0f);
        float subtreeBottom = PlaceDataProducers(nodeId, x, y);
        if (y + sz.y > subtreeBottom)
            subtreeBottom = y + sz.y;

        // Collect all outgoing Exec targets in pin order (or pure Data chain for Pure FunctionEntry)
        TEArray<uint64> nextTargets;
        for (size_t o = 0; o < node->Outputs.Num(); ++o)
        {
            if (node->Outputs[o].Kind != ENodePinKind::Exec)
                continue;
            TEArray<GraphLink> outs = GetOutgoingLinks(nodeId, node->Outputs[o].Id);
            for (size_t l = 0; l < outs.Num(); ++l)
            {
                if (!placed.Contains(outs[l].ToNodeId))
                    nextTargets.Add(outs[l].ToNodeId);
            }
        }
        if (nextTargets.IsEmpty() && node->Role == EGraphNodeRole::FunctionEntry && node->IsPureFunction)
        {
            for (size_t o = 0; o < node->Outputs.Num(); ++o)
            {
                TEArray<GraphLink> outs = GetOutgoingLinks(nodeId, node->Outputs[o].Id);
                for (size_t l = 0; l < outs.Num(); ++l)
                {
                    GraphNode *t = FindNode(outs[l].ToNodeId);
                    if (t && t->Role == EGraphNodeRole::FunctionReturn && !placed.Contains(t->Id))
                        nextTargets.Add(t->Id);
                }
            }
        }

        float childX = x + sz.x + kXGap;
        float branchY = y;
        for (size_t t = 0; t < nextTargets.Num(); ++t)
        {
            float branchBottom = LayoutExecSubtree(nextTargets[t], childX, branchY, depth + 1);
            if (branchBottom > subtreeBottom)
                subtreeBottom = branchBottom;
            branchY = branchBottom + kYGap;
        }

        return subtreeBottom;
    };

    float cursorY = 64.0f;
    bool hadEvents = false;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || n->IsCommentNote() || n->Role != EGraphNodeRole::Event || placed.Contains(n->Id))
            continue;
        hadEvents = true;
        float bottom = LayoutExecSubtree(n->Id, 48.0f, cursorY, 0);
        cursorY = bottom + kEventGap;
    }

    // Place FunctionEntry lanes cleanly below all Events
    bool hadFuncHeaderGap = false;
    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || n->IsCommentNote() || n->Role != EGraphNodeRole::FunctionEntry || placed.Contains(n->Id))
            continue;
        if (hadEvents && !hadFuncHeaderGap)
        {
            cursorY += (kSectionGap - kEventGap);
            hadFuncHeaderGap = true;
        }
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
                clicked =
                    TimeGUI::ImageButton(id, sprite.TextureID, TEVector2(18.0f, 18.0f), sprite.UVMin, sprite.UVMax);
            else
                clicked = TimeGUI::Button(fallbackLabel);
        }
        else
        {
            clicked = TimeGUI::Button(fallbackLabel);
        }
        if (tooltip && TimeGUI::IsItemHovered())
        {
            TimeGUI::Tooltip(tooltip);
        }
        return clicked;
    };

    TimeGUI::BeginRow(6.0f);
    if (IconBtn("##GraphAutoLayout", "Graph/AutoLayoutIcon", "Auto Layout", "Auto-arrange nodes cleanly"))
    {
        PushUndoSnapshot();
        AutoLayout();
        NotifyChanged();
    }
    if (IconBtn("##GraphZoomFit", "Graph/ZoomFitIcon", "Fit", "Zoom to Fit all nodes (F / Home)"))
    {
        ZoomToFit();
    }
    if (IconBtn("##GraphAddNote", "Graph/NoteNodeIcon", "+ Note", "Add translucent comment note box"))
    {
        PushUndoSnapshot();
        auto note = GraphNode::MakeNote("Designer note...");
        note->Position = TEVector2(-m_Pan.x + 80.0f, -m_Pan.y + 80.0f);
        note->LayoutKey = "note:" + TEString::FromUInt64(m_NextNodeId);
        AddNode(note);
        NotifyChanged();
    }
    if (IconBtn("##GraphAddFunc", "Graph/FunctionNodeIcon", "+ Function", "Add a reusable single-canvas function"))
    {
        m_NewFuncName = "NewFunction";
        m_NewFuncReturnIdx = 0;
        m_NewFuncPure = false;
        m_OpenNewFuncRequested = true;
    }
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

    TimeGUI::TextMuted("  " + TEString::FromInt(static_cast<int32>(m_Zoom * 100.0f + 0.5f)) + "%  |  " +
                       TEString::FromUInt64(m_Nodes.Num()) + " nodes  " + TEString::FromUInt64(m_Links.Num()) +
                       " links  |  Right-click: Add  Alt+Click pin: Break");
    if (!m_DiagnosticsBanner.IsEmpty())
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.78f, 0.25f, 1.0f), "  ! " + m_DiagnosticsBanner);
    }
    TimeGUI::EndRow();
}

void UINodeGraph::DrawGrid(TimeGUIDrawList &dl, const TEVector2 &origin, const TEVector2 &size) const
{
    // Deep, calm UE5-inspired canvas charcoal-navy (#0E1117)
    dl.AddRectFilled(origin, TEVector2(origin.x + size.x, origin.y + size.y),
                     TEColor(14.0f / 255.0f, 17.0f / 255.0f, 23.0f / 255.0f, 1.0f));
    const float minor = 28.0f * m_Zoom;
    if (minor < 8.0f)
        return;

    const float offsetX = m_Pan.x * m_Zoom - static_cast<float>(static_cast<int32>((m_Pan.x * m_Zoom) / minor)) * minor;
    const float offsetY = m_Pan.y * m_Zoom - static_cast<float>(static_cast<int32>((m_Pan.y * m_Zoom) / minor)) * minor;
    const TEColor minorCol(24.0f / 255.0f, 28.0f / 255.0f, 36.0f / 255.0f, 1.0f);
    const TEColor majorCol(35.0f / 255.0f, 41.0f / 255.0f, 54.0f / 255.0f, 1.0f);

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
    const TEColor haloCol(7.0f / 255.0f, 9.0f / 255.0f, 12.0f / 255.0f, 190.0f / 255.0f);

    for (size_t i = 0; i < m_Links.Num(); ++i)
    {
        const GraphLink &l = m_Links[i];
        const GraphNode *nFrom = FindNode(l.FromNodeId);
        const GraphNode *nTo = FindNode(l.ToNodeId);
        const GraphPin *pFrom = nFrom ? nFrom->FindPin(l.FromPinId) : nullptr;
        const GraphPin *pTo = nTo ? nTo->FindPin(l.ToPinId) : nullptr;
        if (!pFrom || !pTo)
            continue;
        if (IsNodeHiddenByCollapse(l.FromNodeId) || IsNodeHiddenByCollapse(l.ToNodeId))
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
        dl.AddBezierCubic(a, cp1, cp2, b, pFrom->Color, baseWidth, 24);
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
                        dl.AddCircleFilled(b, 8.0f * m_Zoom,
                                           TEColor(80.0f / 255.0f, 235.0f / 255.0f, 160.0f / 255.0f, 0.75f));
                    }
                }
                else
                {
                    wireCol = TEColor(0.95f, 0.30f, 0.30f, 1.0f);
                    if (targetPin)
                        dl.AddCircleFilled(targetPin->CachedCanvasPos, 8.0f * m_Zoom,
                                           TEColor(245.0f / 255.0f, 75.0f / 255.0f, 75.0f / 255.0f, 0.75f));
                }
            }

            float sign = (m_LinkStartDir == ENodePinDir::Output) ? 1.0f : -1.0f;
            float dist = Max(Abs(b.x - a.x) * 0.5f, 44.0f * m_Zoom);
            dl.AddBezierCubic(a, TEVector2(a.x + sign * dist, a.y), TEVector2(b.x - sign * dist, b.y), b, haloCol,
                              5.0f * m_Zoom, 24);
            dl.AddBezierCubic(a, TEVector2(a.x + sign * dist, a.y), TEVector2(b.x - sign * dist, b.y), b, wireCol,
                              2.6f * m_Zoom, 24);
        }
    }
}

bool UINodeGraph::DrawInlinePinWidgets(const TEVector2 &origin, const TEVector2 &canvasSize)
{
    if (m_Zoom < 0.60f)
        return false;

    bool anyInteracted = false;
    const TEVector2 mouse = TimeGUI::GetMousePos();
    const bool mouseInCanvas = (mouse.x >= origin.x && mouse.x <= origin.x + canvasSize.x && mouse.y >= origin.y &&
                                mouse.y <= origin.y + canvasSize.y);

    for (size_t i = 0; i < m_Nodes.Num(); ++i)
    {
        auto &n = m_Nodes[i];
        if (!n || n->IsCommentNote() || IsNodeHiddenByCollapse(n->Id))
            continue;

        for (size_t p = 0; p < n->Inputs.Num(); ++p)
        {
            GraphPin &pin = n->Inputs[p];
            if (!pin.HasInlineWidgetRect || pin.Kind != ENodePinKind::Data || !pin.EditableInline ||
                IsPinConnected(pin.Id))
                continue;
            const float x0 = pin.CachedInlinePos.x;
            const float y0 = pin.CachedInlinePos.y;
            const float w = pin.CachedInlineSize.x;
            const float h = pin.CachedInlineSize.y;
            if (x0 + w < origin.x || x0 > origin.x + canvasSize.x || y0 + h < origin.y || y0 > origin.y + canvasSize.y)
                continue;

            const bool over = mouseInCanvas && mouse.x >= x0 && mouse.x <= x0 + w && mouse.y >= y0 && mouse.y <= y0 + h;
            if (over)
                anyInteracted = true;

            TimeGUI::PushID(static_cast<int32>(pin.Id & 0x7FFFFFFF));
            TimeGUI::BeginOverlay(TEVector2(x0, y0), Max(20.0f, w), 2.0f, true);

            TEArray<TEString> choices = pin.EnumOptions;
            if (choices.IsEmpty() && OnQueryPinChoices)
                choices = OnQueryPinChoices(*n, pin.Name, pin.TypeName);

            if (!choices.IsEmpty())
            {
                TEString curVal = pin.InlineDefaultValue;
                if (curVal.Length() >= 2 && curVal[0] == '"' && curVal[curVal.Length() - 1] == '"')
                    curVal = curVal.Substr(1, curVal.Length() - 2);
                int32 selIdx = -1;
                for (size_t ci = 0; ci < choices.Num(); ++ci)
                    if (choices[ci] == curVal)
                        selIdx = static_cast<int32>(ci);
                TEString preview =
                    (selIdx >= 0) ? choices[static_cast<size_t>(selIdx)] : (curVal.IsEmpty() ? "Pick..." : curVal);
                if (TimeGUI::BeginCombo("##pin_cb", preview, UIDimension::Px(Max(48.0f, w))))
                {
                    anyInteracted = true;
                    for (size_t ci = 0; ci < choices.Num(); ++ci)
                    {
                        if (TimeGUI::Selectable(choices[ci], static_cast<int32>(ci) == selIdx))
                        {
                            PushUndoSnapshot();
                            pin.InlineDefaultValue = (pin.TypeName.ToLower() == "string" && choices[ci] != "Custom...")
                                                         ? ("\"" + choices[ci] + "\"")
                                                         : choices[ci];
                            if (choices[ci] == "Custom...")
                                pin.InlineDefaultValue = "";
                            NotifyChanged();
                        }
                    }
                    TimeGUI::EndCombo();
                }
            }
            else if (IsBoolType(pin.TypeName))
            {
                bool bv = (pin.InlineDefaultValue.ToLower() == "true" || pin.InlineDefaultValue == "1");
                if (TimeGUI::Checkbox("##pin_b", &bv))
                {
                    PushUndoSnapshot();
                    pin.InlineDefaultValue = bv ? "true" : "false";
                    NotifyChanged();
                    anyInteracted = true;
                }
            }
            else
            {
                TEString buf = pin.InlineDefaultValue;
                if (TimeGUI::InputText("##pin_txt", buf, UIDimension::Px(Max(24.0f, w))))
                {
                    PushUndoSnapshot();
                    pin.InlineDefaultValue = buf;
                    NotifyChanged();
                    anyInteracted = true;
                }
            }
            TimeGUI::EndOverlay();
            TimeGUI::PopID();
        }
    }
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
            TimeGUI::TextMuted("Add Node");

        TimeGUI::InputText("##PaletteFilter", m_PaletteSearch, "Search reflected functions, vars, flow...");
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
                TimeGUI::TextColored(TEColor(0.45f, 0.78f, 1.0f, 1.0f), lastCat);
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
                                    uint64 fP = (m_PendingWireDir == ENodePinDir::Output) ? m_PendingWirePinId
                                                                                          : targetPins[p].Id;
                                    uint64 tN = (m_PendingWireDir == ENodePinDir::Output) ? newId : m_PendingWireNodeId;
                                    uint64 tP = (m_PendingWireDir == ENodePinDir::Output) ? targetPins[p].Id
                                                                                          : m_PendingWirePinId;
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
            TimeGUI::TextMuted("No matching nodes.");
        TimeGUI::EndPopup();
    }
    else
    {
        m_PendingWireConnect = false;
    }
}

void UINodeGraph::DrawNewFunctionPopup()
{
    if (m_OpenNewFuncRequested)
    {
        TimeGUI::OpenPopup("##UINodeGraphNewFunc");
        m_OpenNewFuncRequested = false;
    }

    if (TimeGUI::BeginPopup("##UINodeGraphNewFunc"))
    {
        TimeGUI::TextColored(GetHeaderColorForRole(EGraphNodeRole::FunctionEntry), "Create Function");
        TimeGUI::Separator();
        TimeGUI::InputText("Name##NewFnName", m_NewFuncName, "e.g. CalcDamage");
        static const TEArray<TEString> kRetTypes = {"void", "float", "int", "bool", "string", "vec2"};
        TimeGUI::Combo("Return Type##NewFnRet", &m_NewFuncReturnIdx, kRetTypes);
        TimeGUI::Checkbox("Pure (no Exec pins)##NewFnPure", &m_NewFuncPure);

        if (TimeGUI::Button("Create Function"))
        {
            TEString fnName = m_NewFuncName.Trim();
            if (!fnName.IsEmpty() && !FindFunctionEntry(fnName))
            {
                PushUndoSnapshot();
                TEString retType = (m_NewFuncReturnIdx >= 0 && m_NewFuncReturnIdx < static_cast<int32>(kRetTypes.Num()))
                                       ? kRetTypes[static_cast<size_t>(m_NewFuncReturnIdx)]
                                       : "void";
                float maxY = 48.0f;
                for (size_t i = 0; i < m_Nodes.Num(); ++i)
                {
                    if (m_Nodes[i] && !m_Nodes[i]->IsCommentNote())
                    {
                        float b = m_Nodes[i]->Position.y + m_Nodes[i]->MeasureSize(1.0f).y;
                        if (b > maxY)
                            maxY = b;
                    }
                }
                auto entry = CreateRef<GraphNode>();
                entry->Role = EGraphNodeRole::FunctionEntry;
                entry->SymbolName = fnName;
                entry->Title = TEString("\xc6\x92 ") + fnName;
                entry->ReturnType = retType;
                entry->IsPureFunction = m_NewFuncPure;
                entry->Subtitle = m_NewFuncPure ? "Pure" : retType;
                entry->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::FunctionEntry);
                entry->LayoutKey = "fn:" + fnName;
                entry->Position = TEVector2(48.0f, maxY + 96.0f);
                if (!m_NewFuncPure)
                    AddPin(*entry, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Output);
                if (retType != "void")
                    entry->FunctionReturns.Add(
                        GraphLocalVar{"ReturnValue", retType, retType == "bool" ? "false" : "0"});
                uint64 entryId = AddNode(entry);

                if (retType != "void" || m_NewFuncPure)
                {
                    auto ret = CreateRef<GraphNode>();
                    ret->Role = EGraphNodeRole::FunctionReturn;
                    ret->SymbolName = "return";
                    ret->Title = "Return";
                    ret->ReturnType = retType;
                    ret->IsPureFunction = m_NewFuncPure;
                    ret->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::FunctionReturn);
                    ret->LayoutKey = "fnret:" + fnName;
                    ret->Position = TEVector2(340.0f, maxY + 96.0f);
                    uint64 retExecIn = 0;
                    if (!m_NewFuncPure)
                        retExecIn = AddPin(*ret, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input).Id;
                    if (retType != "void")
                        AddPin(*ret, "ReturnValue", retType, ENodePinKind::Data, ENodePinDir::Input,
                               retType == "bool" ? "false" : "0", true);
                    uint64 retId = AddNode(ret);
                    if (!m_NewFuncPure && entry->FindPinByName("Exec", ENodePinDir::Output))
                        AddLink(entryId, entry->FindPinByName("Exec", ENodePinDir::Output)->Id, retId, retExecIn);
                }

                FocusNode(entryId);
                NotifyChanged();
                TimeGUI::CloseCurrentPopup();
            }
        }
        TimeGUI::EndPopup();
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

        TimeGUI::TextColored(node->HeaderColor, node->Title);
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

        if (node->Kind == EGraphNodeKind::Operator)
        {
            TimeGUI::Separator();
            TimeGUI::TextMuted("Switch Operator");
            static const char *kOps[] = {"==", "!=", ">", "<", ">=", "<=", "+", "-", "*", "/", "&&", "||"};
            for (size_t i = 0; i < sizeof(kOps) / sizeof(kOps[0]); ++i)
            {
                TEString opStr = kOps[i];
                if (TimeGUI::MenuItem(opStr, "", node->Operator == opStr))
                {
                    PushUndoSnapshot();
                    node->Operator = opStr;
                    node->Title = opStr;
                    node->SymbolName = opStr;
                    const bool isBoolOut = (opStr == "==" || opStr == "!=" || opStr == ">" || opStr == "<" ||
                                            opStr == ">=" || opStr == "<=" || opStr == "&&" || opStr == "||");
                    for (size_t o = 0; o < node->Outputs.Num(); ++o)
                    {
                        node->Outputs[o].TypeName = isBoolOut ? "bool" : "float";
                        node->Outputs[o].Color = GetPinColorForType(node->Outputs[o].TypeName, ENodePinKind::Data);
                    }
                    NotifyChanged();
                }
            }
        }

        TimeGUI::Separator();
        TimeGUI::TextMuted("Header Color Tint");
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
    TimeGUI::BeginRow(6.0f);
    TimeGUI::TextColored(sel->HeaderColor, sel->Title);
    if (!sel->Subtitle.IsEmpty())
        TimeGUI::TextMuted("(" + sel->Subtitle + ")");
    if (!sel->WarningText.IsEmpty())
        TimeGUI::TextColored(TEColor(1.0f, 0.80f, 0.28f, 1.0f), "  ! " + sel->WarningText);

    if (sel->IsCommentNote())
    {
        if (TimeGUI::InputText("##NoteEdit", sel->NoteText))
            NotifyChanged();
    }
    else if (sel->IsLatent)
    {
        TimeGUI::TextColored(TEColor(0.99f, 0.78f, 0.25f, 1.0f), "  [Latent/Async]");
    }
    else if (sel->Role == EGraphNodeRole::FunctionEntry)
    {
        bool pure = sel->IsPureFunction;
        if (TimeGUI::Checkbox("Pure##FnPureToggle", &pure))
        {
            PushUndoSnapshot();
            sel->IsPureFunction = pure;
            SyncFunctionSignature(sel->Id);
        }
        bool col = sel->Collapsed;
        if (TimeGUI::Checkbox("Collapse##FnCollapse", &col))
            sel->Collapsed = col;
        if (TimeGUI::Button("+ Param##FnAddParam"))
        {
            PushUndoSnapshot();
            TEString pName = "param" + TEString::FromInt(static_cast<int32>(sel->Outputs.Num()));
            AddPin(*sel, pName, "float", ENodePinKind::Data, ENodePinDir::Output);
            SyncFunctionSignature(sel->Id);
        }
        if (TimeGUI::Button("+ Return##FnAddRet"))
        {
            PushUndoSnapshot();
            TEString rName = sel->FunctionReturns.IsEmpty()
                                 ? "ReturnValue"
                                 : ("Return" + TEString::FromInt(static_cast<int32>(sel->FunctionReturns.Num())));
            sel->FunctionReturns.Add(GraphLocalVar{rName, "float", "0"});
            SyncFunctionSignature(sel->Id);
        }
    }
    TimeGUI::EndRow();

    if (sel->Role == EGraphNodeRole::FunctionEntry)
    {
        static const TEArray<TEString> kSigTypes = {"float", "int", "bool", "string", "vec2"};
        TEString oldName = sel->SymbolName;
        TEString editName = sel->SymbolName;
        if (TimeGUI::InputText("Name##FnNameEdit", editName))
        {
            TEString trimmed = editName.Trim();
            if (!trimmed.IsEmpty() && trimmed != oldName && !FindFunctionEntry(trimmed))
            {
                PushUndoSnapshot();
                sel->SymbolName = trimmed;
                sel->LayoutKey = "fn:" + trimmed;
                SyncFunctionSignature(sel->Id, oldName);
            }
        }
        for (int32 r = 0; r < static_cast<int32>(sel->FunctionReturns.Num()); ++r)
        {
            auto &rv = sel->FunctionReturns[static_cast<size_t>(r)];
            TimeGUI::PushID(9000 + r);
            TimeGUI::BeginRow(4.0f);
            TimeGUI::TextMuted("Out:");
            if (TimeGUI::InputText("##RetName", rv.Name, UIDimension::Px(110.0f)))
                SyncFunctionSignature(sel->Id);
            int32 tIdx = 0;
            for (size_t k = 0; k < kSigTypes.Num(); ++k)
                if (kSigTypes[k] == rv.TypeName)
                    tIdx = static_cast<int32>(k);
            if (TimeGUI::Combo("##RetType", &tIdx, kSigTypes, UIDimension::Px(80.0f)))
            {
                rv.TypeName = kSigTypes[static_cast<size_t>(tIdx)];
                SyncFunctionSignature(sel->Id);
            }
            if (TimeGUI::Button("x##DelRet"))
            {
                PushUndoSnapshot();
                sel->FunctionReturns.RemoveAt(static_cast<size_t>(r));
                SyncFunctionSignature(sel->Id);
                TimeGUI::EndRow();
                TimeGUI::PopID();
                break;
            }
            TimeGUI::EndRow();
            TimeGUI::PopID();
        }
    }
    TimeGUI::PopID();
}

void UINodeGraph::DrawSelf()
{
    TimeGUI::PushID(m_ID);
    DrawToolbar();

    TEVector2 avail = TimeGUI::GetAvailableRegion();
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

    TimeGUI::InvisibleButton("##GraphCanvas", canvasSize);
    const TEVector4 canvasRect = TimeGUI::GetItemRect();
    const TEVector2 origin(canvasRect.x, canvasRect.y);
    const bool canvasHovered = TimeGUI::IsItemHovered();
    const bool canvasFocused = canvasHovered;

    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    dl.PushClipRect(origin, TEVector2(origin.x + canvasSize.x, origin.y + canvasSize.y));

    DrawGrid(dl, origin, canvasSize);

    if (m_Nodes.IsEmpty())
    {
        TEString hint = "Right-click to add nodes or switch to Code View";
        TEVector2 hSz = TimeGUI::CalcTextSize(hint);
        dl.AddText(TEVector2(origin.x + (canvasSize.x - hSz.x) * 0.5f, origin.y + (canvasSize.y - hSz.y) * 0.5f), hint,
                   TEColor(125.0f / 255.0f, 138.0f / 255.0f, 158.0f / 255.0f, 210.0f / 255.0f));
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
        if (m_Nodes[i] && !m_Nodes[i]->IsCommentNote() && !IsNodeHiddenByCollapse(m_Nodes[i]->Id))
            m_Nodes[i]->Draw(dl, origin, m_Pan, m_Zoom, m_Nodes[i]->Id == m_HoveredNodeId, m_TextureResolver, IsConnFn);
    }

    // Pass 4: Marquee selection box overlay
    if (m_IsMarqueeSelecting)
    {
        TEVector2 rMin(Min(m_MarqueeStart.x, m_MarqueeEnd.x), Min(m_MarqueeStart.y, m_MarqueeEnd.y));
        TEVector2 rMax(Max(m_MarqueeStart.x, m_MarqueeEnd.x), Max(m_MarqueeStart.y, m_MarqueeEnd.y));
        dl.AddRectFilled(rMin, rMax, TEColor(56.0f / 255.0f, 152.0f / 255.0f, 240.0f / 255.0f, 42.0f / 255.0f), 2.0f);
        dl.AddRect(rMin, rMax, TEColor(72.0f / 255.0f, 184.0f / 255.0f, 1.0f, 220.0f / 255.0f), 2.0f, 1.5f);
    }

    // Pass 5: Live interactive in-node value boxes & checkboxes (UE5 parity)
    const bool inlineWidgetUsed = DrawInlinePinWidgets(origin, canvasSize);

    // Interaction
    const TEVector2 mouse = TimeGUI::GetMousePos();
    const TEVector2 mouseDelta = TimeGUI::GetMouseDelta();
    const float mouseWheel = TimeGUI::GetMouseWheel();
    const bool keyAlt = Input::IsKeyPressed(Key::LeftAlt) || Input::IsKeyPressed(Key::RightAlt);
    const bool keyShift = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);
    const bool keyCtrl = Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
    const bool mouseInCanvas = (mouse.x >= origin.x && mouse.x <= origin.x + canvasSize.x && mouse.y >= origin.y &&
                                mouse.y <= origin.y + canvasSize.y);

    if (canvasHovered && !inlineWidgetUsed && Abs(mouseWheel) > 0.001f)
    {
        TEVector2 before = ScreenToWorld(mouse, origin);
        SetZoom(m_Zoom + mouseWheel * 0.1f);
        TEVector2 after = ScreenToWorld(mouse, origin);
        m_Pan.x += (after.x - before.x);
        m_Pan.y += (after.y - before.y);
    }

    // Panning (middle mouse or Alt + left mouse when not clicking a pin)
    if (mouseInCanvas && TimeGUI::IsMouseClicked(2))
    {
        m_IsPanning = true;
    }
    if (m_IsPanning)
    {
        if (TimeGUI::IsMouseDown(2))
        {
            m_Pan.x += mouseDelta.x / m_Zoom;
            m_Pan.y += mouseDelta.y / m_Zoom;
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
                if (IsNodeHiddenByCollapse(n->Id))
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

    // Hover pin or latent badge tooltip (shows full type, default, and Alt+Click hint)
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
                TimeGUI::Text(hp->Name + " (" + hp->TypeName + ")");
                if (!hp->InlineDefaultValue.IsEmpty() && !IsPinConnected(hp->Id))
                    TimeGUI::TextMuted("Default: " + hp->InlineDefaultValue);
                if (IsPinConnected(hp->Id))
                    TimeGUI::TextMuted("Alt + Left-Click to break link(s)");
                TimeGUI::EndTooltip();
            }
        }
        else if (hoveredNode && hoveredNode->IsLatent && hitHeader)
        {
            TimeGUI::BeginTooltip();
            TimeGUI::TextColored(TEColor(0.99f, 0.78f, 0.25f, 1.0f), "Latent / Async");
            TimeGUI::TextMuted("May suspend or run across multiple frames.");
            TimeGUI::EndTooltip();
        }
    }

    // Left click: Alt+Click pin break, pin linking, double-click note edit, expand, resize, select/group-drag, marquee
    if (mouseInCanvas && !inlineWidgetUsed && TimeGUI::IsMouseClicked(0))
    {
        m_EditingNoteId = 0;

        uint64 pNodeId = 0, pPinId = 0;
        ENodePinDir pDir = ENodePinDir::Output;
        ENodePinKind pKind = ENodePinKind::Exec;
        if (HitTestPin(mouse, pNodeId, pPinId, pDir, pKind))
        {
            if (keyAlt)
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
            if (hoveredNode->IsCommentNote() && hitHeader && TimeGUI::IsMouseDoubleClicked(0))
            {
                m_EditingNoteId = hoveredNode->Id;
            }
            else if ((hoveredNode->Role == EGraphNodeRole::Call || hoveredNode->Role == EGraphNodeRole::PureCall) &&
                     TimeGUI::IsMouseDoubleClicked(0) && FindFunctionEntry(hoveredNode->SymbolName) != nullptr)
            {
                FocusNode(FindFunctionEntry(hoveredNode->SymbolName)->Id);
            }
            else
            {
                if (keyShift || keyCtrl)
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
                uint64 activeFunc = FindOwningFunctionNodeId(m_SelectedNodeId);
                if (activeFunc != m_LastActiveFuncId)
                {
                    m_LastActiveFuncId = activeFunc;
                    if (OnActiveFunctionChanged)
                        OnActiveFunctionChanged(activeFunc);
                }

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
            if (!keyShift && !keyCtrl)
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
        if (TimeGUI::IsMouseDown(0))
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
        if (TimeGUI::IsMouseDown(0))
        {
            TEVector2 delta((mouse.x - m_DragStartMouse.x) / m_Zoom, (mouse.y - m_DragStartMouse.y) / m_Zoom);
            if (!m_UndoPushedForDrag && (Abs(delta.x) > 1.0f || Abs(delta.y) > 1.0f))
            {
                PushUndoSnapshot();
                m_UndoPushedForDrag = true;
            }
            const bool doSnap = m_SnapToGrid && !keyShift;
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
        if (TimeGUI::IsMouseDown(0))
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
    if (m_IsLinking && TimeGUI::IsMouseReleased(0))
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
    if (mouseInCanvas && !inlineWidgetUsed && TimeGUI::IsMouseClicked(1))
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

    // Keyboard shortcuts (guarded by !WantTextInput)
    if (canvasFocused && !TimeGUI::WantTextInput() && m_EditingNoteId == 0)
    {
        if (Input::IsKeyPressed(Key::Delete))
        {
            DeleteSelectedNodes();
        }
        else if (keyCtrl && Input::IsKeyPressed(Key::Z))
        {
            Undo();
        }
        else if (keyCtrl && Input::IsKeyPressed(Key::Y))
        {
            Redo();
        }
        else if (keyCtrl && Input::IsKeyPressed(Key::D))
        {
            DuplicateSelectedNodes();
        }
        else if (keyCtrl && Input::IsKeyPressed(Key::C))
        {
            CopySelectedNodes();
        }
        else if (keyCtrl && Input::IsKeyPressed(Key::V))
        {
            PasteCopiedNodes();
        }
        else if (Input::IsKeyPressed(Key::F) || Input::IsKeyPressed(Key::Home))
        {
            ZoomToFit();
        }
    }

    dl.PopClipRect();

    DrawPalettePopup();
    DrawNewFunctionPopup();
    DrawNodeContextMenu();
    DrawSelectedNodeInspectorPopup();
    TimeGUI::PopID();
}
