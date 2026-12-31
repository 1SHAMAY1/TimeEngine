#include "PreRequisites.h"
#include "ForgeUIContextAccess.hpp"
#include "ForgeUIBackendAPI.hpp"

// -----------------------------------------------------------------------------
// Native Overlay-Routed Combos (Unclipped via ForgeContext::m_overlayDrawList + Input Gate)
// -----------------------------------------------------------------------------
static UIDimension ResolveComboWidth(const UIDimension &width, const TEString &previewValue = TEString())
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    float safeMax = 200.0f;
    float contentW = 200.0f;
    if (ctx)
    {
        contentW = forge::GetContentWidth(ctx);
        const float remaining = forge::GetRemainingRowWidth(ctx);
        safeMax = remaining > 56.0f ? remaining : 56.0f;
    }

    if (width.Kind == UIDimensionKind::Px)
        return UIDimension::Px(width.Value < safeMax ? width.Value : safeMax);
    if (width.Kind == UIDimensionKind::Percent)
    {
        const float desired = contentW * width.Value;
        const float clamped = desired < 56.0f ? 56.0f : (desired < safeMax ? desired : safeMax);
        return UIDimension::Px(clamped);
    }
    if (width.Kind == UIDimensionKind::Fit)
    {
        float textW = 64.0f;
        if (ctx && !previewValue.IsEmpty())
            textW = ctx->GetActiveFont().MeasureText(previewValue.c_str(), 13.0f).x;
        const float desired = textW + 44.0f;
        const float minW = desired < 80.0f ? 80.0f : desired;
        return UIDimension::Px(minW < safeMax ? minW : safeMax);
    }
    return UIDimension::Px(safeMax);
}

bool ForgeTimeGUIBackend::BeginCombo(const TEString &label, const TEString &previewValue, UIDimension width)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    const UIDimension resolvedDim = ResolveComboWidth(width, previewValue);
    const float resolvedW =
        (resolvedDim.Kind == UIDimensionKind::Px) ? resolvedDim.Value : forge::GetContentWidth(ctx);
    const forge::ForgeVec2 posBefore = forge::GetLayoutCursor();
    const forge::ForgeID comboId = ctx->GetID(visible.c_str());

    const bool open = forge::BeginCombo(visible.c_str(), previewValue.c_str(), ForgeToDim(resolvedDim), ctx);

    // forge::BeginCombo does not record LastItem; record trigger bounds cleanly for GetItemRect / IsItemHovered
    const forge::ForgeRect triggerBounds(posBefore.x, posBefore.y, resolvedW, 28.0f);
    const bool hovered =
        !ctx->IsDisabled() && ctx->IsInputAllowedForCurrentWindow() && triggerBounds.Contains(ctx->GetInput().mousePos);
    ctx->RecordLastItem(comboId, triggerBounds, hovered, open, false);

    if (open)
    {
        const float popupW = (resolvedW > 140.0f) ? resolvedW : 140.0f;
        float popupX = posBefore.x;
        if (popupX + popupW > ctx->RootWidth() - 4.0f)
            popupX = ctx->RootWidth() - popupW - 4.0f;
        if (popupX < 4.0f)
            popupX = 4.0f;
        const float popupY = posBefore.y + 30.0f;

        if (popupX != posBefore.x || popupW != resolvedW)
        {
            forge::PopContainerLayout();
            forge::PushContainerLayout(popupX + 4.0f, popupY + 4.0f, popupW - 8.0f, 2.0f, false);
        }

        const float *cachedHPtr = s.ComboPopupHeights.Find(comboId);
        const float maxPopupH =
            Min(320.0f, Max(80.0f, (ctx->RootHeight() > popupY + 8.0f) ? (ctx->RootHeight() - popupY - 8.0f) : 80.0f));
        const float rawCachedH = (cachedHPtr && *cachedHPtr > 24.0f) ? *cachedHPtr : 120.0f;
        const float cachedH = (rawCachedH < maxPopupH) ? rawCachedH : maxPopupH;
        const forge::ForgeID popupWinId = forge::HashCombine(comboId, 0x434F4D424F504F50ULL);
        const forge::ForgeRect popupRect(popupX, popupY, popupW, cachedH);
        const uint64_t curFrame = ctx->FrameIndex();
        uint64_t *lastSeen = s.ComboLastSeenFrame.Find(comboId);
        const bool openingThisFrame = (!lastSeen || curFrame > *lastSeen + 1u);
        s.ComboLastSeenFrame[comboId] = curFrame;

        ctx->SubmitHoveredWindow(popupWinId, popupRect);
        if (popupRect.Contains(ctx->GetInput().mousePos))
            s.CurFrameHoveredWindowId = popupWinId;
        ctx->BeginInputWindow(popupWinId, openingThisFrame);
        ctx->BeginOverlayDraw();
        s.CurFrameOverlayMenuCount++;

        const float initH = (120.0f < maxPopupH) ? 120.0f : maxPopupH;
        const forge::ForgeTheme &theme = ctx->GetTheme();
        forge::ForgeDrawList &dl = ctx->GetDrawList();
        const uint32_t bgStart = dl.GetVertexCount();
        const forge::ForgeVec2 pMin(popupX, popupY);
        const forge::ForgeVec2 pMax(popupX + popupW, popupY + initH);
        dl.AddShadow(pMin + forge::ForgeVec2(0.0f, 6.0f), pMax + forge::ForgeVec2(0.0f, 6.0f), 6.0f, 14.0f,
                     forge::ForgeColor(0.0f, 0.0f, 0.0f, 0.72f).ToRGBA8());
        const float topR = (theme.panelBg.r * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.r * 1.20f);
        const float topG = (theme.panelBg.g * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.g * 1.20f);
        const float topB = (theme.panelBg.b * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.b * 1.20f);
        const uint32_t fillTop = forge::ForgeColor(topR, topG, topB, 0.98f).ToRGBA8();
        const uint32_t fillBot = forge::ForgeColor(theme.panelBg.r * 0.72f, theme.panelBg.g * 0.72f,
                                                   theme.panelBg.b * 0.72f, 0.98f)
                                     .ToRGBA8();
        dl.AddRoundedRectWithBorderGradient(
            pMin, pMax, theme.widgetRounding, fillTop, fillBot, 1.0f, theme.border.ToRGBA8(),
            forge::ForgeColor(theme.border.r, theme.border.g, theme.border.b, theme.border.a * 0.42f).ToRGBA8());
        const uint32_t bgEnd = dl.GetVertexCount();
        dl.PushClipRect(forge::ForgeVec4(popupX, popupY, popupX + popupW, popupY + maxPopupH));

        ForgeUIComboFrame cf;
        cf.ComboId = comboId;
        cf.BgVertStart = bgStart;
        cf.BgVertEnd = bgEnd;
        cf.TriggerX = posBefore.x;
        cf.TriggerY = posBefore.y;
        cf.TriggerW = resolvedW;
        cf.TriggerH = 28.0f;
        cf.PopupX = popupX;
        cf.PopupY = popupY;
        cf.PopupW = popupW;
        cf.InitialH = initH;
        s.ComboFrameStack.Add(cf);
    }
    return open;
}

void ForgeTimeGUIBackend::EndCombo()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (ctx && !s.ComboFrameStack.IsEmpty())
    {
        const ForgeUIComboFrame cf = s.ComboFrameStack.Back();
        s.ComboFrameStack.PopBack();
        const float usedH = forge::GetLayoutCursor().y - cf.PopupY;
        const float maxPopupH =
            Min(320.0f, Max(80.0f, (ctx->RootHeight() > cf.PopupY + 8.0f) ? (ctx->RootHeight() - cf.PopupY - 8.0f) : 80.0f));
        const float rawDesiredH = usedH > 24.0f ? (usedH + 8.0f) : 32.0f;
        const float desiredH = (rawDesiredH < maxPopupH) ? rawDesiredH : maxPopupH;
        const float deltaH = desiredH - cf.InitialH;
        ctx->GetDrawList().PopClipRect();
        if (cf.BgVertEnd > cf.BgVertStart)
            ctx->GetDrawList().PatchRoundedBoxHeight(cf.BgVertStart, cf.BgVertEnd, deltaH);
        s.ComboPopupHeights[cf.ComboId] = desiredH;
        ctx->EndOverlayDraw();
        ctx->EndInputWindow();

        // Close open combo on Escape or click outside trigger + popup area and consume the dismiss input
        auto &in = ctx->GetInput();
        const forge::ForgeRect trigRect(cf.TriggerX, cf.TriggerY, cf.TriggerW, cf.TriggerH);
        const forge::ForgeRect popRect(cf.PopupX, cf.PopupY, cf.PopupW, desiredH);
        const bool dismissEscape = in.keyEscape;
        const bool dismissOutside =
            (in.mousePressed[0] && !trigRect.Contains(in.mousePos) && !popRect.Contains(in.mousePos));
        if (dismissEscape || dismissOutside)
        {
            if (bool *openState = ctx->GetBoolState(cf.ComboId, false))
                *openState = false;
            if (dismissOutside)
                in.mousePressed[0] = false;
            if (dismissEscape)
                in.keyEscape = false;
        }
    }
    forge::EndCombo(ctx);
}

bool ForgeTimeGUIBackend::Combo(const TEString &label, int32_t *currentItem, const TEArray<TEString> &items,
                                UIDimension width)
{
    if (!currentItem || items.IsEmpty())
        return false;

    const TEString preview =
        (*currentItem >= 0 && static_cast<size_t>(*currentItem) < items.Num()) ? items[*currentItem] : TEString("");
    const UIDimension resolvedDim = ResolveComboWidth(width, preview);

    bool changed = false;
    if (BeginCombo(label, preview, resolvedDim))
    {
        for (size_t i = 0; i < items.Num(); ++i)
        {
            const bool isSelected = (*currentItem == static_cast<int32_t>(i));
            if (Selectable(items[i], isSelected, TEVector2(0.0f, 0.0f)))
            {
                if (*currentItem != static_cast<int32_t>(i))
                {
                    *currentItem = static_cast<int32_t>(i);
                    changed = true;
                }
                CloseCurrentPopup();
            }
        }
        EndCombo();
    }
    return changed;
}

// -----------------------------------------------------------------------------
// Native Menus, Popups, Tooltips & Modals
// -----------------------------------------------------------------------------
bool ForgeTimeGUIBackend::BeginMenuBar() { return forge::BeginMenuBar(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::EndMenuBar() { forge::EndMenuBar(ForgeUIContextAccess::GetContext()); }

bool ForgeTimeGUIBackend::BeginMenu(const TEString &label, bool enabled)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    const bool open = forge::BeginMenu(visible.c_str(), enabled, ctx);
    if (open && ctx)
    {
        const forge::ForgeVec2 cur = forge::GetLayoutCursor();
        const float w = 210.0f;
        float menuX = cur.x - 4.0f;
        if (menuX + w > ctx->RootWidth() - 4.0f)
            menuX = ctx->RootWidth() - w - 4.0f;
        if (menuX < 4.0f)
            menuX = 4.0f;

        const forge::ForgeID menuId = forge::HashCombine(ctx->GetID(visible.c_str()), 0x4D454E55504F50ULL);
        const float *cachedHPtr = s.MenuPopupHeights.Find(menuId);
        const float cachedH = (cachedHPtr && *cachedHPtr > 24.0f) ? *cachedHPtr : 120.0f;
        const forge::ForgeRect menuRect(menuX, cur.y - 4.0f, w, cachedH);
        const uint64_t curFrame = ctx->FrameIndex();
        uint64_t *lastSeen = s.MenuLastSeenFrame.Find(menuId);
        const bool openingThisFrame = (!lastSeen || curFrame > *lastSeen + 1u);
        s.MenuLastSeenFrame[menuId] = curFrame;

        ctx->SubmitHoveredWindow(menuId, menuRect);
        if (menuRect.Contains(ctx->GetInput().mousePos))
            s.CurFrameHoveredWindowId = menuId;
        ctx->BeginInputWindow(menuId, openingThisFrame);
        ctx->BeginOverlayDraw();
        s.CurFrameOverlayMenuCount++;

        const float initH = 120.0f;
        const forge::ForgeTheme &theme = ctx->GetTheme();
        forge::ForgeDrawList &dl = ctx->GetDrawList();
        const uint32_t bgStart = dl.GetVertexCount();
        const forge::ForgeVec2 pMin(menuX, cur.y - 4.0f);
        const forge::ForgeVec2 pMax(menuX + w, cur.y + initH);
        dl.AddShadow(pMin + forge::ForgeVec2(0.0f, 6.0f), pMax + forge::ForgeVec2(0.0f, 6.0f), 6.0f, 14.0f,
                     forge::ForgeColor(0.0f, 0.0f, 0.0f, 0.72f).ToRGBA8());
        const float topR = (theme.panelBg.r * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.r * 1.20f);
        const float topG = (theme.panelBg.g * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.g * 1.20f);
        const float topB = (theme.panelBg.b * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.b * 1.20f);
        const uint32_t fillTop = forge::ForgeColor(topR, topG, topB, 0.98f).ToRGBA8();
        const uint32_t fillBot = forge::ForgeColor(theme.panelBg.r * 0.72f, theme.panelBg.g * 0.72f,
                                                   theme.panelBg.b * 0.72f, 0.98f)
                                     .ToRGBA8();
        dl.AddRoundedRectWithBorderGradient(
            pMin, pMax, theme.widgetRounding, fillTop, fillBot, 1.0f, theme.border.ToRGBA8(),
            forge::ForgeColor(theme.border.r, theme.border.g, theme.border.b, theme.border.a * 0.42f).ToRGBA8());
        const uint32_t bgEnd = dl.GetVertexCount();

        ForgeUIMenuFrame mf;
        mf.MenuId = menuId;
        mf.BgVertStart = bgStart;
        mf.BgVertEnd = bgEnd;
        mf.PosX = cur.x;
        mf.PosY = cur.y;
        mf.Width = w;
        mf.InitialH = initH;
        s.MenuFrameStack.Add(mf);
    }
    return open;
}

void ForgeTimeGUIBackend::EndMenu()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (ctx && !s.MenuFrameStack.IsEmpty())
    {
        const ForgeUIMenuFrame mf = s.MenuFrameStack.Back();
        s.MenuFrameStack.PopBack();
        const float usedH = forge::GetLayoutCursor().y - mf.PosY;
        const float desiredH = usedH > 24.0f ? (usedH + 8.0f) : 32.0f;
        const float deltaH = desiredH - mf.InitialH;
        if (mf.BgVertEnd > mf.BgVertStart)
            ctx->GetDrawList().PatchRoundedBoxHeight(mf.BgVertStart, mf.BgVertEnd, deltaH);
        s.MenuPopupHeights[mf.MenuId] = desiredH;
        ctx->EndOverlayDraw();
        ctx->EndInputWindow();
    }
    forge::EndMenu(ctx);
}

bool ForgeTimeGUIBackend::MenuItem(const TEString &label, const TEString &shortcut, bool selected, bool enabled)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::MenuItem(visible.c_str(), shortcut.c_str(), selected, enabled, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::MenuItem(const TEString &label, const TEString &shortcut, bool *selected, bool enabled)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::MenuItem(visible.c_str(), shortcut.c_str(), selected, enabled, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::OpenPopup(const TEString &strId)
{
    forge::OpenPopup(strId.c_str(), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::IsPopupOpen(const TEString &strId)
{
    return forge::IsPopupOpen(strId.c_str(), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::BeginPopup(const TEString &strId)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    const bool wasOpen = forge::IsPopupOpen(strId.c_str(), ctx);
    const bool opened = forge::BeginPopup(strId.c_str(), ctx);
    if (opened)
    {
        s.ActivePopupDepth++;
        s.CurFramePopupCount++;
        s.CurFrameHoveredWindowId = ctx->GetID(strId.c_str());
    }
    else if (wasOpen)
    {
        auto &in = ctx->GetInput();
        in.mousePressed[0] = false;
        in.keyEscape = false;
    }
    return opened;
}

bool ForgeTimeGUIBackend::BeginPopupContextWindow(const TEString &strId, int32_t mouseButton)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    if (IsCurrentWindowInputAllowed() && mouseButton >= 0 && mouseButton < 3 && ctx->GetInput().mousePressed[mouseButton])
        forge::OpenPopup(strId.c_str(), ctx);
    return BeginPopup(strId);
}

bool ForgeTimeGUIBackend::BeginPopupContextItem(const TEString &strId, int32_t mouseButton)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    if (IsCurrentWindowInputAllowed() && ctx->GetLastItem().hovered && mouseButton >= 0 && mouseButton < 3 &&
        ctx->GetInput().mousePressed[mouseButton])
    {
        forge::OpenPopup(strId.c_str(), ctx);
    }
    return BeginPopup(strId);
}

void ForgeTimeGUIBackend::EndPopup()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (s.ActivePopupDepth > 0u)
        s.ActivePopupDepth--;
    forge::EndPopup(ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::CloseCurrentPopup()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (ctx && !s.ComboFrameStack.IsEmpty())
    {
        if (bool *openState = ctx->GetBoolState(s.ComboFrameStack.Back().ComboId, false))
            *openState = false;
    }
    if (!s.SizedPopupFrameStack.IsEmpty())
    {
        const uint64_t activeId = s.SizedPopupFrameStack.Back().PopupId;
        for (size_t i = 0; i < s.SizedPopups.Num(); ++i)
        {
            if (s.SizedPopups[i].PopupId == activeId)
            {
                s.SizedPopups[i].Open = false;
                break;
            }
        }
    }
    forge::CloseCurrentPopup(ctx);
}

void ForgeTimeGUIBackend::OpenSizedPopup(const TEString &strId, const TEVector2 &pos)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return;
    const uint64_t id = ctx->GetID(strId.c_str());
    for (size_t i = 0; i < s.SizedPopups.Num(); ++i)
    {
        if (s.SizedPopups[i].Name == strId)
        {
            s.SizedPopups[i].PopupId = id;
            s.SizedPopups[i].PosX = pos.x;
            s.SizedPopups[i].PosY = pos.y;
            s.SizedPopups[i].OpenedFrame = ctx->FrameIndex();
            s.SizedPopups[i].Open = true;
            return;
        }
    }
    ForgeUISizedPopupEntry entry;
    entry.PopupId = id;
    entry.Name = strId;
    entry.PosX = pos.x;
    entry.PosY = pos.y;
    entry.OpenedFrame = ctx->FrameIndex();
    entry.Open = true;
    s.SizedPopups.Add(entry);
}

void ForgeTimeGUIBackend::CloseSizedPopup(const TEString &strId)
{
    auto &s = ForgeUIContextAccess::GetState();
    for (size_t i = 0; i < s.SizedPopups.Num(); ++i)
    {
        if (s.SizedPopups[i].Name == strId)
        {
            s.SizedPopups[i].Open = false;
            return;
        }
    }
}

bool ForgeTimeGUIBackend::BeginSizedPopup(const TEString &strId, const TEVector2 &size)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    const uint64_t id = ctx->GetID(strId.c_str());
    ForgeUISizedPopupEntry *entry = nullptr;
    for (size_t i = 0; i < s.SizedPopups.Num(); ++i)
    {
        if (s.SizedPopups[i].Name == strId && s.SizedPopups[i].Open)
        {
            entry = &s.SizedPopups[i];
            break;
        }
    }
    if (!entry)
        return false;

    auto &input = ctx->GetInput();
    if (input.keyEscape)
    {
        entry->Open = false;
        input.keyEscape = false;
        return false;
    }

    const float vpW = ctx->RootWidth();
    const float vpH = ctx->RootHeight();
    const float w = Max(160.0f, (vpW > 40.0f) ? Min(size.x, vpW - 16.0f) : size.x);
    const float h = Max(120.0f, (vpH > 40.0f) ? Min(size.y, vpH - 16.0f) : size.y);
    float px = entry->PosX;
    float py = entry->PosY;
    if (vpW > 0.0f && px + w > vpW - 6.0f)
        px = Max(6.0f, vpW - w - 6.0f);
    if (vpH > 0.0f && py + h > vpH - 6.0f)
        py = Max(6.0f, vpH - h - 6.0f);
    if (px < 6.0f)
        px = 6.0f;
    if (py < 6.0f)
        py = 6.0f;

    const forge::ForgeRect bounds(px, py, w, h);
    if (input.mousePressed[0] && ctx->FrameIndex() > entry->OpenedFrame && !bounds.Contains(input.mousePos))
    {
        entry->Open = false;
        input.mousePressed[0] = false;
        return false;
    }

    const bool openingThisFrame = (ctx->FrameIndex() == entry->OpenedFrame);
    ctx->BeginOverlayDraw();
    ctx->SubmitHoveredWindow(id, bounds);
    ctx->BeginInputWindow(id, openingThisFrame);

    const forge::ForgeTheme &theme = ctx->GetTheme();
    forge::ForgeDrawList &dl = ctx->GetDrawList();
    const forge::ForgeVec2 pMin(px, py);
    const forge::ForgeVec2 pMax(px + w, py + h);
    const uint32_t bgTop = forge::ForgeColor(theme.panelBg.r, theme.panelBg.g, theme.panelBg.b, 0.99f).ToRGBA8();
    const uint32_t bgBot =
        forge::ForgeColor(theme.background.r, theme.background.g, theme.background.b, 0.995f).ToRGBA8();
    const uint32_t borderTop = forge::ForgeColor(theme.border.r, theme.border.g, theme.border.b, 0.95f).ToRGBA8();
    const uint32_t borderBot = forge::ForgeColor(theme.border.r, theme.border.g, theme.border.b, 0.50f).ToRGBA8();
    const uint32_t shadow = forge::ForgeColor(0.0f, 0.0f, 0.0f, 0.72f).ToRGBA8();

    dl.AddShadow(pMin + forge::ForgeVec2(0.0f, 6.0f), pMax + forge::ForgeVec2(0.0f, 6.0f), 8.0f, 18.0f, shadow);
    dl.AddRoundedRectWithBorderGradient(pMin, pMax, 8.0f, bgTop, bgBot, 1.0f, borderTop, borderBot);
    dl.PushClipRect(forge::ForgeVec4(px, py, px + w, py + h));

    forge::PushContainerLayout(px + 8.0f, py + 8.0f, w - 16.0f, 6.0f, false);
    s.ActivePopupDepth++;
    s.CurFramePopupCount++;
    s.CurFrameHoveredWindowId = id;
    s.SizedPopupFrameStack.Add({id, w - 16.0f, h - 16.0f});
    return true;
}

void ForgeTimeGUIBackend::EndSizedPopup()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || s.SizedPopupFrameStack.IsEmpty())
        return;

    s.SizedPopupFrameStack.PopBack();
    if (s.ActivePopupDepth > 0u)
        s.ActivePopupDepth--;
    forge::PopContainerLayout();
    ctx->GetDrawList().PopClipRect();
    ctx->EndInputWindow();
    ctx->EndOverlayDraw();
}

bool ForgeTimeGUIBackend::BeginTooltip()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    const bool ok = forge::BeginTooltip(ctx);
    if (ok)
    {
        const forge::ForgeVec2 cur = forge::GetLayoutCursor();
        const float w = 236.0f;
        float tipX = cur.x - 8.0f;
        if (tipX + w > ctx->RootWidth() - 4.0f)
            tipX = ctx->RootWidth() - w - 4.0f;
        if (tipX < 4.0f)
            tipX = 4.0f;
        const float initH = 44.0f;
        const forge::ForgeTheme &theme = ctx->GetTheme();
        forge::ForgeDrawList &dl = ctx->GetDrawList();
        const uint32_t bgStart = dl.GetVertexCount();
        const forge::ForgeVec2 pMin(tipX, cur.y - 6.0f);
        const forge::ForgeVec2 pMax(pMin.x + w, pMin.y + initH);
        dl.AddShadow(pMin + forge::ForgeVec2(0.0f, 4.0f), pMax + forge::ForgeVec2(0.0f, 4.0f), 6.0f, 12.0f,
                     forge::ForgeColor(0.0f, 0.0f, 0.0f, 0.68f).ToRGBA8());
        const float topR = (theme.panelBg.r * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.r * 1.20f);
        const float topG = (theme.panelBg.g * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.g * 1.20f);
        const float topB = (theme.panelBg.b * 1.20f > 1.0f) ? 1.0f : (theme.panelBg.b * 1.20f);
        const uint32_t fillTop = forge::ForgeColor(topR, topG, topB, 0.98f).ToRGBA8();
        const uint32_t fillBot = forge::ForgeColor(theme.panelBg.r * 0.72f, theme.panelBg.g * 0.72f,
                                                   theme.panelBg.b * 0.72f, 0.98f)
                                     .ToRGBA8();
        dl.AddRoundedRectWithBorderGradient(
            pMin, pMax, theme.widgetRounding, fillTop, fillBot, 1.0f, theme.border.ToRGBA8(),
            forge::ForgeColor(theme.border.r, theme.border.g, theme.border.b, theme.border.a * 0.42f).ToRGBA8());
        const uint32_t bgEnd = dl.GetVertexCount();

        ForgeUITooltipFrame tf;
        tf.BgVertStart = bgStart;
        tf.BgVertEnd = bgEnd;
        tf.PosX = cur.x;
        tf.PosY = cur.y;
        tf.Width = w;
        tf.InitialH = initH;
        s.TooltipFrameStack.Add(tf);
    }
    return ok;
}

void ForgeTimeGUIBackend::EndTooltip()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (ctx && !s.TooltipFrameStack.IsEmpty())
    {
        const ForgeUITooltipFrame tf = s.TooltipFrameStack.Back();
        s.TooltipFrameStack.PopBack();
        const float usedH = forge::GetLayoutCursor().y - tf.PosY;
        const float desiredH = usedH > 16.0f ? (usedH + 12.0f) : 28.0f;
        const float deltaH = desiredH - tf.InitialH;
        if (tf.BgVertEnd > tf.BgVertStart)
            ctx->GetDrawList().PatchRoundedBoxHeight(tf.BgVertStart, tf.BgVertEnd, deltaH);
    }
    forge::EndTooltip(ctx);
}

void ForgeTimeGUIBackend::SetTooltip(const TEString &text)
{
    if (!text.IsEmpty())
        forge::SetTooltip(text.c_str(), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::BeginModalDialog(const TEString &title, bool *isOpen, UIDimension width, UIDimension height)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    ForgeScopedHiddenID idScope(title);
    const TEString visible = ForgeStripHiddenID(title);
    const forge::ForgeID modalId = ctx->GetID(visible.c_str());

    bool *effectiveOpen = isOpen;
    if (!effectiveOpen)
    {
        s.ModalFallbackOpen[modalId] = true;
        effectiveOpen = s.ModalFallbackOpen.Find(modalId);
    }
    if (!effectiveOpen || !(*effectiveOpen))
        return false;

    const float vpW = (ctx->RootWidth() > 0.0f) ? ctx->RootWidth() : 1280.0f;
    const float vpH = (ctx->RootHeight() > 0.0f) ? ctx->RootHeight() : 720.0f;
    const float maxW = (vpW > 224.0f) ? (vpW - 24.0f) : 200.0f;
    const float maxH = (vpH > 164.0f) ? (vpH - 24.0f) : 140.0f;
    float mw = (width.Kind == UIDimensionKind::Px && width.Value > 0.0f) ? width.Value : 360.0f;
    float mh = (height.Kind == UIDimensionKind::Px && height.Value > 0.0f) ? height.Value : 200.0f;
    if (mw > maxW)
        mw = maxW;
    if (mh > maxH)
        mh = maxH;
    const float mx = ((vpW - mw) * 0.5f > 8.0f) ? ((vpW - mw) * 0.5f) : 8.0f;
    const float my = ((vpH - mh) * 0.5f > 8.0f) ? ((vpH - mh) * 0.5f) : 8.0f;

    ctx->BeginOverlayDraw();
    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(0.0f, 0.0f, vpW, vpH));

    const bool opened = forge::ModalDialog(visible.c_str(), effectiveOpen, forge::ForgeDimension::Px(mw),
                                           forge::ForgeDimension::Px(mh), ctx);
    if (!opened)
    {
        // Dismissed by Escape or outside click — consume input so nothing underneath reacts
        auto &in = ctx->GetInput();
        in.mousePressed[0] = false;
        in.keyEscape = false;
        ctx->GetDrawList().PopClipRect();
        ctx->EndOverlayDraw();
        return false;
    }

    s.ActiveModalDepth++;
    s.CurFrameModalCount++;
    s.CurFrameHoveredWindowId = modalId;
    s.FocusedWindowId = modalId;
    s.HoveredWindowIdsThisFrame.Add(modalId);
    s.CurFrameModalRect = UIRect{mx, my, mw, mh};
    s.CurFrameActiveWindowRect = s.CurFrameModalRect;

    ForgeUIWindowFrame frame;
    frame.WindowId = modalId;
    frame.WindowRect = UIRect{0.0f, 0.0f, vpW, vpH};
    frame.UsedModal = true;
    frame.ContentBottomY = my + mh - 14.0f;
    s.WindowFrameStack.Add(frame);
    s.ClipBottomStack.Add(frame.ContentBottomY);
    s.ViewportHeightStack.Add(mh > 56.0f ? (mh - 48.0f) : mh);
    return true;
}

void ForgeTimeGUIBackend::EndModalDialog()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!s.ClipBottomStack.IsEmpty())
        s.ClipBottomStack.PopBack();
    if (!s.ViewportHeightStack.IsEmpty())
        s.ViewportHeightStack.PopBack();
    if (!s.WindowFrameStack.IsEmpty() && s.WindowFrameStack.Back().UsedModal)
        s.WindowFrameStack.PopBack();
    if (s.ActiveModalDepth > 0u)
        s.ActiveModalDepth--;
    forge::EndModalDialog(ctx);
    if (ctx)
    {
        ctx->GetDrawList().PopClipRect();
        ctx->EndOverlayDraw();
    }
}

// -----------------------------------------------------------------------------
// Native Trees & Tables (Draggable Columns + Zebra Stripes)
// -----------------------------------------------------------------------------
void ForgeTimeGUIBackend::SetNextItemOpen(bool isOpen)
{
    forge::SetNextItemOpen(isOpen, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::TreeNodeEx(const TEString &label, bool defaultOpen, bool isLeaf)
{
    ForgeScopedHiddenID idScope(label);
    const TEString visible = ForgeStripHiddenID(label);
    return forge::TreeNodeEx(visible.c_str(), defaultOpen, isLeaf, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::TreeNode(const TEString &label, bool defaultOpen, bool selected, bool leaf)
{
    (void)selected;
    return TreeNodeEx(label, defaultOpen, leaf);
}

void ForgeTimeGUIBackend::TreePop() { forge::TreePop(ForgeUIContextAccess::GetContext()); }

static void PopActiveTableCell(ForgeUIRuntimeState &s)
{
    if (!s.TableStack.IsEmpty() && s.TableStack.Back().CellContainerPushed)
    {
        forge::PopContainerLayout();
        s.TableStack.Back().CellContainerPushed = false;
    }
}

bool ForgeTimeGUIBackend::BeginTable(const TEString &id, int32_t columnCount, float outerWidth)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx || columnCount <= 0)
        return false;

    const float resolvedOuterW = (outerWidth > 0.0f) ? outerWidth : forge::GetContentWidth(ctx);
    if (!forge::BeginTable(id.c_str(), columnCount, resolvedOuterW, ctx))
        return false;

    ForgeUITableFrame frame;
    frame.OuterWidth = resolvedOuterW;
    frame.ColumnCount = columnCount;
    const float defaultColW = resolvedOuterW / static_cast<float>(columnCount);
    frame.ColWidths.Resize(static_cast<size_t>(columnCount), defaultColW);
    ForgeUIContextAccess::GetState().TableStack.Add(frame);
    return true;
}

void ForgeTimeGUIBackend::TableSetupColumn(const TEString &label, float initWidthOrWeight)
{
    auto &s = ForgeUIContextAccess::GetState();
    float resolvedW = initWidthOrWeight;
    if (!s.TableStack.IsEmpty())
    {
        ForgeUITableFrame &frame = s.TableStack.Back();
        if (frame.SetupCount < frame.ColumnCount)
        {
            const int32_t idx = frame.SetupCount++;
            if (initWidthOrWeight > 0.0f && initWidthOrWeight <= 1.0f && frame.OuterWidth > 1.0f)
                resolvedW = initWidthOrWeight * frame.OuterWidth;
            if (resolvedW > 0.0f)
                frame.ColWidths[static_cast<size_t>(idx)] = resolvedW;
        }
    }
    forge::TableSetupColumn(label.c_str(), resolvedW, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::TableHeadersRow()
{
    auto &s = ForgeUIContextAccess::GetState();
    PopActiveTableCell(s);
    forge::TableHeadersRow(ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::TableNextRow(float minRowHeight)
{
    auto &s = ForgeUIContextAccess::GetState();
    PopActiveTableCell(s);
    if (!s.TableStack.IsEmpty())
        s.TableStack.Back().CurCol = -1;
    forge::TableNextRow(minRowHeight, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::TableNextColumn()
{
    auto &s = ForgeUIContextAccess::GetState();
    PopActiveTableCell(s);
    const bool visible = forge::TableNextColumn(ForgeUIContextAccess::GetContext());
    if (!s.TableStack.IsEmpty())
    {
        ForgeUITableFrame &frame = s.TableStack.Back();
        frame.CurCol++;
        if (frame.CurCol >= frame.ColumnCount)
            frame.CurCol = 0;
        const float colW = (frame.CurCol >= 0 && static_cast<size_t>(frame.CurCol) < frame.ColWidths.Num())
                               ? frame.ColWidths[static_cast<size_t>(frame.CurCol)]
                               : 80.0f;
        const float cellW = (colW - 6.0f > 16.0f) ? (colW - 6.0f) : 16.0f;
        const forge::ForgeVec2 cur = forge::GetLayoutCursor();
        forge::PushContainerLayout(cur.x, cur.y, cellW, 4.0f, false);
        frame.CellContainerPushed = true;
    }
    return visible;
}

void ForgeTimeGUIBackend::EndTable()
{
    auto &s = ForgeUIContextAccess::GetState();
    PopActiveTableCell(s);
    if (!s.TableStack.IsEmpty())
        s.TableStack.PopBack();
    forge::EndTable(ForgeUIContextAccess::GetContext());
}
