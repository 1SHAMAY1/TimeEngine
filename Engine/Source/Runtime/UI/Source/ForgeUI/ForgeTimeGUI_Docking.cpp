#include "PreRequisites.h"
#include "ForgeUIContextAccess.hpp"
#include "ForgeUIBackendAPI.hpp"

// -----------------------------------------------------------------------------
// Native Windows (Auto-Scroll, Collapse, 8-Way Resize, Dock Compass & Unified Tab Bar)
// -----------------------------------------------------------------------------
static bool BeginWindowInternal(const TEString &title, float *posX, float *posY, float *width, float *height,
                                bool *open, UIWindowFlags flags, bool passthroughBackground)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    const TEString dockKey = ForgeExtractDockKey(title);
    uint32_t dockNode = forge::GetWindowDockNode(dockKey.c_str(), ctx);
    const forge::ForgeID winId = ctx->GetID(dockKey.c_str());

    // Prune closed windows cleanly from dock nodes so they never linger as ghost tabs
    if (open && !(*open))
    {
        if (dockNode != 0)
        {
            const uint32_t rootId = forge::GetActiveDockSpaceId();
            ForgeTimeGUIBackend::UndockWindow(dockKey);
            if (rootId != 0)
                forge::CollapseEmptyDockNodes(rootId, ctx);
        }
        return false;
    }

    // Unified native ForgeUI v0.1.2 dock tab bar for ALL docked nodes (1 tab or N tabs)
    float tabBarOffset = 0.0f;
    if (dockNode != 0 && forge::GetDockNodeWindowCount(dockNode) >= 1)
    {
        const forge::ForgeTheme &curTheme = ctx->GetTheme();
        tabBarOffset = (curTheme.dockTabBarHeight >= 22.0f) ? curTheme.dockTabBarHeight : 26.0f;

        const uint64_t frameIdx = ctx->FrameIndex();
        if (s.DockNodeTabBarFrame[dockNode] != frameIdx)
        {
            s.DockNodeTabBarFrame[dockNode] = frameIdx;
            int32_t &activeTab = s.DockNodeActiveTab[dockNode];
            TEString undocked;
            TEString closed;
            ForgeTimeGUIBackend::DrawDockNodeTabBar(dockNode, &activeTab, &undocked, &closed);
            s.DockNodeClosedTitle[dockNode] = closed;
        }

        if (open && !s.DockNodeClosedTitle[dockNode].IsEmpty() && s.DockNodeClosedTitle[dockNode] == dockKey)
        {
            *open = false;
            return false;
        }

        // Re-check dock membership in case DrawDockNodeTabBar just tore this tab off
        dockNode = forge::GetWindowDockNode(dockKey.c_str(), ctx);
        if (dockNode == 0)
        {
            tabBarOffset = 0.0f;
        }
        else
        {
            const char *liveNames[FORGE_MAX_DOCK_WINDOWS] = {};
            const size_t liveCount = forge::GetDockNodeWindows(dockNode, liveNames, FORGE_MAX_DOCK_WINDOWS);
            int32_t myIdx = -1;
            for (size_t i = 0; i < liveCount; ++i)
            {
                if (dockKey == liveNames[i])
                {
                    myIdx = static_cast<int32_t>(i);
                    break;
                }
            }

            int32_t &activeIdx = s.DockNodeActiveTab[dockNode];
            if (liveCount > 0 && (activeIdx < 0 || activeIdx >= static_cast<int32_t>(liveCount)))
                activeIdx = 0;
            if (myIdx >= 0 && myIdx != activeIdx)
                return false;
        }
    }

    if (dockNode != 0 && ctx->GetInput().activeId != winId)
    {
        const forge::ForgeRect r = forge::GetDockNodeRect(dockNode, ctx);
        if (r.w > 40.0f && r.h > 40.0f)
        {
            if (posX)
                *posX = r.x;
            if (posY)
                *posY = r.y + tabBarOffset;
            if (width)
                *width = r.w;
            if (height)
                *height = (r.h - tabBarOffset > 60.0f) ? (r.h - tabBarOffset) : 60.0f;
        }
    }

    forge::ForgeTheme winTheme = ctx->GetTheme();
    if (dockNode != 0)
    {
        winTheme.windowPaddingX = 10.0f;
        winTheme.windowPaddingY = 8.0f;
        winTheme.windowRounding = 2.0f;
    }
    // Keep window bodies opaque so underlying docked panels never bleed through
    winTheme.panelBg.a = (dockNode != 0) ? 0.99f : 0.99f;
    winTheme.panelHeader.a = (dockNode != 0) ? 0.98f : 0.99f;

    forge::ForgePanelStyle style = forge::ForgePanelStyle::FromTheme(winTheme);
    if (dockNode != 0)
    {
        // Flush docked panes cast no drop shadow onto neighboring docked headers/tabs
        style.shadowBlur = 0.0f;
        style.shadowColor.a = 0.0f;
    }

    forge::PushTheme(winTheme, ctx);
    const bool pushedDockTheme = true;

    forge::ForgeWindowFlags fFlags = ForgeToWindowFlags(flags) | forge::GetDockWindowFlags(dockKey.c_str());
    if (s.PinnedMainViewportWindows.Contains(dockKey))
    {
        fFlags |=
            forge::ForgeWindowFlags::NoClose | forge::ForgeWindowFlags::NoCollapse | forge::ForgeWindowFlags::NoResize;
    }
    if (dockNode != 0)
    {
        fFlags |= forge::ForgeWindowFlags::NoTitleBar | forge::ForgeWindowFlags::NoCollapse |
                  forge::ForgeWindowFlags::NoResize;
    }
    else if (!forge::HasWindowFlag(fFlags, forge::ForgeWindowFlags::NoTitleBar) && s.FloatingWindowMinY > 0.0f &&
             posY && *posY < s.FloatingWindowMinY)
    {
        const float maxH = (ctx->RootHeight() > s.FloatingWindowMinY + 80.0f)
                               ? (ctx->RootHeight() - s.FloatingWindowMinY - 8.0f)
                               : 80.0f;
        *posY = s.FloatingWindowMinY;
        if (height && *height > maxH)
            *height = maxH;
    }

    const bool opened = forge::BeginWindow(dockKey.c_str(), posX, posY, width, height, open, style, ctx, fFlags);
    if (opened)
    {
        const UIRect winRect{posX ? *posX : 0.0f, posY ? *posY : 0.0f, width ? *width : 0.0f, height ? *height : 0.0f};
        if (dockNode == 0 && posX && posY && width && height)
            forge::RegisterWindowRect(dockKey.c_str(), ForgeToRect(winRect), ctx);

        if (passthroughBackground)
            s.CurPassthroughWindowIds.Add(winId);
        else if (winRect.W > 0.0f && winRect.H > 0.0f)
        {
            if (winId == s.FocusedWindowId || dockNode == 0u || s.CurFrameActiveWindowRect.W <= 0.0f)
                s.CurFrameActiveWindowRect = winRect;
        }
        const TEVector2 mp = ForgeFromVec2(ctx->GetInput().mousePos);
        if (winRect.Contains(mp))
            s.CurFrameHoveredWindowId = winId;

        const bool modalBlocking = (s.ActiveModalDepth == 0u && s.LastCompletedModalCount > 0u);
        const bool inputAllowed = !modalBlocking && ctx->IsInputAllowedForCurrentWindow();
        if (inputAllowed && winRect.Contains(mp))
        {
            s.HoveredWindowIdsThisFrame.Add(winId);
            const auto &in = ctx->GetInput();
            if (in.mousePressed[0] || in.mousePressed[1] || in.mousePressed[2])
            {
                s.FocusedWindowId = winId;
                s.CustomKeyboardFocusWidgetId = 0u;
            }
        }

        ForgeUIWindowFrame frame;
        frame.WindowId = winId;
        frame.WindowRect = winRect;
        frame.UsedNativeWindow = true;
        frame.PushedDockTheme = pushedDockTheme;
        frame.PassthroughBackground = passthroughBackground;
        const float bottomMargin = (dockNode != 0) ? 10.0f : 18.0f;
        const float headerH = (dockNode != 0 || forge::HasWindowFlag(fFlags, forge::ForgeWindowFlags::NoTitleBar))
                                  ? 0.0f
                                  : winTheme.windowHeaderHeight;
        frame.ContentBottomY = (posY && height) ? (*posY + *height - bottomMargin) : ctx->RootHeight();
        const float bodyViewportH = (height && *height > (headerH + bottomMargin + 16.0f))
                                        ? (*height - headerH - bottomMargin)
                                        : ctx->RootHeight();
        s.WindowFrameStack.Add(frame);
        s.ClipBottomStack.Add(frame.ContentBottomY);
        s.ViewportHeightStack.Add(bodyViewportH);
    }
    else if (pushedDockTheme)
    {
        forge::PopTheme(ctx);
        if (open && !(*open) && dockNode != 0)
        {
            const uint32_t rootId = forge::GetActiveDockSpaceId();
            ForgeTimeGUIBackend::UndockWindow(dockKey);
            if (rootId != 0)
                forge::CollapseEmptyDockNodes(rootId, ctx);
        }
    }
    return opened;
}

bool ForgeTimeGUIBackend::BeginWindow(const TEString &title, float *posX, float *posY, float *width, float *height,
                                      bool *open, UIWindowFlags flags)
{
    return BeginWindowInternal(title, posX, posY, width, height, open, flags, false);
}

bool ForgeTimeGUIBackend::BeginWindow(const TEString &title, const WindowConfig &cfg)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    if (cfg.Open && !(*cfg.Open))
        return false;

    const TEString dockKey = ForgeExtractDockKey(title);
    const uint32_t dockNode = forge::GetWindowDockNode(dockKey.c_str(), ctx);

    // Borderless full-rect container (used for root DockSpace host & borderless viewport hosts)
    if (cfg.NoTitleBar)
    {
        UIRect rect{0.0f, 0.0f, ctx->RootWidth(), ctx->RootHeight()};
        if (dockNode != 0)
        {
            const forge::ForgeRect r = forge::GetDockNodeRect(dockNode, ctx);
            if (r.w > 1.0f && r.h > 1.0f)
                rect = ForgeFromRect(r);
        }
        else
        {
            if (cfg.Pos.x >= 0.0f)
                rect.X = cfg.Pos.x;
            if (cfg.Pos.y >= 0.0f)
                rect.Y = cfg.Pos.y;
            if (cfg.Size.x > 0.0f)
                rect.W = cfg.Size.x;
            if (cfg.Size.y > 0.0f)
                rect.H = cfg.Size.y;
        }

        const auto &theme = ctx->GetTheme();
        const forge::ForgeID borderlessId = ctx->GetID(dockKey.c_str());
        ctx->SubmitHoveredWindow(borderlessId, forge::ForgeRect(rect.X, rect.Y, rect.W, rect.H));
        ctx->BeginInputWindow(borderlessId);
        if (cfg.PassthroughBackground)
            s.CurPassthroughWindowIds.Add(borderlessId);
        const TEVector2 mp = ForgeFromVec2(ctx->GetInput().mousePos);
        if (rect.Contains(mp))
            s.CurFrameHoveredWindowId = borderlessId;
        const bool modalBlocking = (s.ActiveModalDepth == 0u && s.LastCompletedModalCount > 0u);
        if (!modalBlocking && ctx->IsInputAllowedForCurrentWindow() && rect.Contains(mp))
            s.HoveredWindowIdsThisFrame.Add(borderlessId);

        ctx->GetDrawList().AddRect(forge::ForgeVec2(rect.X, rect.Y), forge::ForgeVec2(rect.X + rect.W, rect.Y + rect.H),
                                   theme.background.ToRGBA8());
        ctx->GetDrawList().PushClipRect(forge::ForgeVec4(rect.X, rect.Y, rect.X + rect.W, rect.Y + rect.H));
        forge::PushContainerLayout(rect.X, rect.Y, rect.W, 0.0f, false);

        ForgeUIWindowFrame frame;
        frame.WindowId = borderlessId;
        frame.WindowRect = rect;
        frame.UsedBorderlessContainer = true;
        frame.HasClip = true;
        frame.PassthroughBackground = cfg.PassthroughBackground;
        frame.ContentBottomY = rect.Y + rect.H;
        s.WindowFrameStack.Add(frame);
        s.ClipBottomStack.Add(frame.ContentBottomY);
        s.ViewportHeightStack.Add(rect.H);
        return true;
    }

    // Persistent rect state keyed by unified dockKey (never stack-local ephemerals)
    UIRect *rect = s.WindowRects.Find(dockKey);
    if (!rect)
    {
        UIRect initial;
        forge::ForgeRect saved{};
        if (forge::GetSavedWindowRect(dockKey.c_str(), &saved, ctx) && saved.w > 40.0f && saved.h > 40.0f)
        {
            initial = ForgeFromRect(saved);
        }
        else
        {
            const float rootW = ctx->RootWidth() > 0.0f ? ctx->RootWidth() : 1280.0f;
            const float rootH = ctx->RootHeight() > 0.0f ? ctx->RootHeight() : 720.0f;
            initial.W = (cfg.Size.x > 0.0f) ? cfg.Size.x : 480.0f;
            initial.H = (cfg.Size.y > 0.0f) ? cfg.Size.y : 360.0f;
            initial.X = (cfg.Pos.x >= 0.0f) ? cfg.Pos.x : (rootW - initial.W) * 0.5f;
            initial.Y = (cfg.Pos.y >= 0.0f) ? cfg.Pos.y : (rootH - initial.H) * 0.5f;
        }
        s.WindowRects[dockKey] = initial;
        rect = s.WindowRects.Find(dockKey);
    }

    UIWindowFlags flags = cfg.Flags;
    if (!cfg.Collapsible)
        flags |= UIWindowFlags::NoCollapse;
    return BeginWindowInternal(title, &rect->X, &rect->Y, &rect->W, &rect->H, cfg.Open, flags,
                               cfg.PassthroughBackground);
}

void ForgeTimeGUIBackend::EndWindow()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (s.WindowFrameStack.IsEmpty())
        return;

    const ForgeUIWindowFrame frame = s.WindowFrameStack.Back();
    s.WindowFrameStack.PopBack();
    if (!s.ClipBottomStack.IsEmpty())
        s.ClipBottomStack.PopBack();
    if (!s.ViewportHeightStack.IsEmpty())
        s.ViewportHeightStack.PopBack();

    if (frame.UsedNativeWindow)
    {
        forge::EndWindow(ctx);
        if (frame.PushedDockTheme)
            forge::PopTheme(ctx);
    }
    else if (frame.UsedBorderlessContainer)
    {
        forge::PopContainerLayout();
        if (ctx)
        {
            if (frame.HasClip)
                ctx->GetDrawList().PopClipRect();
            ctx->EndInputWindow();
        }
    }
}

bool ForgeTimeGUIBackend::IsWindowCollapsed(const TEString &title)
{
    const TEString key = ForgeExtractDockKey(title);
    return forge::IsWindowCollapsed(key.c_str(), ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::SetWindowCollapsed(const TEString &title, bool collapsed, float expandedH)
{
    const TEString key = ForgeExtractDockKey(title);
    forge::SetWindowCollapsed(key.c_str(), collapsed, expandedH, ForgeUIContextAccess::GetContext());
}

float ForgeTimeGUIBackend::GetWindowExpandedHeight(const TEString &title)
{
    const TEString key = ForgeExtractDockKey(title);
    return forge::GetWindowExpandedHeight(key.c_str(), ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::SetFloatingWindowMinY(float minY)
{
    ForgeUIContextAccess::GetState().FloatingWindowMinY = (minY > 0.0f) ? minY : 0.0f;
}

// -----------------------------------------------------------------------------
// Panels, Retained Panels, ScrollView & Layout
// -----------------------------------------------------------------------------
static float ResolvePanelDim(const UIDimension &dim, float avail)
{
    switch (dim.Kind)
    {
    case UIDimensionKind::Px:
        return dim.Value > 0.0f ? dim.Value : avail;
    case UIDimensionKind::Percent:
        return avail * (dim.Value * 0.01f);
    case UIDimensionKind::Grow:
    case UIDimensionKind::Fit:
    default:
        return avail > 32.0f ? avail : 120.0f;
    }
}

static void DrawThemedPanelBackground(forge::ForgeContext *ctx, const forge::ForgeVec2 &pMin,
                                      const forge::ForgeVec2 &pMax)
{
    const forge::ForgeTheme &theme = ctx->GetTheme();
    forge::ForgeDrawList &dl = ctx->GetDrawList();
    const float topR = (theme.panelBg.r * 1.18f > 1.0f) ? 1.0f : (theme.panelBg.r * 1.18f);
    const float topG = (theme.panelBg.g * 1.18f > 1.0f) ? 1.0f : (theme.panelBg.g * 1.18f);
    const float topB = (theme.panelBg.b * 1.18f > 1.0f) ? 1.0f : (theme.panelBg.b * 1.18f);
    const uint32_t fillTop = forge::ForgeColor(topR, topG, topB, theme.panelBg.a).ToRGBA8();
    const uint32_t fillBot =
        forge::ForgeColor(theme.panelBg.r * 0.70f, theme.panelBg.g * 0.70f, theme.panelBg.b * 0.70f, theme.panelBg.a)
            .ToRGBA8();
    const uint32_t rimTop = theme.border.ToRGBA8();
    const uint32_t rimBot =
        forge::ForgeColor(theme.border.r, theme.border.g, theme.border.b, theme.border.a * 0.42f).ToRGBA8();
    dl.AddRoundedRectWithBorderGradient(pMin, pMax, theme.widgetRounding, fillTop, fillBot, theme.borderWidth, rimTop,
                                        rimBot);
}

static bool ShouldClaimAndRouteVerticalWheel(ForgeUIRuntimeState &s, forge::ForgeContext *ctx, uint64_t scrollKey,
                                             const UIRect &bounds)
{
    const TEVector2 mp = ForgeFromVec2(ctx->GetInput().mousePos);
    const bool hovered = ForgeTimeGUIBackend::IsCurrentWindowInputAllowed() && bounds.Contains(mp);
    const float *prevMaxPtr = s.ScrollViewMaxY.Find(scrollKey);
    const bool canScrollY = (!prevMaxPtr) || (*prevMaxPtr > 0.5f);
    if (hovered && canScrollY)
        s.CurFrameInnermostScrollId = scrollKey;
    return hovered && canScrollY &&
           (s.LastCompletedInnermostScrollId == 0u || s.LastCompletedInnermostScrollId == scrollKey);
}

bool ForgeTimeGUIBackend::BeginPanel(const TEString &title, const PanelConfig &cfg)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    if (cfg.Retained)
    {
        const bool ok = BeginRetainedPanel(title, cfg.Width, cfg.Height, cfg.SignalIds, cfg.SignalCount);
        if (ok)
        {
            ForgeUIPanelFrame pf;
            pf.UsedRetained = true;
            pf.ContentBottomY = !s.ClipBottomStack.IsEmpty() ? s.ClipBottomStack.Back() : ctx->RootHeight();
            s.PanelFrameStack.Add(pf);
            s.ClipBottomStack.Add(pf.ContentBottomY);
            s.ViewportHeightStack.Add(!s.ViewportHeightStack.IsEmpty() ? s.ViewportHeightStack.Back()
                                                                       : ctx->RootHeight());
        }
        return ok;
    }

    // Resolve concrete bounds relative to current layout cursor & container region (never jump to (12, 12)).
    const TEVector2 avail = GetAvailableRegion();
    const float w = ResolvePanelDim(cfg.Width, avail.x > 16.0f ? avail.x : 300.0f);
    const float h = ResolvePanelDim(cfg.Height, avail.y > 16.0f ? avail.y : 240.0f);
    const forge::ForgeVec2 cur = forge::GetLayoutCursor();

    if (cfg.Border)
        DrawThemedPanelBackground(ctx, cur, forge::ForgeVec2(cur.x + w, cur.y + h));

    // Structural non-scrollable layout container (zero scrollbars, zero wheel interception)
    if (!cfg.Scrollable)
    {
        const forge::ForgeVec2 pos = forge::AllocateSlot(w, h, ctx);
        const float pad = cfg.Border ? 6.0f : 0.0f;
        const float innerW = (w - pad * 2.0f > 8.0f) ? (w - pad * 2.0f) : 8.0f;
        const float innerH = (h - pad * 2.0f > 8.0f) ? (h - pad * 2.0f) : 8.0f;
        ctx->GetDrawList().PushClipRect(forge::ForgeVec4(pos.x, pos.y, pos.x + w, pos.y + h));
        forge::PushContainerLayout(pos.x + pad, pos.y + pad, innerW, 4.0f, false);

        ForgeUIPanelFrame pf;
        pf.UsedPlainContainer = true;
        pf.ViewH = innerH;
        pf.ContentBottomY = pos.y + h - pad;
        s.PanelFrameStack.Add(pf);
        s.ClipBottomStack.Add(pf.ContentBottomY);
        s.ViewportHeightStack.Add(innerH);
        return true;
    }

    const uint64_t panelKey = ctx->GetID(title.c_str());
    float *scrollYPtr = s.PanelScrollY.Find(panelKey);
    if (!scrollYPtr)
    {
        s.PanelScrollY[panelKey] = 0.0f;
        scrollYPtr = s.PanelScrollY.Find(panelKey);
    }

    // Optional full 2D scrolling panel (vertical + horizontal)
    if (cfg.HorizontalScroll)
    {
        float *scrollXPtr = s.PanelScrollX.Find(panelKey);
        if (!scrollXPtr)
        {
            s.PanelScrollX[panelKey] = 0.0f;
            scrollXPtr = s.PanelScrollX.Find(panelKey);
        }
        const bool ok =
            BeginScrollView2D(title, UIDimension::Px(w), UIDimension::Px(h), scrollXPtr, scrollYPtr, 0.0f, 0.0f);
        if (ok)
        {
            ForgeUIPanelFrame pf;
            pf.UsedScroll2D = true;
            pf.ScrollKey = panelKey;
            pf.ViewH = h;
            pf.ContentBottomY = cur.y + h - 4.0f;
            s.PanelFrameStack.Add(pf);
        }
        return ok;
    }

    const UIRect panelBounds{cur.x, cur.y, w, h};
    const bool allowWheel = ShouldClaimAndRouteVerticalWheel(s, ctx, panelKey, panelBounds);
    auto &in = ctx->GetInput();
    const float savedWheelY = in.scrollDelta.y;
    if (!allowWheel)
        in.scrollDelta.y = 0.0f;

    const forge::ForgeScrollbarStyle sbStyle = forge::ForgeScrollbarStyle::FromTheme(ctx->GetTheme());
    const bool ok = forge::BeginScrollViewStyled(title.c_str(), forge::ForgeDimension::Px(w),
                                                 forge::ForgeDimension::Px(h), scrollYPtr, sbStyle, ctx);
    if (!allowWheel)
        in.scrollDelta.y = savedWheelY;

    if (ok)
    {
        ForgeUIPanelFrame pf;
        pf.UsedScrollView = true;
        pf.ScrollKey = panelKey;
        pf.ContentStartY = forge::GetLayoutCursor().y;
        pf.ViewH = h;
        pf.ContentBottomY = cur.y + h - 4.0f;
        s.PanelFrameStack.Add(pf);
        s.ClipBottomStack.Add(pf.ContentBottomY);
        s.ViewportHeightStack.Add(h > 8.0f ? (h - 8.0f) : h);
    }
    return ok;
}

bool ForgeTimeGUIBackend::BeginPanel(const TEString &title, UIDimension width, UIDimension height)
{
    PanelConfig cfg;
    cfg.Width = width;
    cfg.Height = height;
    cfg.Border = true;
    return BeginPanel(title, cfg);
}

bool ForgeTimeGUIBackend::BeginPanel(const TEString &title, const TEVector2 &size, bool border)
{
    PanelConfig cfg;
    cfg.Width = (size.x > 0.0f) ? UIDimension::Px(size.x) : UIDimension::Grow();
    cfg.Height = (size.y > 0.0f) ? UIDimension::Px(size.y) : UIDimension::Grow();
    cfg.Border = border;
    return BeginPanel(title, cfg);
}

void ForgeTimeGUIBackend::EndPanel()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (s.PanelFrameStack.IsEmpty())
    {
        forge::EndPanel(ctx);
        return;
    }

    const ForgeUIPanelFrame pf = s.PanelFrameStack.Back();
    s.PanelFrameStack.PopBack();

    if (pf.UsedScroll2D)
    {
        EndScrollView2D();
        return;
    }

    if (!s.ClipBottomStack.IsEmpty())
        s.ClipBottomStack.PopBack();
    if (!s.ViewportHeightStack.IsEmpty())
        s.ViewportHeightStack.PopBack();

    if (pf.UsedPlainContainer)
    {
        forge::PopContainerLayout();
        if (ctx)
            ctx->GetDrawList().PopClipRect();
    }
    else if (pf.UsedScrollView)
    {
        if (ctx && pf.ScrollKey != 0u)
        {
            const float contentH = forge::GetLayoutCursor().y - pf.ContentStartY + 8.0f;
            s.ScrollViewMaxY[pf.ScrollKey] = (contentH > pf.ViewH) ? (contentH - pf.ViewH) : 0.0f;
        }
        forge::EndScrollView(ctx);
    }
    else if (pf.UsedRetained)
    {
        forge::EndRetainedPanel(ctx);
    }
    else
    {
        forge::EndPanel(ctx);
    }
}

bool ForgeTimeGUIBackend::BeginCard(const TEString &id, const CardConfig &cfg)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return false;
    const forge::ForgeTheme &theme = ctx->GetTheme();
    forge::ForgePanelStyle style = forge::ForgePanelStyle::FromTheme(theme);
    style.cornerRadius = cfg.Rounding > 0.0f ? cfg.Rounding : theme.widgetRounding;
    style.borderWidth = cfg.ShowBorder ? theme.borderWidth : 0.0f;
    if (!cfg.Elevated)
    {
        style.shadowBlur = 0.0f;
        style.shadowColor.a = 0.0f;
    }
    return forge::BeginCard(id.c_str(), ForgeToDim(cfg.Width), style, cfg.Padding, ctx);
}

float ForgeTimeGUIBackend::EndCard(float *outHeight)
{
    return forge::EndCard(outHeight, ForgeUIContextAccess::GetContext());
}

static uint32_t FloatToBitsU32(float v) noexcept
{
    uint32_t bits = 0u;
    memcpy(&bits, &v, sizeof(uint32_t));
    return bits;
}

bool ForgeTimeGUIBackend::BeginRetainedPanel(const TEString &title, UIDimension width, UIDimension height,
                                             const UISignalID *signalIds, size_t signalCount)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;

    const TEVector2 avail = GetAvailableRegion();
    const float w = ResolvePanelDim(width, avail.x > 16.0f ? avail.x : 300.0f);
    const float h = ResolvePanelDim(height, avail.y > 16.0f ? avail.y : 240.0f);
    const forge::ForgeVec2 cur = forge::GetLayoutCursor();

    const forge::ForgeID panelId = ctx->GetID(title.c_str());
    uint64_t key = 14695981039346656037ull;
    auto mix = [&](uint64_t v) noexcept
    {
        key ^= v;
        key *= 1099511628211ull;
    };
    mix(panelId);
    mix(ctx->GetThemeVersion());
    if (signalIds && signalCount > 0)
    {
        for (size_t i = 0; i < signalCount; ++i)
            mix(ctx->GetSignals().GetVersion(signalIds[i]));
    }
    mix((static_cast<uint64_t>(FloatToBitsU32(w)) << 32) | FloatToBitsU32(h));
    mix((static_cast<uint64_t>(FloatToBitsU32(ctx->RootWidth())) << 32) | FloatToBitsU32(ctx->RootHeight()));
    if (ctx->GetInput().HasFrameActivity())
        mix(ctx->FrameIndex());

    // Native ForgeUI v0.1.2 cursor-relative cached geometry & clip replay (O(1) on hit)
    if (!ctx->GetDrawCache().BeginRegion(panelId, key, ctx->GetDrawList(), ctx->FrameIndex(), cur))
    {
        forge::AllocateSlot(w, h, ctx);
        return false;
    }

    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(cur.x, cur.y, cur.x + w, cur.y + h));
    forge::PushContainerLayout(cur.x, cur.y, w, ctx->GetTheme().itemSpacing, false);

    ForgeUIRetainedFrame rf;
    rf.StartX = cur.x;
    rf.StartY = cur.y;
    rf.Width = w;
    rf.Height = h;
    s.RetainedFrameStack.Add(rf);
    s.ClipBottomStack.Add(cur.y + h);
    s.ViewportHeightStack.Add(h);
    return true;
}

void ForgeTimeGUIBackend::EndRetainedPanel()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || s.RetainedFrameStack.IsEmpty())
        return;

    const ForgeUIRetainedFrame rf = s.RetainedFrameStack.Back();
    s.RetainedFrameStack.PopBack();
    if (!s.ClipBottomStack.IsEmpty())
        s.ClipBottomStack.PopBack();
    if (!s.ViewportHeightStack.IsEmpty())
        s.ViewportHeightStack.PopBack();

    forge::PopContainerLayout();
    ctx->GetDrawList().PopClipRect();
    ctx->GetDrawCache().EndRegion(ctx->GetDrawList());
    forge::AllocateSlot(rf.Width, rf.Height, ctx);
}

bool ForgeTimeGUIBackend::BeginScrollView(const TEString &id, UIDimension width, UIDimension height, float *scrollY)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || !scrollY)
        return false;

    const TEVector2 avail = GetAvailableRegion();
    const float w = ResolvePanelDim(width, avail.x > 16.0f ? avail.x : 300.0f);
    const float h = ResolvePanelDim(height, avail.y > 16.0f ? avail.y : 240.0f);
    const forge::ForgeVec2 cur = forge::GetLayoutCursor();
    const uint64_t scrollKey = ctx->GetID(id.c_str());

    const UIRect bounds{cur.x, cur.y, w, h};
    const bool allowWheel = ShouldClaimAndRouteVerticalWheel(s, ctx, scrollKey, bounds);
    auto &in = ctx->GetInput();
    const float savedWheelY = in.scrollDelta.y;
    if (!allowWheel)
        in.scrollDelta.y = 0.0f;

    const forge::ForgeScrollbarStyle sbStyle = forge::ForgeScrollbarStyle::FromTheme(ctx->GetTheme());
    const bool ok = forge::BeginScrollViewStyled(id.c_str(), forge::ForgeDimension::Px(w), forge::ForgeDimension::Px(h),
                                                 scrollY, sbStyle, ctx);
    if (!allowWheel)
        in.scrollDelta.y = savedWheelY;

    if (ok)
    {
        ForgeUIScroll1DFrame sf;
        sf.ScrollKey = scrollKey;
        sf.ContentStartY = forge::GetLayoutCursor().y;
        sf.ViewH = h;
        s.Scroll1DFrameStack.Add(sf);
        s.ClipBottomStack.Add(cur.y + h - 4.0f);
        s.ViewportHeightStack.Add(h > 8.0f ? (h - 8.0f) : h);
    }
    return ok;
}

void ForgeTimeGUIBackend::EndScrollView()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!s.Scroll1DFrameStack.IsEmpty())
    {
        const ForgeUIScroll1DFrame sf = s.Scroll1DFrameStack.Back();
        s.Scroll1DFrameStack.PopBack();
        if (ctx && sf.ScrollKey != 0u)
        {
            const float contentH = forge::GetLayoutCursor().y - sf.ContentStartY + 8.0f;
            s.ScrollViewMaxY[sf.ScrollKey] = (contentH > sf.ViewH) ? (contentH - sf.ViewH) : 0.0f;
        }
        if (!s.ClipBottomStack.IsEmpty())
            s.ClipBottomStack.PopBack();
        if (!s.ViewportHeightStack.IsEmpty())
            s.ViewportHeightStack.PopBack();
    }
    forge::EndScrollView(ctx);
}

bool ForgeTimeGUIBackend::BeginScrollView2D(const TEString &id, UIDimension width, UIDimension height, float *scrollX,
                                            float *scrollY, float contentW, float contentH)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || !scrollX || !scrollY)
        return false;

    const TEVector2 avail = GetAvailableRegion();
    const float w = ResolvePanelDim(width, avail.x > 16.0f ? avail.x : 300.0f);
    const float h = ResolvePanelDim(height, avail.y > 16.0f ? avail.y : 240.0f);
    const forge::ForgeVec2 pos = forge::AllocateSlot(w, h, ctx);
    const UIRect bounds{pos.x, pos.y, w, h};
    const uint64_t scrollKey = ctx->GetID(id.c_str());

    const forge::ForgeTheme &theme = ctx->GetTheme();
    const float sbW = (theme.scrollbarWidth > 4.0f) ? theme.scrollbarWidth : 10.0f;

    const float *cachedWPtr = s.ScrollView2DContentW.Find(scrollKey);
    const float *cachedHPtr = s.ScrollView2DContentH.Find(scrollKey);
    const float estW = (contentW > 0.0f) ? contentW : (cachedWPtr ? *cachedWPtr : w);
    const float estH = (contentH > 0.0f) ? contentH : (cachedHPtr ? *cachedHPtr : h);

    bool needV = (estH > h + 1.0f);
    bool needH = (estW > (w - (needV ? sbW + 2.0f : 0.0f)) + 1.0f);
    if (needH && !needV && estH > (h - sbW - 2.0f) + 1.0f)
        needV = true;

    const float viewW = (w - (needV ? (sbW + 2.0f) : 0.0f) > 16.0f) ? (w - (needV ? (sbW + 2.0f) : 0.0f)) : 16.0f;
    const float viewH = (h - (needH ? (sbW + 2.0f) : 0.0f) > 16.0f) ? (h - (needH ? (sbW + 2.0f) : 0.0f)) : 16.0f;

    const float maxScrollX = (estW > viewW) ? (estW - viewW) : 0.0f;
    const float maxScrollY = (estH > viewH) ? (estH - viewH) : 0.0f;

    auto clampScroll = [](float v, float maxV) -> float
    {
        if (v < 0.0f)
            return 0.0f;
        if (v > maxV)
            return maxV;
        return v;
    };

    auto &in = ctx->GetInput();
    const TEVector2 mp = ForgeFromVec2(in.mousePos);
    const bool hovered = IsCurrentWindowInputAllowed() && bounds.Contains(mp);
    const bool hasMeasured = (contentW > 0.0f || contentH > 0.0f || cachedWPtr != nullptr || cachedHPtr != nullptr);
    const bool canScrollAny = (!hasMeasured) || (maxScrollY > 0.5f) || (maxScrollX > 0.5f);
    if (hovered && canScrollAny)
        s.CurFrameInnermostScrollId = scrollKey;

    const bool allowWheel =
        hovered && (s.LastCompletedInnermostScrollId == 0u || s.LastCompletedInnermostScrollId == scrollKey);
    if (allowWheel)
    {
        const float step = (theme.scrollWheelStep > 1.0f) ? theme.scrollWheelStep : 36.0f;
        if (in.scrollDelta.x != 0.0f && maxScrollX > 0.5f)
        {
            *scrollX = clampScroll(*scrollX - in.scrollDelta.x * step, maxScrollX);
            in.scrollDelta.x = 0.0f;
        }
        if (in.scrollDelta.y != 0.0f)
        {
            if (in.keyShift && maxScrollX > 0.5f)
            {
                *scrollX = clampScroll(*scrollX - in.scrollDelta.y * step, maxScrollX);
                in.scrollDelta.y = 0.0f;
            }
            else if (maxScrollY > 0.5f)
            {
                *scrollY = clampScroll(*scrollY - in.scrollDelta.y * step, maxScrollY);
                in.scrollDelta.y = 0.0f;
            }
        }
    }

    *scrollX = clampScroll(*scrollX, maxScrollX);
    *scrollY = clampScroll(*scrollY, maxScrollY);

    ctx->GetDrawList().PushClipRect(forge::ForgeVec4(bounds.X, bounds.Y, bounds.X + viewW, bounds.Y + viewH));

    const float startX = bounds.X + 4.0f - *scrollX;
    const float startY = bounds.Y + 4.0f - *scrollY;
    const float innerContentW = (estW > viewW ? estW : viewW) - 8.0f;
    forge::PushContainerLayout(startX, startY, innerContentW > 16.0f ? innerContentW : 16.0f, 4.0f, false);

    ForgeUIScroll2DFrame sf;
    sf.ScrollKey = scrollKey;
    sf.Bounds = bounds;
    sf.ViewW = viewW;
    sf.ViewH = viewH;
    sf.ContentStartX = startX;
    sf.ContentStartY = startY;
    sf.ExplicitContentW = contentW;
    sf.ExplicitContentH = contentH;
    sf.ScrollX = scrollX;
    sf.ScrollY = scrollY;
    s.Scroll2DFrameStack.Add(sf);
    s.ClipBottomStack.Add(bounds.Y + viewH - 4.0f);
    s.ViewportHeightStack.Add(viewH > 8.0f ? (viewH - 8.0f) : viewH);
    return true;
}

void ForgeTimeGUIBackend::EndScrollView2D()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || s.Scroll2DFrameStack.IsEmpty())
        return;

    const ForgeUIScroll2DFrame sf = s.Scroll2DFrameStack.Back();
    s.Scroll2DFrameStack.PopBack();

    const float measuredH = forge::GetLayoutCursor().y - sf.ContentStartY + 8.0f;
    const float finalContentH = (sf.ExplicitContentH > 0.0f) ? sf.ExplicitContentH : measuredH;
    const float finalContentW = (sf.ExplicitContentW > 0.0f) ? sf.ExplicitContentW : sf.ViewW;

    forge::PopContainerLayout();
    ctx->GetDrawList().PopClipRect();
    if (!s.ClipBottomStack.IsEmpty())
        s.ClipBottomStack.PopBack();
    if (!s.ViewportHeightStack.IsEmpty())
        s.ViewportHeightStack.PopBack();

    s.ScrollView2DContentW[sf.ScrollKey] = finalContentW;
    s.ScrollView2DContentH[sf.ScrollKey] = finalContentH;

    const float maxScrollX = (finalContentW > sf.ViewW) ? (finalContentW - sf.ViewW) : 0.0f;
    const float maxScrollY = (finalContentH > sf.ViewH) ? (finalContentH - sf.ViewH) : 0.0f;
    s.ScrollViewMaxY[sf.ScrollKey] = maxScrollY;

    auto clampScroll = [](float v, float maxV) -> float
    {
        if (v < 0.0f)
            return 0.0f;
        if (v > maxV)
            return maxV;
        return v;
    };
    if (sf.ScrollX)
        *sf.ScrollX = clampScroll(*sf.ScrollX, maxScrollX);
    if (sf.ScrollY)
        *sf.ScrollY = clampScroll(*sf.ScrollY, maxScrollY);

    const forge::ForgeTheme &theme = ctx->GetTheme();
    const forge::ForgeScrollbarStyle sbStyle = forge::ForgeScrollbarStyle::FromTheme(theme);
    const float sbW = (sbStyle.width > 4.0f) ? sbStyle.width : 10.0f;
    const float minThumb = (sbStyle.minThumbSize > 16.0f) ? sbStyle.minThumbSize : 24.0f;
    auto &in = ctx->GetInput();
    auto &dl = ctx->GetDrawList();
    const bool allowInput = IsCurrentWindowInputAllowed();

    const bool showV = (maxScrollY > 0.5f) && (sf.ViewH > 12.0f);
    const bool showH = (maxScrollX > 0.5f) && (sf.ViewW > 12.0f);

    if (showV && sf.ScrollY)
    {
        const float sbX = sf.Bounds.X + sf.Bounds.W - sbW;
        const forge::ForgeRect trackRect(sbX, sf.Bounds.Y, sbW, sf.ViewH);
        const float ratio = (finalContentH > 0.0f) ? (sf.ViewH / finalContentH) : 1.0f;
        const float rawThumbH = sf.ViewH * (ratio < 1.0f ? ratio : 1.0f);
        const float thumbH = (rawThumbH < minThumb) ? (minThumb < sf.ViewH ? minThumb : sf.ViewH) : rawThumbH;
        const float travel = (sf.ViewH - thumbH > 1.0f) ? (sf.ViewH - thumbH) : 1.0f;
        const float frac = (maxScrollY > 0.0f) ? (*sf.ScrollY / maxScrollY) : 0.0f;
        const float thumbY = sf.Bounds.Y + frac * (sf.ViewH - thumbH);
        const forge::ForgeRect thumbRect(sbX, thumbY, sbW, thumbH);

        const forge::ForgeID sbVId = sf.ScrollKey ^ 0x5C8011BA2ULL;
        const bool thumbHover = (in.activeId == sbVId || allowInput) && thumbRect.Contains(in.mousePos);
        const bool trackHover = allowInput && trackRect.Contains(in.mousePos);
        if (allowInput && in.mousePressed[0] && trackHover)
        {
            if (!thumbHover)
            {
                const float clickFrac = (in.mousePos.y - sf.Bounds.Y - thumbH * 0.5f) / travel;
                *sf.ScrollY = clampScroll(clickFrac * maxScrollY, maxScrollY);
            }
            in.activeId = sbVId;
        }
        if (in.activeId == sbVId)
        {
            if (in.mouseDown[0])
                *sf.ScrollY = clampScroll(*sf.ScrollY + (in.mouseDelta.y / travel) * maxScrollY, maxScrollY);
            else
                in.activeId = forge::FORGE_INVALID_ID;
        }

        const bool isActive = (in.activeId == sbVId);
        dl.AddRoundedRect(trackRect.Position(), trackRect.Position() + trackRect.Size(), sbStyle.rounding,
                          sbStyle.trackColor.ToRGBA8());
        const forge::ForgeColor thumbCol =
            isActive ? sbStyle.thumbActiveColor : (thumbHover ? sbStyle.thumbHoverColor : sbStyle.thumbColor);
        dl.AddRoundedRect(thumbRect.Position(), thumbRect.Position() + thumbRect.Size(), sbStyle.rounding,
                          thumbCol.ToRGBA8());
    }

    if (showH && sf.ScrollX)
    {
        const float sbY = sf.Bounds.Y + sf.Bounds.H - sbW;
        const forge::ForgeRect trackRect(sf.Bounds.X, sbY, sf.ViewW, sbW);
        const float ratio = (finalContentW > 0.0f) ? (sf.ViewW / finalContentW) : 1.0f;
        const float rawThumbW = sf.ViewW * (ratio < 1.0f ? ratio : 1.0f);
        const float thumbW = (rawThumbW < minThumb) ? (minThumb < sf.ViewW ? minThumb : sf.ViewW) : rawThumbW;
        const float travel = (sf.ViewW - thumbW > 1.0f) ? (sf.ViewW - thumbW) : 1.0f;
        const float frac = (maxScrollX > 0.0f) ? (*sf.ScrollX / maxScrollX) : 0.0f;
        const float thumbX = sf.Bounds.X + frac * (sf.ViewW - thumbW);
        const forge::ForgeRect thumbRect(thumbX, sbY, thumbW, sbW);

        const forge::ForgeID sbHId = sf.ScrollKey ^ 0x5C8011BA3ULL;
        const bool thumbHover = (in.activeId == sbHId || allowInput) && thumbRect.Contains(in.mousePos);
        const bool trackHover = allowInput && trackRect.Contains(in.mousePos);
        if (allowInput && in.mousePressed[0] && trackHover)
        {
            if (!thumbHover)
            {
                const float clickFrac = (in.mousePos.x - sf.Bounds.X - thumbW * 0.5f) / travel;
                *sf.ScrollX = clampScroll(clickFrac * maxScrollX, maxScrollX);
            }
            in.activeId = sbHId;
        }
        if (in.activeId == sbHId)
        {
            if (in.mouseDown[0])
                *sf.ScrollX = clampScroll(*sf.ScrollX + (in.mouseDelta.x / travel) * maxScrollX, maxScrollX);
            else
                in.activeId = forge::FORGE_INVALID_ID;
        }

        const bool isActive = (in.activeId == sbHId);
        dl.AddRoundedRect(trackRect.Position(), trackRect.Position() + trackRect.Size(), sbStyle.rounding,
                          sbStyle.trackColor.ToRGBA8());
        const forge::ForgeColor thumbCol =
            isActive ? sbStyle.thumbActiveColor : (thumbHover ? sbStyle.thumbHoverColor : sbStyle.thumbColor);
        dl.AddRoundedRect(thumbRect.Position(), thumbRect.Position() + thumbRect.Size(), sbStyle.rounding,
                          thumbCol.ToRGBA8());
    }

    if (showV && showH)
    {
        const forge::ForgeVec2 cMin(sf.Bounds.X + sf.Bounds.W - sbW, sf.Bounds.Y + sf.Bounds.H - sbW);
        dl.AddRect(cMin, cMin + forge::ForgeVec2(sbW, sbW), sbStyle.trackColor.ToRGBA8());
    }
}

void ForgeTimeGUIBackend::BeginRow(float gap, float height, UIAlign align, UIRowFlags flags)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    ForgeUIRowFrame rf;
    rf.Gap = gap;
    if (ctx)
    {
        const float rem = forge::GetRemainingRowWidth(ctx);
        const float cw = forge::GetContentWidth(ctx);
        if (rem > 0.0f && rem < cw - 0.5f)
        {
            const forge::ForgeVec2 cur = forge::GetLayoutCursor();
            rf.StartX = cur.x;
            rf.StartY = cur.y;
            rf.Width = rem;
            rf.ScopedToRemaining = true;
            forge::PushContainerLayout(cur.x, cur.y, rem, gap, false);
        }
    }
    s.RowFrameStack.Add(rf);
    forge::BeginRow(height, gap, ForgeToAlign(align), ctx, ForgeToRowFlags(flags));
}

void ForgeTimeGUIBackend::EndRow()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    forge::EndRow(ctx);
    if (!s.RowFrameStack.IsEmpty())
    {
        const ForgeUIRowFrame rf = s.RowFrameStack.Back();
        s.RowFrameStack.PopBack();
        if (rf.ScopedToRemaining && ctx)
        {
            const float endY = forge::GetLayoutCursor().y;
            const float rawH = endY - rf.StartY - rf.Gap;
            const float usedH = (rawH > 1.0f) ? rawH : 24.0f;
            forge::PopContainerLayout();
            forge::AllocateSlot(rf.Width, usedH, ctx);
        }
    }
}

float ForgeTimeGUIBackend::GetRemainingRowWidth()
{
    return forge::GetRemainingRowWidth(ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::BeginOverlay(const TEVector2 &pos, float width, float gap, bool isRow)
{
    forge::PushContainerLayout(pos.x, pos.y, width, gap, isRow);
}

void ForgeTimeGUIBackend::EndOverlay() { forge::PopContainerLayout(); }

void ForgeTimeGUIBackend::BeginChromeRegion(const TEString &id, const UIRect &bounds)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return;
    const forge::ForgeID chromeId = ctx->GetID(id.c_str());
    ctx->SubmitHoveredWindow(chromeId, ForgeToRect(bounds));
    ctx->BeginInputWindow(chromeId);
    const TEVector2 mp = ForgeFromVec2(ctx->GetInput().mousePos);
    if (bounds.Contains(mp))
        s.CurFrameHoveredWindowId = chromeId;
    const bool modalBlocking = (s.ActiveModalDepth == 0u && s.LastCompletedModalCount > 0u);
    if (!modalBlocking && ctx->IsInputAllowedForCurrentWindow() && bounds.Contains(mp))
    {
        s.HoveredWindowIdsThisFrame.Add(chromeId);
        const auto &in = ctx->GetInput();
        if (in.mousePressed[0] || in.mousePressed[1] || in.mousePressed[2])
            s.FocusedWindowId = chromeId;
    }

    ForgeUIWindowFrame frame;
    frame.WindowId = chromeId;
    frame.WindowRect = bounds;
    frame.UsedChromeRegion = true;
    frame.ContentBottomY = bounds.Y + bounds.H;
    s.WindowFrameStack.Add(frame);
}

void ForgeTimeGUIBackend::EndChromeRegion()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!s.WindowFrameStack.IsEmpty() && s.WindowFrameStack.Back().UsedChromeRegion)
        s.WindowFrameStack.PopBack();
    if (ctx)
        ctx->EndInputWindow();
}

void ForgeTimeGUIBackend::BeginColumn(float gap)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    const forge::ForgeVec2 cur = forge::GetLayoutCursor();
    const float rem = ctx ? forge::GetRemainingRowWidth(ctx) : 0.0f;
    const float availW = (rem > 1.0f) ? rem : forge::GetContentWidth(ctx);
    ForgeUIColumnFrame cf;
    cf.StartX = cur.x;
    cf.StartY = cur.y;
    cf.Width = availW;
    s.ColumnFrameStack.Add(cf);
    forge::PushContainerLayout(cur.x, cur.y, availW, gap, false);
}

void ForgeTimeGUIBackend::EndColumn()
{
    auto &s = ForgeUIContextAccess::GetState();
    const forge::ForgeVec2 endCur = forge::GetLayoutCursor();
    forge::PopContainerLayout();
    if (!s.ColumnFrameStack.IsEmpty())
    {
        const ForgeUIColumnFrame cf = s.ColumnFrameStack.Back();
        s.ColumnFrameStack.PopBack();
        const float usedH = endCur.y > cf.StartY ? (endCur.y - cf.StartY) : 0.0f;
        if (usedH > 0.0f)
            forge::AllocateSlot(cf.Width, usedH, s.Context.get());
    }
}

void ForgeTimeGUIBackend::FlexSpacer(float minSize)
{
    const float sz = minSize > 0.0f ? minSize : 8.0f;
    forge::AllocateSlot(sz, sz, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::Spacer(const TEVector2 &size)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    const forge::ForgeVec2 pos = forge::AllocateSlot(size.x, size.y, ctx);
    if (ctx)
        ctx->RecordLastItem(forge::FORGE_INVALID_ID, forge::ForgeRect(pos.x, pos.y, size.x, size.y), false, false,
                            false);
}

void ForgeTimeGUIBackend::Separator()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return;
    const float w = forge::GetContentWidth(ctx);
    const forge::ForgeVec2 pos = forge::AllocateSlot(w, 6.0f, ctx);
    const float y = pos.y + 3.0f;
    ctx->GetDrawList().AddLine(forge::ForgeVec2(pos.x, y), forge::ForgeVec2(pos.x + w, y), 1.0f,
                               ctx->GetTheme().border.ToRGBA8());
}

void ForgeTimeGUIBackend::Spacing(float pixels)
{
    forge::AllocateSlot(0.0f, pixels > 0.0f ? pixels : 0.0f, ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::Splitter(const TEString &id, const UIRect &parentBounds, float *ratio, UISplitDir dir,
                                   float minRatio, float maxRatio)
{
    return forge::Splitter(id.c_str(), ForgeToRect(parentBounds), ratio, ForgeToSplitDir(dir), minRatio, maxRatio,
                           ForgeUIContextAccess::GetContext());
}

// -----------------------------------------------------------------------------
// Native Docking & Layout Persistence
// -----------------------------------------------------------------------------
uint32_t ForgeTimeGUIBackend::DockSpace(uint32_t id, const TEVector2 &size, const TEVector2 &origin)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return id;

    TEVector2 effSize = size;
    if (effSize.x <= 0.0f || effSize.y <= 0.0f)
    {
        const float rw = ctx->RootWidth();
        const float rh = ctx->RootHeight();
        if (effSize.x <= 0.0f)
            effSize.x = (rw - origin.x > 64.0f) ? (rw - origin.x) : rw;
        if (effSize.y <= 0.0f)
            effSize.y = (rh - origin.y > 64.0f) ? (rh - origin.y) : rh;
    }

    // Live rescale sync when OS window resizes or maximizes
    TEVector2 *prevSize = s.DockSpaceLastSizes.Find(id);
    if (prevSize && (prevSize->x != effSize.x || prevSize->y != effSize.y))
        forge::DockBuilderSetNodeSize(id, ForgeToVec2(effSize), ctx);
    s.DockSpaceLastSizes[id] = effSize;

    return forge::DockSpace(id, ForgeToVec2(effSize), ctx, ForgeToVec2(origin));
}

uint32_t ForgeTimeGUIBackend::DockSpace(const TEString &name, const TEVector2 &size, const TEVector2 &origin)
{
    const uint32_t id = static_cast<uint32_t>(forge::HashString(name.c_str()) & 0xFFFFFFFFu);
    return DockSpace(id == 0u ? 1u : id, size, origin);
}

void ForgeTimeGUIBackend::DockBuilderRemoveNode(uint32_t nodeId)
{
    forge::DockBuilderRemoveNode(nodeId, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::DockBuilderAddNode(uint32_t nodeId)
{
    forge::DockBuilderAddNode(nodeId, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::DockBuilderSetNodeSize(uint32_t nodeId, const TEVector2 &size)
{
    forge::DockBuilderSetNodeSize(nodeId, ForgeToVec2(size), ForgeUIContextAccess::GetContext());
}

uint32_t ForgeTimeGUIBackend::DockBuilderSplitNode(uint32_t nodeId, UISplitDir dir, float sizeRatio,
                                                   uint32_t *outIdAtDir, uint32_t *outIdOpposite)
{
    // ForgeUI's RecomputeDockBounds places childA at Left/Up and childB at Right/Down,
    // while forge::DockBuilderSplitNode always returns idA in outIdAtDir.
    uint32_t idA = 0;
    uint32_t idB = 0;
    forge::DockBuilderSplitNode(nodeId, ForgeToSplitDir(dir), sizeRatio, &idA, &idB,
                                ForgeUIContextAccess::GetContext());
    const bool dirIsB = (dir == UISplitDir::Right || dir == UISplitDir::Down);
    const uint32_t idAtDir = dirIsB ? idB : idA;
    const uint32_t idOpp = dirIsB ? idA : idB;
    if (outIdAtDir)
        *outIdAtDir = idAtDir;
    if (outIdOpposite)
        *outIdOpposite = idOpp;
    return idAtDir;
}

void ForgeTimeGUIBackend::DockBuilderDockWindow(const TEString &windowName, uint32_t nodeId)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    const TEString key = ForgeExtractDockKey(windowName);
    forge::DockBuilderDockWindow(key.c_str(), nodeId, ctx);

    const char *names[FORGE_MAX_DOCK_WINDOWS] = {};
    const size_t count = forge::GetDockNodeWindows(nodeId, names, FORGE_MAX_DOCK_WINDOWS);
    int32_t targetIdx = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (key == names[i])
        {
            targetIdx = static_cast<int32_t>(i);
            break;
        }
    }
    if (s.DockNodeActiveTab.Find(nodeId) == nullptr || targetIdx > 0)
        s.DockNodeActiveTab[nodeId] = targetIdx;
}

void ForgeTimeGUIBackend::DockBuilderFinish(uint32_t nodeId)
{
    forge::DockBuilderFinish(nodeId, ForgeUIContextAccess::GetContext());
}

UIRect ForgeTimeGUIBackend::GetDockNodeRect(uint32_t nodeId)
{
    return ForgeFromRect(forge::GetDockNodeRect(nodeId, ForgeUIContextAccess::GetContext()));
}

uint32_t ForgeTimeGUIBackend::GetActiveDockSpaceId() { return forge::GetActiveDockSpaceId(); }

uint32_t ForgeTimeGUIBackend::DockFindLeafAt(uint32_t rootId, const TEVector2 &pos, UIDockZone *outZone)
{
    forge::ForgeDockDropZone fZone = forge::ForgeDockDropZone::None;
    const uint32_t leaf = forge::DockFindLeafAt(rootId, ForgeToVec2(pos), outZone ? &fZone : nullptr);
    if (outZone)
        *outZone = ForgeFromDockZone(fZone);
    return leaf;
}

UIDockZone ForgeTimeGUIBackend::HitTestDockCompass(uint32_t nodeId, const TEVector2 &pos)
{
    return ForgeFromDockZone(forge::HitTestDockCompass(nodeId, ForgeToVec2(pos), ForgeUIContextAccess::GetContext()));
}

UIDockZone ForgeTimeGUIBackend::HitTestDockDropZone(uint32_t nodeId, const TEVector2 &pos)
{
    return ForgeFromDockZone(forge::HitTestDockDropZone(nodeId, ForgeToVec2(pos), ForgeUIContextAccess::GetContext()));
}

void ForgeTimeGUIBackend::SetDockWindowFlags(const TEString &windowName, UIWindowFlags flags)
{
    const TEString key = ForgeExtractDockKey(windowName);
    forge::SetDockWindowFlags(key.c_str(), ForgeToWindowFlags(flags));
}

UIWindowFlags ForgeTimeGUIBackend::GetDockWindowFlags(const TEString &windowName)
{
    const TEString key = ForgeExtractDockKey(windowName);
    return ForgeFromWindowFlags(forge::GetDockWindowFlags(key.c_str()));
}

size_t ForgeTimeGUIBackend::GetDockNodeWindowCount(uint32_t nodeId) { return forge::GetDockNodeWindowCount(nodeId); }

bool ForgeTimeGUIBackend::DrawDockNodeTabBar(uint32_t nodeId, int32_t *activeTabIdx, TEString *outUndockedName,
                                             TEString *outClosedName)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || nodeId == 0)
        return false;

    const forge::ForgeRect nodeRect = forge::GetDockNodeRect(nodeId, ctx);
    const forge::ForgeTheme &theme = ctx->GetTheme();
    const float barH = (theme.dockTabBarHeight >= 22.0f) ? theme.dockTabBarHeight : 26.0f;
    const forge::ForgeID tabBarId = forge::HashCombine(static_cast<uint64_t>(nodeId), 0x444F434B544142ULL);
    const forge::ForgeRect tabBarRect(nodeRect.x, nodeRect.y, nodeRect.w, barH);
    ctx->SubmitHoveredWindow(tabBarId, tabBarRect);
    if (tabBarRect.Contains(ctx->GetInput().mousePos))
        s.CurFrameHoveredWindowId = tabBarId;
    ctx->BeginInputWindow(tabBarId);

    TEStringView undockedView;
    TEStringView closedView;
    const bool undocked = forge::DrawDockNodeTabBar(nodeId, activeTabIdx, outUndockedName ? &undockedView : nullptr,
                                                    ctx, outClosedName ? &closedView : nullptr);
    ctx->EndInputWindow();

    if (outUndockedName)
    {
        *outUndockedName = undockedView.empty() ? TEString() : TEString(undockedView.data(), undockedView.size());
        if (!outUndockedName->IsEmpty())
        {
            if (s.PinnedMainViewportWindows.Contains(*outUndockedName))
            {
                forge::DockBuilderDockWindow(outUndockedName->c_str(), nodeId, ctx);
                outUndockedName->Clear();
            }
            else
            {
                s.WindowRects.Remove(*outUndockedName);
            }
        }
    }
    if (outClosedName)
    {
        *outClosedName = closedView.empty() ? TEString() : TEString(closedView.data(), closedView.size());
        if (!outClosedName->IsEmpty())
        {
            if (s.PinnedMainViewportWindows.Contains(*outClosedName))
            {
                forge::DockBuilderDockWindow(outClosedName->c_str(), nodeId, ctx);
                outClosedName->Clear();
            }
            else
            {
                s.WindowRects.Remove(*outClosedName);
            }
        }
    }
    return undocked;
}

bool ForgeTimeGUIBackend::ReorderDockNodeTab(uint32_t nodeId, size_t fromIdx, size_t toIdx)
{
    return forge::ReorderDockNodeTab(nodeId, fromIdx, toIdx);
}

void ForgeTimeGUIBackend::DrawDockCompassForRect(const UIRect &bounds, UIDockZone activeZone, bool isTabHeader)
{
    forge::DrawDockCompassForRect(ForgeToRect(bounds), ForgeToDockZone(activeZone), ForgeUIContextAccess::GetContext(),
                                  isTabHeader);
}

void ForgeTimeGUIBackend::RegisterFloatingWindow(const TEString &windowName, const UIRect &bounds)
{
    const TEString key = ForgeExtractDockKey(windowName);
    forge::RegisterFloatingWindow(key.c_str(), ForgeToRect(bounds), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::FindFloatingWindowDropTarget(const TEString &draggedName, const TEVector2 &pos,
                                                       TEString *outTargetName, UIDockZone *outZone,
                                                       UIRect *outTargetBounds)
{
    const TEString key = ForgeExtractDockKey(draggedName);
    TEStringView targetName;
    forge::ForgeDockDropZone fZone = forge::ForgeDockDropZone::None;
    forge::ForgeRect fBounds{};
    const bool found = forge::FindFloatingWindowDropTarget(
        key.c_str(), ForgeToVec2(pos), outTargetName ? &targetName : nullptr, outZone ? &fZone : nullptr,
        outTargetBounds ? &fBounds : nullptr, ForgeUIContextAccess::GetContext());
    if (outTargetName)
        *outTargetName = targetName.empty() ? TEString() : TEString(targetName.data(), targetName.size());
    if (outZone)
        *outZone = ForgeFromDockZone(fZone);
    if (outTargetBounds)
        *outTargetBounds = ForgeFromRect(fBounds);
    return found;
}

uint32_t ForgeTimeGUIBackend::DockWindowAt(const TEString &windowName, uint32_t targetNodeId, UIDockZone zone,
                                           float splitRatio)
{
    const TEString key = ForgeExtractDockKey(windowName);
    return forge::DockWindowAt(key.c_str(), targetNodeId, ForgeToDockZone(zone), splitRatio,
                               ForgeUIContextAccess::GetContext());
}

uint32_t ForgeTimeGUIBackend::DockFloatingWindowOnto(const TEString &windowName, const TEString &targetFloatingName,
                                                     UIDockZone zone, float splitRatio)
{
    const TEString key = ForgeExtractDockKey(windowName);
    const TEString targetKey = ForgeExtractDockKey(targetFloatingName);
    return forge::DockFloatingWindowOnto(key.c_str(), targetKey.c_str(), ForgeToDockZone(zone), splitRatio,
                                         ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::UndockWindow(const TEString &windowName)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    const TEString key = ForgeExtractDockKey(windowName);
    if (s.PinnedMainViewportWindows.Contains(key))
        return false;
    const uint32_t prevNode = forge::GetWindowDockNode(key.c_str(), ctx);
    const bool ok = forge::UndockWindow(key.c_str(), ctx);
    if (prevNode != 0)
    {
        const size_t remaining = forge::GetDockNodeWindowCount(prevNode);
        int32_t *active = s.DockNodeActiveTab.Find(prevNode);
        if (active)
        {
            if (remaining == 0)
                *active = 0;
            else if (*active >= static_cast<int32_t>(remaining))
                *active = static_cast<int32_t>(remaining - 1);
        }
    }
    s.WindowRects.Remove(key);
    return ok;
}

uint32_t ForgeTimeGUIBackend::GetWindowDockNode(const TEString &windowName)
{
    const TEString key = ForgeExtractDockKey(windowName);
    return forge::GetWindowDockNode(key.c_str(), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::ActivateDockedWindowTab(const TEString &windowName)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    const TEString key = ForgeExtractDockKey(windowName);
    const uint32_t dockNode = forge::GetWindowDockNode(key.c_str(), ctx);
    if (dockNode == 0u)
        return false;

    const char *liveNames[FORGE_MAX_DOCK_WINDOWS] = {};
    const size_t liveCount = forge::GetDockNodeWindows(dockNode, liveNames, FORGE_MAX_DOCK_WINDOWS);
    for (size_t i = 0; i < liveCount; ++i)
    {
        if (key == liveNames[i])
        {
            s.DockNodeActiveTab[dockNode] = static_cast<int32_t>(i);
            s.DockNodeActiveTitle[dockNode] = key;
            s.PendingRedrawNextFrame = true;
            return true;
        }
    }
    return false;
}

void ForgeTimeGUIBackend::CollapseEmptyDockNodes(uint32_t rootId)
{
    forge::CollapseEmptyDockNodes(rootId, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::RegisterWindowRect(const TEString &windowName, const UIRect &rect)
{
    const TEString key = ForgeExtractDockKey(windowName);
    forge::RegisterWindowRect(key.c_str(), ForgeToRect(rect), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::GetSavedWindowRect(const TEString &windowName, UIRect &outRect)
{
    const TEString key = ForgeExtractDockKey(windowName);
    forge::ForgeRect r{};
    if (!forge::GetSavedWindowRect(key.c_str(), &r, ForgeUIContextAccess::GetContext()))
        return false;
    outRect = ForgeFromRect(r);
    return true;
}

void ForgeTimeGUIBackend::ClearSavedLayout()
{
    auto &s = ForgeUIContextAccess::GetState();
    s.WindowRects.Clear();
    s.DockNodeActiveTab.Clear();
    s.DockNodeTabBarFrame.Clear();
    s.DockSpaceLastSizes.Clear();
    forge::ClearSavedLayout(ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::SetLayoutDebugOverlay(bool enabled)
{
    ForgeUIContextAccess::GetState().LayoutDebugOverlay = enabled;
}

bool ForgeTimeGUIBackend::SaveIniSettingsToDisk(const TEString &filename)
{
    return forge::SaveIniSettingsToDisk(filename.c_str(), ForgeUIContextAccess::GetContext());
}

bool ForgeTimeGUIBackend::LoadIniSettingsFromDisk(const TEString &filename)
{
    return forge::LoadIniSettingsFromDisk(filename.c_str(), ForgeUIContextAccess::GetContext());
}
