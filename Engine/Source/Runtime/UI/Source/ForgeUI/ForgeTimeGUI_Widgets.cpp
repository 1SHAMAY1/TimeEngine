#include "PreRequisites.h"
#include "ForgeUIContextAccess.hpp"
#include "ForgeUIBackendAPI.hpp"

// -----------------------------------------------------------------------------
// Text & Labels
// -----------------------------------------------------------------------------
void ForgeTimeGUIBackend::Label(const TEString &text, float fontSize, const TEColor &color)
{
    forge::Label(text.c_str(), fontSize, ForgeToColor(color), ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::Text(const TEString &text)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    const forge::ForgeColor col = ctx ? ctx->GetTheme().textPrimary : forge::ForgeColor(0.953f, 0.957f, 0.965f, 1.0f);
    forge::Label(text.c_str(), 13.5f, col, ctx);
}

void ForgeTimeGUIBackend::TextColored(const TEColor &color, const TEString &text)
{
    forge::Label(text.c_str(), 13.5f, ForgeToColor(color), ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::TextDisabled(const TEString &text) { TextMuted(text); }

void ForgeTimeGUIBackend::TextMuted(const TEString &text)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    const forge::ForgeColor col = ctx ? ctx->GetTheme().textMuted : forge::ForgeColor(0.612f, 0.639f, 0.686f, 1.0f);
    forge::Label(text.c_str(), 13.0f, col, ctx);
}

void ForgeTimeGUIBackend::TextWrapped(const TEString &text, float maxWidth)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    const forge::ForgeColor col = ctx ? ctx->GetTheme().textPrimary : forge::ForgeColor(0.953f, 0.957f, 0.965f, 1.0f);
    forge::TextWrapped(text.c_str(), maxWidth, 13.5f, col, ctx);
}

static UIDimension ResolveSafeWidgetWidth(const UIDimension &width, float minW = 36.0f, bool clampFit = false)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return width;
    const float remaining = forge::GetRemainingRowWidth(ctx);
    const float safeMax = remaining > minW ? remaining : minW;
    if (safeMax <= 0.0f)
        return width;

    if (width.Kind == UIDimensionKind::Px)
        return UIDimension::Px(width.Value < safeMax ? width.Value : safeMax);
    if (width.Kind == UIDimensionKind::Fit && !clampFit)
        return width;
    return UIDimension::Px(safeMax);
}

// -----------------------------------------------------------------------------
// Buttons & Images
// -----------------------------------------------------------------------------
bool ForgeTimeGUIBackend::Button(const TEString &label, const ButtonConfig &cfg)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);

    forge::ForgeButtonStyle style = forge::ForgeButtonStyle::FromTheme(ctx->GetTheme());
    style.contentAlign = static_cast<forge::ForgeButtonContentAlign>(cfg.Align);
    if (cfg.Primary)
    {
        style.normalBg = ctx->GetTheme().accent;
        style.hoveredBg = ctx->GetTheme().accentHover;
        style.activeBg = ctx->GetTheme().widgetActive;
    }
    if (cfg.NormalBg.a > 0.0f)
        style.normalBg = ForgeToColor(cfg.NormalBg);
    if (cfg.HoveredBg.a > 0.0f)
        style.hoveredBg = ForgeToColor(cfg.HoveredBg);
    if (cfg.ActiveBg.a > 0.0f)
        style.activeBg = ForgeToColor(cfg.ActiveBg);
    if (cfg.BorderColor.a > 0.0f)
        style.borderColor = ForgeToColor(cfg.BorderColor);
    if (cfg.TextColor.a > 0.0f)
        style.textColor = ForgeToColor(cfg.TextColor);
    if (cfg.NormalSkin.IsValid())
        style.normalSkin = ForgeToNineSlice(cfg.NormalSkin);
    if (cfg.HoverSkin.IsValid())
        style.hoveredSkin = ForgeToNineSlice(cfg.HoverSkin);
    if (cfg.ActiveSkin.IsValid())
        style.activeSkin = ForgeToNineSlice(cfg.ActiveSkin);

    const UIDimension safeW = ResolveSafeWidgetWidth(cfg.Width, 24.0f, false);
    const uint64_t expectedId = ctx->GetID(visible.c_str());
    if (cfg.Disabled)
        forge::BeginDisabled(true, ctx);
    const bool clicked = forge::Button(visible.c_str(), ForgeToDim(safeW), ForgeToDim(cfg.Height), style, ctx);
    if (cfg.Disabled)
        forge::EndDisabled(ctx);
    if (ctx->GetLastItem().id != expectedId)
        ctx->RecordLastItem(0, {}, false, false, false, false, false, false, false, false);

    if (!cfg.Tooltip.IsEmpty() && forge::IsItemHovered(ctx))
        SetTooltip(cfg.Tooltip);
    return clicked;
}

bool ForgeTimeGUIBackend::Button(const TEString &label, UIDimension width, UIDimension height)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    const forge::ForgeButtonStyle style = forge::ForgeButtonStyle::FromTheme(ctx->GetTheme());
    const UIDimension safeW = ResolveSafeWidgetWidth(width, 24.0f, false);
    const uint64_t expectedId = ctx->GetID(visible.c_str());
    const bool clicked = forge::Button(visible.c_str(), ForgeToDim(safeW), ForgeToDim(height), style, ctx);
    if (ctx->GetLastItem().id != expectedId)
        ctx->RecordLastItem(0, {}, false, false, false, false, false, false, false, false);
    return clicked;
}

bool ForgeTimeGUIBackend::InvisibleButton(const TEString &id, const TEVector2 &size)
{
    return forge::InvisibleButton(id.c_str(), ForgeToVec2(size), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::ImageButton(const TEString &id, UITextureID texture, const TEVector2 &size,
                                      const TEVector2 &uv0, const TEVector2 &uv1)
{
    return forge::ImageButton(id.c_str(), texture, ForgeToVec2(size), ForgeToVec2(uv0), ForgeToVec2(uv1),
                              ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::Image(UITextureID texture, const TEVector2 &size, const TEVector2 &uv0, const TEVector2 &uv1,
                                const TEColor &tint)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    const forge::ForgeVec2 pos = forge::AllocateSlot(size.x, size.y, ctx);
    ctx->GetDrawList().AddTexturedQuad(pos, forge::ForgeVec2(pos.x + size.x, pos.y + size.y), ForgeToVec2(uv0),
                                       ForgeToVec2(uv1), texture, ForgeToColorU32(tint));
    ctx->RecordLastItem(ctx->GetID("Image"), forge::ForgeRect(pos.x, pos.y, size.x, size.y), false, false, false);
}

// -----------------------------------------------------------------------------
// Selection, Toggles, Sliders & Drags
// -----------------------------------------------------------------------------
bool ForgeTimeGUIBackend::Checkbox(const TEString &label, bool *value)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    const forge::ForgeCheckboxStyle style = forge::ForgeCheckboxStyle::FromTheme(ctx->GetTheme());
    return forge::Checkbox(visible.c_str(), value, style, ctx);
}

bool ForgeTimeGUIBackend::ToggleSwitch(const TEString &label, bool *value, const TEVector2 &size)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx || !value)
        return false;

    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    forge::ForgeToggleSwitchStyle style = forge::ForgeToggleSwitchStyle::FromTheme(ctx->GetTheme());
    if (size.x > 0.0f)
        style.trackWidth = size.x;
    if (size.y > 0.0f)
        style.trackHeight = size.y;
    return forge::ToggleSwitch(visible.c_str(), value, style, ctx);
}

bool ForgeTimeGUIBackend::RadioButton(const TEString &label, bool active)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::RadioButton(visible.c_str(), active, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::RadioButton(const TEString &label, int32_t *value, int32_t buttonValue)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::RadioButton(visible.c_str(), value, buttonValue, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::Selectable(const TEString &label, bool selected, const TEVector2 &size)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::Selectable(visible.c_str(), selected, ForgeToVec2(size), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::Selectable(const TEString &label, bool *selected, const TEVector2 &size)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::Selectable(visible.c_str(), selected, ForgeToVec2(size), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::SliderFloat(const TEString &label, float *value, const SliderConfig &cfg)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    const float rem = forge::GetRemainingRowWidth(ctx);
    const float cw = forge::GetContentWidth(ctx);
    const bool needSafeSlot = (rem < cw - 0.5f && rem < 32.0f);
    bool pushedSlot = false;
    if (needSafeSlot)
    {
        const forge::ForgeVec2 pos = forge::AllocateSlot(32.0f, 26.0f, ctx);
        forge::PushContainerLayout(pos.x, pos.y, 32.0f, 4.0f, false);
        pushedSlot = true;
    }
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    forge::ForgeSliderStyle style = forge::ForgeSliderStyle::FromTheme(ctx->GetTheme());
    style.valueFormat = cfg.Format;
    style.layout = static_cast<forge::ForgeSliderLayout>(cfg.Layout);
    style.thumbShape = static_cast<forge::ForgeSliderThumbShape>(cfg.ThumbShape);
    const UIDimension safeW = ResolveSafeWidgetWidth(cfg.Width, 32.0f, true);
    const bool changed = forge::SliderFloat(visible.c_str(), value, cfg.Min, cfg.Max, ForgeToDim(safeW), style, ctx);
    if (!cfg.Tooltip.IsEmpty() && forge::IsItemHovered(ctx))
        SetTooltip(cfg.Tooltip);
    if (pushedSlot)
        forge::PopContainerLayout();
    return changed;
}

bool ForgeTimeGUIBackend::SliderFloat(const TEString &label, float *value, float minVal, float maxVal,
                                      UIDimension width, const char *format)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    const float rem = forge::GetRemainingRowWidth(ctx);
    const float cw = forge::GetContentWidth(ctx);
    const bool needSafeSlot = (rem < cw - 0.5f && rem < 32.0f);
    bool pushedSlot = false;
    if (needSafeSlot)
    {
        const forge::ForgeVec2 pos = forge::AllocateSlot(32.0f, 26.0f, ctx);
        forge::PushContainerLayout(pos.x, pos.y, 32.0f, 4.0f, false);
        pushedSlot = true;
    }
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    forge::ForgeSliderStyle style = forge::ForgeSliderStyle::FromTheme(ctx->GetTheme());
    style.valueFormat = format;
    const UIDimension safeW = ResolveSafeWidgetWidth(width, 32.0f, true);
    const bool changed = forge::SliderFloat(visible.c_str(), value, minVal, maxVal, ForgeToDim(safeW), style, ctx);
    if (pushedSlot)
        forge::PopContainerLayout();
    return changed;
}

bool ForgeTimeGUIBackend::SliderInt(const TEString &label, int32_t *value, const SliderConfig &cfg)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    const float rem = forge::GetRemainingRowWidth(ctx);
    const float cw = forge::GetContentWidth(ctx);
    const bool needSafeSlot = (rem < cw - 0.5f && rem < 32.0f);
    bool pushedSlot = false;
    if (needSafeSlot)
    {
        const forge::ForgeVec2 pos = forge::AllocateSlot(32.0f, 26.0f, ctx);
        forge::PushContainerLayout(pos.x, pos.y, 32.0f, 4.0f, false);
        pushedSlot = true;
    }
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    forge::ForgeSliderStyle style = forge::ForgeSliderStyle::FromTheme(ctx->GetTheme());
    style.valueFormat = cfg.Format;
    style.layout = static_cast<forge::ForgeSliderLayout>(cfg.Layout);
    style.thumbShape = static_cast<forge::ForgeSliderThumbShape>(cfg.ThumbShape);
    const UIDimension safeW = ResolveSafeWidgetWidth(cfg.Width, 32.0f, true);
    const int32_t minI = static_cast<int32_t>(cfg.Min);
    const int32_t maxI = static_cast<int32_t>(cfg.Max);
    const bool changed = forge::SliderInt(visible.c_str(), value, minI, maxI, ForgeToDim(safeW), style, ctx);
    if (!cfg.Tooltip.IsEmpty() && forge::IsItemHovered(ctx))
        SetTooltip(cfg.Tooltip);
    if (pushedSlot)
        forge::PopContainerLayout();
    return changed;
}

bool ForgeTimeGUIBackend::SliderInt(const TEString &label, int32_t *value, int32_t minVal, int32_t maxVal,
                                    UIDimension width)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    const float rem = forge::GetRemainingRowWidth(ctx);
    const float cw = forge::GetContentWidth(ctx);
    const bool needSafeSlot = (rem < cw - 0.5f && rem < 32.0f);
    bool pushedSlot = false;
    if (needSafeSlot)
    {
        const forge::ForgeVec2 pos = forge::AllocateSlot(32.0f, 26.0f, ctx);
        forge::PushContainerLayout(pos.x, pos.y, 32.0f, 4.0f, false);
        pushedSlot = true;
    }
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    const forge::ForgeSliderStyle style = forge::ForgeSliderStyle::FromTheme(ctx->GetTheme());
    const UIDimension safeW = ResolveSafeWidgetWidth(width, 32.0f, true);
    const bool changed = forge::SliderInt(visible.c_str(), value, minVal, maxVal, ForgeToDim(safeW), style, ctx);
    if (pushedSlot)
        forge::PopContainerLayout();
    return changed;
}

struct ScopedRemainingRowSlot
{
    bool Pushed = false;

    explicit ScopedRemainingRowSlot(forge::ForgeContext *ctx, float height = 26.0f, float minWidth = 0.0f)
    {
        if (!ctx)
            return;
        const float rem = forge::GetRemainingRowWidth(ctx);
        const float cw = forge::GetContentWidth(ctx);
        // Also wrap when rem == 0 inside a horizontal row so nested widgets (e.g. ColorPicker sliders)
        // never get clamped to 0px by ClampRowWidth and trip ForgeUI's thumb clamp assertion.
        if (rem < cw - 0.5f)
        {
            const float slotW = (rem > minWidth) ? rem : minWidth;
            if (slotW > 0.0f)
            {
                const forge::ForgeVec2 pos = forge::AllocateSlot(slotW, height, ctx);
                forge::PushContainerLayout(pos.x, pos.y, slotW, 4.0f, false);
                Pushed = true;
            }
        }
    }
    ~ScopedRemainingRowSlot()
    {
        if (Pushed)
            forge::PopContainerLayout();
    }
};

bool ForgeTimeGUIBackend::DragFloat(const TEString &label, float *value, float speed, float minVal, float maxVal,
                                    const char *format)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    ScopedRemainingRowSlot rowSlot(ctx, 26.0f);
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::DragFloat(visible.c_str(), value, speed, minVal, maxVal, format ? format : "%.2f", ctx);
}

bool ForgeTimeGUIBackend::DragFloat2(const TEString &label, float values[2], float speed, float minVal, float maxVal)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    ScopedRemainingRowSlot rowSlot(ctx, 26.0f);
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::DragFloat2(visible.c_str(), values, speed, minVal, maxVal, "%.2f", ctx);
}

bool ForgeTimeGUIBackend::DragFloat3(const TEString &label, float values[3], float speed, float minVal, float maxVal)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    ScopedRemainingRowSlot rowSlot(ctx, 26.0f);
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::DragFloat3(visible.c_str(), values, speed, minVal, maxVal, "%.2f", ctx);
}

bool ForgeTimeGUIBackend::DragFloat4(const TEString &label, float values[4], float speed, float minVal, float maxVal)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    ScopedRemainingRowSlot rowSlot(ctx, 26.0f);
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::DragFloat4(visible.c_str(), values, speed, minVal, maxVal, "%.2f", ctx);
}

bool ForgeTimeGUIBackend::DragInt(const TEString &label, int32_t *value, float speed, int32_t minVal, int32_t maxVal)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    ScopedRemainingRowSlot rowSlot(ctx, 26.0f);
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::DragInt(visible.c_str(), value, speed, minVal, maxVal, ctx);
}

// -----------------------------------------------------------------------------
// Text & Numeric Inputs (Zero Raw char[] Buffers)
// -----------------------------------------------------------------------------
static void CopyStringToByteBuf(const TEString &src, TEArray<uint8_t> &buf, size_t minCap)
{
    const size_t needed = (src.Length() + 64u > minCap) ? (src.Length() + 64u) : minCap;
    buf.Resize(needed, 0u);
    const char *raw = src.c_str();
    for (size_t i = 0; i < src.Length() && i + 1u < needed; ++i)
        buf[i] = static_cast<uint8_t>(raw[i]);
    buf[src.Length() < needed ? src.Length() : (needed - 1u)] = 0u;
}

static UIDimension ResolveRowSafeInputWidth(const UIDimension &width)
{
    return ResolveSafeWidgetWidth(width, 60.0f, true);
}

static void ApplyTextCaretBlink(forge::ForgeContext *ctx, uint32_t vertStart, bool modified)
{
    if (!ctx)
        return;
    auto &s = ForgeUIContextAccess::GetState();
    const uint64_t focusedId = ctx->GetInput().focusedId;
    if (!forge::IsItemFocused(ctx) || focusedId == forge::FORGE_INVALID_ID)
        return;

    if (modified || s.ActiveCaretWidgetId != focusedId)
    {
        s.ActiveCaretWidgetId = focusedId;
        s.CaretBlinkResetTime = s.AccumulatedTime;
        return;
    }

    const double elapsed = s.AccumulatedTime - s.CaretBlinkResetTime;
    if (elapsed < 0.0)
        return;
    const double period = 1.06;
    const double cycles = static_cast<double>(static_cast<int64_t>(elapsed / period));
    const double phase = elapsed - cycles * period;
    if (phase < 0.53)
        return;

    // Hide the 1.5px accent-colored Rectangle caret quad during the OFF half of the blink cycle
    forge::ForgeDrawList &dl = ctx->GetDrawList();
    const uint32_t vertEnd = dl.GetVertexCount();
    const forge::ForgeDrawVertex *verts = dl.GetVertices();
    if (!verts || vertEnd < vertStart + 4u)
        return;

    const uint32_t accentCol = ctx->GetTheme().accent.ToRGBA8();
    for (uint32_t i = vertStart; i + 4u <= vertEnd; i += 4u)
    {
        const uint32_t shapeType = (verts[i].shapePacked >> 16u) & 0xFu;
        if (shapeType == static_cast<uint32_t>(forge::ForgeShapeType::Rectangle) && verts[i].color == accentCol)
        {
            const float dx = verts[i + 1u].pos.x - verts[i].pos.x;
            const float dy = verts[i + 2u].pos.y - verts[i].pos.y;
            if (dx > 0.5f && dx <= 3.0f && dy >= 8.0f)
            {
                dl.OffsetVertexPositions(i, i + 4u, -10000.0f, -10000.0f);
                break;
            }
        }
    }
}

bool ForgeTimeGUIBackend::InputInt(const TEString &label, int32_t *value, int32_t step, int32_t stepFast)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::InputInt(visible.c_str(), value, step, stepFast, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::InputText(const TEString &label, TEString &value, UIDimension width)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    TEArray<uint8_t> buf;
    CopyStringToByteBuf(value, buf, 512u);
    const uint32_t vBefore = ctx->GetDrawList().GetVertexCount();
    const bool changed = forge::TextInput(visible.c_str(), reinterpret_cast<char *>(buf.Data()), buf.Num(),
                                          ForgeToDim(ResolveRowSafeInputWidth(width)), ctx);
    ApplyTextCaretBlink(ctx, vBefore, changed);
    if (changed)
        value = TEString(reinterpret_cast<const char *>(buf.Data()));
    return changed;
}

bool ForgeTimeGUIBackend::InputTextWithHint(const TEString &label, const TEString &hint, TEString &value,
                                            UIDimension width)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    TEArray<uint8_t> buf;
    CopyStringToByteBuf(value, buf, 512u);
    const uint32_t vBefore = ctx->GetDrawList().GetVertexCount();
    const bool changed = forge::InputTextWithHint(visible.c_str(), hint.c_str(), reinterpret_cast<char *>(buf.Data()),
                                                  buf.Num(), ForgeToDim(ResolveRowSafeInputWidth(width)), ctx);
    ApplyTextCaretBlink(ctx, vBefore, changed);
    if (changed)
        value = TEString(reinterpret_cast<const char *>(buf.Data()));
    return changed;
}

bool ForgeTimeGUIBackend::InputTextMultiline(const TEString &label, TEString &value, const TEVector2 &size)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    TEArray<uint8_t> buf;
    CopyStringToByteBuf(value, buf, 4096u);
    const uint32_t vBefore = ctx->GetDrawList().GetVertexCount();
    const bool changed = forge::InputTextMultiline(visible.c_str(), reinterpret_cast<char *>(buf.Data()), buf.Num(),
                                                   ForgeToVec2(size), ctx);
    ApplyTextCaretBlink(ctx, vBefore, changed);
    if (changed)
        value = TEString(reinterpret_cast<const char *>(buf.Data()));
    return changed;
}

// -----------------------------------------------------------------------------
// Color, Progress & Tabs
// -----------------------------------------------------------------------------
bool ForgeTimeGUIBackend::ColorPicker(const TEString &label, TEColor &color, UIDimension width)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    // forge::ColorPicker emits 4 stacked slots (swatch + R/G/B) without pushing its own column container;
    // always push a dedicated vertical column slot (even when rem == cw inside a zero-label BeginPropertyRow)
    // so swatch + R/G/B always stack vertically and never collapse to 0px width or overlap the next row.
    const float rem = forge::GetRemainingRowWidth(ctx);
    const float slotW = (rem > 64.0f) ? rem : 64.0f;
    const forge::ForgeVec2 slotPos = forge::AllocateSlot(slotW, 122.0f, ctx);
    forge::PushContainerLayout(slotPos.x, slotPos.y, slotW, 4.0f, false);
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    forge::ForgeColor fc = ForgeToColor(color);
    const UIDimension safeW = ResolveSafeWidgetWidth(width, 64.0f, true);
    const bool changed = forge::ColorPicker(visible.c_str(), &fc, ForgeToDim(safeW), ctx);
    forge::PopContainerLayout();
    if (changed)
        color = ForgeFromColor(fc);
    return changed;
}

bool ForgeTimeGUIBackend::ColorEdit4(const TEString &label, TEColor &color)
{
    return ColorPicker(label, color, UIDimension::Grow());
}

bool ForgeTimeGUIBackend::ColorButton(const TEString &descId, const TEColor &color, const TEVector2 &size)
{
    ForgeScopedHiddenID idScope(descId);
    const TEString visible = ForgeStripHiddenID(descId);
    return forge::ColorButton(visible.c_str(), ForgeToColor(color), ForgeToVec2(size),
                              ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::ProgressBar(float fraction, UIDimension width, UIDimension height)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    const forge::ForgeProgressBarStyle style = forge::ForgeProgressBarStyle::FromTheme(ctx->GetTheme());
    const UIDimension safeW = ResolveSafeWidgetWidth(width, 40.0f, true);
    forge::ProgressBarStyled(fraction, ForgeToDim(safeW), ForgeToDim(height), style, ctx);
}

bool ForgeTimeGUIBackend::BeginTabBar(const TEString &id)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    auto &s = ForgeUIContextAccess::GetState();
    if (int32_t *pending = s.PendingTabBarSelections.Find(id))
    {
        if (int32_t *selected = ctx->GetIntState(ctx->GetID(id.c_str()), 0))
            *selected = *pending;
        s.PendingTabBarSelections.Remove(id);
    }
    return forge::BeginTabBar(id.c_str(), ctx);
}

bool ForgeTimeGUIBackend::BeginTabItem(const TEString &label, bool *open)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::BeginTabItem(visible.c_str(), open, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::EndTabItem() { forge::EndTabItem(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::EndTabBar() { forge::EndTabBar(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::SetTabBarActiveIndex(const TEString &tabBarId, int32_t index)
{
    auto &s = ForgeUIContextAccess::GetState();
    s.PendingTabBarSelections[tabBarId] = index;
}

bool ForgeTimeGUIBackend::TabBar(const TEString &id, const TEArray<TEString> &tabNames, int32_t *selectedTab)
{
    auto &s = ForgeUIContextAccess::GetState();
    if (selectedTab)
    {
        if (int32_t *pending = s.PendingTabBarSelections.Find(id))
        {
            *selectedTab = *pending;
            s.PendingTabBarSelections.Remove(id);
        }
    }
    TEArray<const char *> ptrs;
    ptrs.Reserve(tabNames.Num());
    for (size_t i = 0; i < tabNames.Num(); ++i)
        ptrs.Add(tabNames[i].c_str());
    return forge::TabBar(id.c_str(), ptrs.Data(), ptrs.Num(), selectedTab, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::CollapsingHeader(const TEString &label, bool defaultOpen)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::CollapsingHeader(visible.c_str(), defaultOpen, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::CollapsingHeader(const TEString &label, bool *isExpanded)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::CollapsingHeader(visible.c_str(), isExpanded, ForgeUIContextAccess::GetContext());
}

// -----------------------------------------------------------------------------
// Item State Queries
// -----------------------------------------------------------------------------
bool ForgeTimeGUIBackend::IsItemHovered() { return forge::IsItemHovered(ForgeUIContextAccess::GetContext()); }

bool ForgeTimeGUIBackend::IsItemActive() { return forge::IsItemActive(ForgeUIContextAccess::GetContext()); }

bool ForgeTimeGUIBackend::IsItemFocused() { return forge::IsItemFocused(ForgeUIContextAccess::GetContext()); }

bool ForgeTimeGUIBackend::IsItemClicked(int32_t button)
{
    return forge::IsItemClicked(button, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::IsItemDeactivatedAfterEdit()
{
    return forge::IsItemDeactivatedAfterEdit(ForgeUIContextAccess::GetContext());
}

UIRect ForgeTimeGUIBackend::GetItemRect()
{
    return ForgeFromRect(forge::GetItemRect(ForgeUIContextAccess::GetContext()));
}

void ForgeTimeGUIBackend::SetKeyboardFocusHere(int32_t offset)
{
    forge::SetKeyboardFocusHere(offset, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::IsItemNavFocused() { return forge::IsItemNavFocused(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::DrawFocusRing(const UIRect &bounds, float cornerRadius)
{
    forge::DrawFocusRing(ForgeToRect(bounds), cornerRadius, ForgeUIContextAccess::GetContext());
}
