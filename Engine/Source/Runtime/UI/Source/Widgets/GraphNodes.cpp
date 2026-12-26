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
static constexpr const char *kInputBoxTex = "InputBox";
static constexpr const char *kButtonNormalTex = "ButtonNormal";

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
                                      const TEVector2 &texSize, const TEColor &tint, float fallbackRounding,
                                      float marginScale)
{
    GraphSpriteRef sprite = ResolveTex(resolver, path);
    if (sprite.IsValid())
    {
        TimeGUI::DrawImageNineSlice(sprite.TextureID, pos, size, margins,
                                    sprite.PixelSize.x > 0.0f ? sprite.PixelSize : texSize,
                                    TEVector4(tint.r, tint.g, tint.b, tint.a), sprite.UVMin, sprite.UVMax,
                                    marginScale);
    }
    else
    {
        dl.AddRectFilled(pos, TEVector2(pos.x + size.x, pos.y + size.y), PackGraphColor(tint), fallbackRounding);
    }
}

static TEString TruncateToWidth(const TEString &text, float maxWidth)
{
    if (text.IsEmpty() || maxWidth <= 14.0f)
        return text;
    if (TimeGUI::CalcTextSize(text).x <= maxWidth)
        return text;

    TEString out = text;
    while (out.Length() > 3)
    {
        out = out.Substr(0, out.Length() - 1);
        TEString candidate = out + "...";
        if (TimeGUI::CalcTextSize(candidate).x <= maxWidth)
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
        return TEColor(1.0f, 1.0f, 1.0f, 1.0f); // Pure crisp white

    TEString lower = typeName.ToLower();
    if (lower == "bool" || lower == "boolean")
        return TEColor(0.98f, 0.32f, 0.32f, 1.0f); // Vivid Red (#FA5252)
    if (lower == "int" || lower == "int32" || lower == "int64" || lower == "uint32" || lower == "uint64")
        return TEColor(0.13f, 0.79f, 0.59f, 1.0f); // Bright Cyan-Teal (#20C997)
    if (lower == "float" || lower == "float32" || lower == "float64" || lower == "double" || lower == "number")
        return TEColor(0.32f, 0.81f, 0.40f, 1.0f); // Vivid Emerald (#51CF66)
    if (lower == "string" || lower == "testring" || lower == "text")
        return TEColor(0.94f, 0.40f, 0.58f, 1.0f); // Vivid Magenta (#F06595)
    if (lower == "vec2" || lower == "tevector2" || lower == "vec3" || lower == "tevector" || lower == "vector")
        return TEColor(0.99f, 0.77f, 0.10f, 1.0f); // Vivid Gold (#FCC419)
    if (lower == "entity" || lower == "object" || lower == "asset" || lower == "class")
        return TEColor(0.20f, 0.60f, 0.94f, 1.0f); // Vivid Sky Blue (#339AF0)
    if (lower == "color" || lower == "tecolor")
        return TEColor(0.95f, 0.55f, 0.98f, 1.0f); // Orchid
    return TEColor(0.80f, 0.84f, 0.89f, 1.0f);     // High-contrast light slate (#CBD5E1)
}

TEColor GetHeaderColorForRole(EGraphNodeRole role, EFlowControlKind flowKind)
{
    switch (role)
    {
    case EGraphNodeRole::Event:
        return TEColor(0.788f, 0.165f, 0.165f, 1.0f); // Crimson (#C92A2A)
    case EGraphNodeRole::Call:
    case EGraphNodeRole::PureCall:
        return TEColor(0.098f, 0.443f, 0.761f, 1.0f); // Cobalt (#1971C2)
    case EGraphNodeRole::GetProperty:
        return TEColor(0.047f, 0.522f, 0.600f, 1.0f); // Lighter Teal (#0C8599)
    case EGraphNodeRole::SetProperty:
    case EGraphNodeRole::VarDecl:
        return TEColor(0.043f, 0.447f, 0.522f, 1.0f); // Rich Teal (#0B7285)
    case EGraphNodeRole::FlowControl:
        if (flowKind == EFlowControlKind::Parallel)
            return TEColor(0.439f, 0.282f, 0.910f, 1.0f); // Violet (#7048E8)
        return TEColor(0.212f, 0.310f, 0.780f, 1.0f);     // Slate-Blue (#364FC7)
    case EGraphNodeRole::Operator:
    case EGraphNodeRole::Literal:
        return TEColor(0.169f, 0.541f, 0.243f, 1.0f); // Forest Green (#2B8A3E)
    case EGraphNodeRole::Unresolved:
        return TEColor(0.902f, 0.467f, 0.0f, 1.0f); // Amber (#E67700)
    case EGraphNodeRole::Note:
        return TEColor(0.961f, 0.624f, 0.0f, 1.0f); // Warm Amber (#F59F00)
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
    const float headerH = 34.0f;
    const float rowH = 26.0f;

    // Header width: left pad (10) + icon (18) + gap (8) + title + right pad (16)
    float titleW = TimeGUI::CalcTextSize(Title).x + 56.0f;

    // Left column max width: pin gutter (26) + label + inline widget (if editable)
    float leftColW = 0.0f;
    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        const GraphPin &pin = Inputs[i];
        float w = 26.0f + TimeGUI::CalcTextSize(pin.Name).x;
        if (pin.Kind == ENodePinKind::Data && pin.EditableInline)
        {
            float widgetW = !pin.EnumOptions.IsEmpty() ? 104.0f : GetInlineWidgetWidthForType(pin.TypeName);
            w += 8.0f + widgetW;
        }
        if (w > leftColW)
            leftColW = w;
    }

    // Right column max width: label + pin gutter (26)
    float rightColW = 0.0f;
    for (size_t i = 0; i < Outputs.Num(); ++i)
    {
        float w = 26.0f + TimeGUI::CalcTextSize(Outputs[i].Name).x;
        if (w > rightColW)
            rightColW = w;
    }

    float bodyW = leftColW + rightColW + ((leftColW > 0.0f && rightColW > 0.0f) ? 28.0f : 16.0f);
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
    const float textH = TimeGUI::CalcTextSize("Ay").y;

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
                dl.AddLine(p1, p2, PackGraphColor(pCol), 1.8f);
                dl.AddLine(p2, p3, PackGraphColor(pCol), 1.8f);
                dl.AddLine(p3, p1, PackGraphColor(pCol), 1.8f);
            }
        }
        else
        {
            if (connected)
                dl.AddCircleFilled(TEVector2(x, y), pinRadius, PackGraphColor(pCol), 12);
            else
                dl.AddCircle(TEVector2(x, y), pinRadius, PackGraphColor(pCol), 12, 1.8f);
        }
    };

    // Draw right-side outputs first so we know exact right-column boundary if needed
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
            float maxLabelW = Max(24.0f, nodeSize.x * 0.45f - 24.0f * zoom);
            TEString label = TruncateToWidth(pin.Name, maxLabelW);
            float lw = TimeGUI::CalcTextSize(label).x;
            float tx = px - 12.0f * zoom - lw;
            if (tx < rightMinTextX)
                rightMinTextX = tx;
            dl.AddText(TEVector2(tx, py - textH * 0.5f), TIMEGUI_COL32(237, 242, 247, 255), label);
        }
    }

    // Draw left-side inputs + cache inline widget rect for unconnected editable Data inputs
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
        float availRight = (i < Outputs.Num() ? (rightMinTextX - 10.0f * zoom) : (screenMin.x + nodeSize.x - 12.0f * zoom));
        float labelW = 0.0f;
        if (!pin.Name.IsEmpty())
        {
            float reserveWidget = (!connected && pin.Kind == ENodePinKind::Data && pin.EditableInline) ? 28.0f * zoom : 0.0f;
            float maxLabelW = Max(22.0f, availRight - labelStartX - reserveWidget);
            TEString label = TruncateToWidth(pin.Name, maxLabelW);
            labelW = TimeGUI::CalcTextSize(label).x;
            dl.AddText(TEVector2(labelStartX, py - textH * 0.5f), TIMEGUI_COL32(237, 242, 247, 255), label);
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

                // When zoomed out below 0.60, draw a crisp static value badge (interactive TimeGUI widgets render at >= 0.60)
                if (zoom < 0.60f)
                {
                    DrawTintedNineSliceOrRect(dl, texResolver, kInputBoxTex, pin.CachedInlinePos, pin.CachedInlineSize,
                                              TEVector4(6.0f, 6.0f, 6.0f, 6.0f), TEVector2(64.0f, 32.0f),
                                              TEColor(0.09f, 0.11f, 0.15f, 0.95f), 4.0f * zoom, zoom);
                    TEString disp = TruncateToWidth(pin.InlineDefaultValue, finalW - 6.0f);
                    dl.AddText(TEVector2(widgetX + 4.0f * zoom, py - textH * 0.5f), TIMEGUI_COL32(214, 224, 236, 255),
                               disp);
                }
            }
        }
    }
}

void GraphNode::Draw(TimeGUIDrawList &dl, const TEVector2 &canvasOrigin, const TEVector2 &pan, float zoom, bool hovered,
                     const GraphTextureResolverFn &texResolver, const TEFunction<bool(uint64)> &isPinConnected)
{
    const TEVector2 screenMin(canvasOrigin.x + (Position.x + pan.x) * zoom,
                              canvasOrigin.y + (Position.y + pan.y) * zoom);
    const TEVector2 sz = MeasureSize(zoom);
    const TEVector2 screenMax(screenMin.x + sz.x, screenMin.y + sz.y);
    const float headerH = 34.0f * zoom;
    CachedExpandBtnMin = TEVector2(0.0f, 0.0f);
    CachedExpandBtnMax = TEVector2(0.0f, 0.0f);

    // 1. Selection / Hover soft outer glow (tightly matched to NodeBody silhouette)
    if (Selected || hovered)
    {
        TEColor glowCol = Selected ? TEColor(0.28f, 0.78f, 1.0f, 0.95f) : TEColor(0.75f, 0.87f, 0.98f, 0.50f);
        const float pad = 8.0f * zoom;
        DrawTintedNineSliceOrRect(dl, texResolver, kNodeGlowTex, TEVector2(screenMin.x - pad, screenMin.y - pad),
                                  TEVector2(sz.x + pad * 2.0f, sz.y + pad * 2.0f),
                                  TEVector4(22.0f, 22.0f, 22.0f, 22.0f), TEVector2(256.0f, 128.0f), glowCol,
                                  12.0f * zoom, zoom);
    }

    // 2. High-contrast dark slate NodeBody (pixel-aligned 9-slice, zero wireframe box)
    DrawTintedNineSliceOrRect(dl, texResolver, kNodeBodyTex, screenMin, sz, TEVector4(16.0f, 16.0f, 16.0f, 16.0f),
                              TEVector2(256.0f, 128.0f), TEColor(0.118f, 0.137f, 0.173f, 0.96f), 10.0f * zoom, zoom);

    // 3. Full-height luminous category NodeHeader
    TEColor hdrTint = !WarningText.IsEmpty() ? GetHeaderColorForRole(EGraphNodeRole::Unresolved) : HeaderColor;
    DrawTintedNineSliceOrRect(dl, texResolver, kNodeHeaderTex, screenMin, TEVector2(sz.x, headerH),
                              TEVector4(16.0f, 16.0f, 16.0f, 6.0f), TEVector2(256.0f, 64.0f), hdrTint, 10.0f * zoom,
                              zoom);

    // 4. Header icon + vertically centered crisp white title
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

    float maxTitleW = Max(24.0f, screenMax.x - textStartX - 10.0f * zoom);
    TEString dispTitle = TruncateToWidth(Title, maxTitleW);
    float titleH = TimeGUI::CalcTextSize(dispTitle).y;
    dl.AddText(TEVector2(textStartX, screenMin.y + (headerH - titleH) * 0.5f), TIMEGUI_COL32(248, 250, 252, 255),
               dispTitle);

    // 5. Pins & inline widget rect calculation
    DrawPins(dl, screenMin, headerH, zoom, texResolver, isPinConnected);

    // 6. Footer: Warning badge or right-aligned Expand button pill
    if (!WarningText.IsEmpty())
    {
        TEString warnStr = TruncateToWidth("! " + WarningText, sz.x - 20.0f * zoom);
        float warnH = TimeGUI::CalcTextSize(warnStr).y;
        dl.AddText(TEVector2(screenMin.x + 10.0f * zoom, screenMax.y - 11.0f * zoom - warnH * 0.5f),
                   TIMEGUI_COL32(255, 212, 82, 255), warnStr);
    }
    else if (CanExpandPins())
    {
        TEString btnLabel = GetExpandButtonLabel();
        TEVector2 lblSz = TimeGUI::CalcTextSize(btnLabel);
        float btnW = lblSz.x + 16.0f * zoom;
        float btnH = 20.0f * zoom;
        TEVector2 bMin(screenMax.x - btnW - 10.0f * zoom, screenMax.y - btnH - 6.0f * zoom);
        TEVector2 bMax(bMin.x + btnW, bMin.y + btnH);
        CachedExpandBtnMin = bMin;
        CachedExpandBtnMax = bMax;

        DrawTintedNineSliceOrRect(dl, texResolver, kButtonNormalTex, bMin, TEVector2(btnW, btnH),
                                  TEVector4(8.0f, 8.0f, 8.0f, 8.0f), TEVector2(64.0f, 32.0f),
                                  TEColor(0.20f, 0.30f, 0.48f, 0.95f), 5.0f * zoom, zoom);
        dl.AddText(TEVector2(bMin.x + (btnW - lblSz.x) * 0.5f, bMin.y + (btnH - lblSz.y) * 0.5f),
                   TIMEGUI_COL32(235, 245, 255, 255), btnLabel);
    }
}

// ── FlowControlGraphNode ────────────────────────────────────────────────────

FlowControlGraphNode::FlowControlGraphNode(EFlowControlKind flowKind) : FlowKind(flowKind)
{
    Kind = EGraphNodeKind::FlowControl;
    Role = EGraphNodeRole::FlowControl;
    Category = "Flow Control";
    HeaderColor = GetHeaderColorForRole(EGraphNodeRole::FlowControl, flowKind);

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
        // Keep Default and Completed pins at bottom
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
    HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Operator);
}

TEVector2 OperatorGraphNode::MeasureSize(float zoom) const
{
    const size_t rows = Inputs.Num() > 0 ? Inputs.Num() : (IsUnary ? 1 : 2);
    const float h = Max(IsUnary ? 44.0f : 62.0f, static_cast<float>(rows) * 26.0f + 12.0f);
    float symW = TimeGUI::CalcTextSize(Operator).x;
    bool hasEditableInput = false;
    for (size_t i = 0; i < Inputs.Num(); ++i)
    {
        if (Inputs[i].EditableInline && !Inputs[i].InlineDefaultValue.IsEmpty())
            hasEditableInput = true;
    }
    float w = Max(hasEditableInput ? 136.0f : 96.0f, symW + (hasEditableInput ? 96.0f : 64.0f));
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
        TEColor glowCol = Selected ? TEColor(0.28f, 0.78f, 1.0f, 0.92f) : TEColor(0.75f, 0.92f, 0.80f, 0.50f);
        const float pad = 7.0f * zoom;
        DrawTintedNineSliceOrRect(dl, texResolver, kNodeGlowTex, TEVector2(screenMin.x - pad, screenMin.y - pad),
                                  TEVector2(sz.x + pad * 2.0f, sz.y + pad * 2.0f),
                                  TEVector4(22.0f, 22.0f, 22.0f, 22.0f), TEVector2(256.0f, 128.0f), glowCol,
                                  16.0f * zoom, zoom);
    }

    // Crisp Forest Green operator pill (zero wireframe ghost box)
    DrawTintedNineSliceOrRect(dl, texResolver, kNodeOpBadgeTex, screenMin, sz, TEVector4(20.0f, 20.0f, 20.0f, 20.0f),
                              TEVector2(128.0f, 96.0f), HeaderColor, 16.0f * zoom, zoom);

    // Clean pin sprites on left & right edges + live inline value box for unconnected inputs
    const float textH = TimeGUI::CalcTextSize("Ay").y;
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
                        sp.UVMax, PackGraphColor(pin.Color));
        }
        else
        {
            const float r = 5.5f * zoom;
            if (connected)
                dl.AddCircleFilled(pin.CachedCanvasPos, r, PackGraphColor(pin.Color), 12);
            else
                dl.AddCircle(pin.CachedCanvasPos, r, PackGraphColor(pin.Color), 12, 1.8f);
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
                    DrawTintedNineSliceOrRect(dl, texResolver, kInputBoxTex, pin.CachedInlinePos, pin.CachedInlineSize,
                                              TEVector4(6.0f, 6.0f, 6.0f, 6.0f), TEVector2(64.0f, 32.0f),
                                              TEColor(0.09f, 0.11f, 0.15f, 0.95f), 4.0f * zoom, zoom);
                    TEString disp = TruncateToWidth(pin.InlineDefaultValue, ww - 6.0f);
                    dl.AddText(TEVector2(wx + 4.0f * zoom, py - textH * 0.5f), TIMEGUI_COL32(226, 236, 245, 255), disp);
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

    // Centered crisp high-contrast operator symbol (shifted slightly right if left has inline boxes)
    TEVector2 opSz = TimeGUI::CalcTextSize(Operator);
    float symCenterX = anyInlineDrawn ? (screenMin.x + sz.x * 0.66f) : (screenMin.x + sz.x * 0.5f);
    dl.AddText(TEVector2(symCenterX - opSz.x * 0.5f, screenMin.y + (sz.y - opSz.y) * 0.5f),
               TIMEGUI_COL32(248, 255, 240, 255), Operator);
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
    HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Note);
    Size = TEVector2(280.0f, 130.0f);
}

TEString NoteGraphNode::GetIconPath() const { return IconPath.IsEmpty() ? "Graph/NoteNodeIcon" : IconPath; }

TEVector2 NoteGraphNode::MeasureSize(float zoom) const
{
    float w = Size.x < 140.0f ? 140.0f : Size.x;
    float h = Size.y < 72.0f ? 72.0f : Size.y;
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
    const float headerH = 32.0f * zoom;

    if (Selected || hovered)
    {
        const float pad = 6.0f * zoom;
        TEColor glowCol = Selected ? TEColor(1.0f, 0.85f, 0.30f, 0.90f) : TEColor(1.0f, 0.88f, 0.45f, 0.40f);
        DrawTintedNineSliceOrRect(dl, texResolver, kNodeGlowTex, TEVector2(screenMin.x - pad, screenMin.y - pad),
                                  TEVector2(sz.x + pad * 2.0f, sz.y + pad * 2.0f),
                                  TEVector4(22.0f, 22.0f, 22.0f, 22.0f), TEVector2(256.0f, 128.0f), glowCol,
                                  10.0f * zoom, zoom);
    }

    TEColor frameTint(HeaderColor.r * 0.45f, HeaderColor.g * 0.42f, HeaderColor.b * 0.35f + 0.08f, 0.94f);
    DrawTintedNineSliceOrRect(dl, texResolver, kNoteFrameTex, screenMin, sz, TEVector4(16.0f, 36.0f, 16.0f, 18.0f),
                              TEVector2(256.0f, 128.0f), frameTint, 10.0f * zoom, zoom);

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
    float textH = TimeGUI::CalcTextSize(dispNote).y;
    dl.AddText(TEVector2(tx, screenMin.y + (headerH - textH) * 0.5f), TIMEGUI_COL32(255, 243, 191, 255), dispNote);
}

TERef<GraphNode> NoteGraphNode::Clone() const
{
    auto copy = CreateRef<NoteGraphNode>(NoteText);
    CopyBaseTo(*copy);
    return copy;
}
