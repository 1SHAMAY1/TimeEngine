#pragma once
#include "PreRequisites.h"
#include "TimeUITypes.hpp"
#include "IForgeUIRenderBackend.hpp"
#include "EngineTypes/TEThreading.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/SmartPointers.hpp"

#include <ForgeUI/Core/ForgeContext.h>
#include <ForgeUI/Core/ForgeTheme.h>
#include <ForgeUI/Core/ForgeTypes.h>
#include <ForgeUI/Render/ForgeDrawList.h>
#include <ForgeUI/Render/ForgeViewportManager.h>
#include <ForgeUI/Widgets/ForgeEditorWidgets.h>
#include <ForgeUI/Widgets/ForgeWidgets.h>

struct GLFWwindow;
struct GLFWcursor;

struct ForgeUIWindowFrame
{
    uint64_t WindowId = 0;
    UIRect WindowRect{0.0f, 0.0f, 0.0f, 0.0f};
    bool UsedNativeWindow = false;
    bool UsedBorderlessContainer = false;
    bool UsedChromeRegion = false;
    bool UsedModal = false;
    bool HasClip = false;
    bool PushedDockTheme = false;
    bool PassthroughBackground = false;
    float ContentBottomY = 0.0f;
};

struct ForgeUIPanelFrame
{
    bool UsedScrollView = false;
    bool UsedScroll2D = false;
    bool UsedPlainContainer = false;
    bool UsedRetained = false;
    uint64_t ScrollKey = 0u;
    float ContentStartY = 0.0f;
    float ViewH = 0.0f;
    float ContentBottomY = 0.0f;
};

struct ForgeUIScroll1DFrame
{
    uint64_t ScrollKey = 0u;
    float ContentStartY = 0.0f;
    float ViewH = 0.0f;
};

struct ForgeUIScroll2DFrame
{
    uint64_t ScrollKey = 0u;
    UIRect Bounds{0.0f, 0.0f, 0.0f, 0.0f};
    float ViewW = 0.0f;
    float ViewH = 0.0f;
    float ContentStartX = 0.0f;
    float ContentStartY = 0.0f;
    float ExplicitContentW = 0.0f;
    float ExplicitContentH = 0.0f;
    float *ScrollX = nullptr;
    float *ScrollY = nullptr;
};

struct ForgeUIColumnFrame
{
    float StartX = 0.0f;
    float StartY = 0.0f;
    float Width = 0.0f;
    bool ParentIsRow = false;
};

struct ForgeUIRowFrame
{
    float StartX = 0.0f;
    float StartY = 0.0f;
    float Width = 0.0f;
    float Gap = 0.0f;
    bool ScopedToRemaining = false;
};

struct ForgeUIMenuFrame
{
    uint64_t MenuId = 0;
    uint32_t BgVertStart = 0;
    uint32_t BgVertEnd = 0;
    float PosX = 0.0f;
    float PosY = 0.0f;
    float Width = 210.0f;
    float InitialH = 120.0f;
};

struct ForgeUIComboFrame
{
    uint64_t ComboId = 0;
    uint32_t BgVertStart = 0;
    uint32_t BgVertEnd = 0;
    float TriggerX = 0.0f;
    float TriggerY = 0.0f;
    float TriggerW = 0.0f;
    float TriggerH = 28.0f;
    float PopupX = 0.0f;
    float PopupY = 0.0f;
    float PopupW = 180.0f;
    float InitialH = 120.0f;
};

struct ForgeUITooltipFrame
{
    uint32_t BgVertStart = 0;
    uint32_t BgVertEnd = 0;
    float PosX = 0.0f;
    float PosY = 0.0f;
    float Width = 236.0f;
    float InitialH = 44.0f;
};

struct ForgeUISizedPopupEntry
{
    uint64_t PopupId = 0;
    TEString Name;
    float PosX = 0.0f;
    float PosY = 0.0f;
    uint64_t OpenedFrame = 0;
    bool Open = false;
};

struct ForgeUISizedPopupFrame
{
    uint64_t PopupId = 0;
    float Width = 0.0f;
    float Height = 0.0f;
};

struct ForgeUIRetainedFrame
{
    float StartX = 0.0f;
    float StartY = 0.0f;
    float Width = 0.0f;
    float Height = 0.0f;
    float UsedH = 0.0f;
};

struct ForgeUITableFrame
{
    float OuterWidth = 0.0f;
    int32_t ColumnCount = 0;
    int32_t SetupCount = 0;
    int32_t CurCol = -1;
    bool CellContainerPushed = false;
    TEArray<float> ColWidths;
};

struct ForgeUIRuntimeState
{
    TEScope<forge::ForgeContext> Context;
    TEScope<IForgeUIRenderBackend> Backend;
    GLFWwindow *Window = nullptr;
    uint32_t Width = 1280;
    uint32_t Height = 720;
    float DisplayScaleX = 1.0f;
    float DisplayScaleY = 1.0f;
    float DeltaTime = 1.0f / 60.0f;
    double LastTime = 0.0;
    double AccumulatedTime = 0.0;
    bool HasExternalDeltaTime = false;
    bool PrevMouseDown[3] = {false, false, false};
    bool MouseDoubleClicked[3] = {false, false, false};
    double LastClickTime[3] = {-10.0, -10.0, -10.0};
    TEVector2 LastClickPos[3] = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
    bool Initialized = false;
    bool RenderInitialized = false;
    bool PendingRedrawNextFrame = false;
    float FloatingWindowMinY = 0.0f;
    bool LayoutDebugOverlay = false;
    TEVector2 LastPolledMousePos = TEVector2(-1.0f, -1.0f);
    bool LastPolledMouseDown[3] = {false, false, false};
    uint32_t LastPolledWidth = 0;
    uint32_t LastPolledHeight = 0;
    int MainWinPosX = 0;
    int MainWinPosY = 0;
    int MainWinW = 0;
    int MainWinH = 0;
    int32_t MainWinMonitorIdx = 0;
    bool MainWinMetricsValid = false;

    // Caret blink tracking (resets solid ON on click, focus change, or typing/navigation)
    uint64_t ActiveCaretWidgetId = 0;
    double CaretBlinkResetTime = 0.0;

    // Persistent floating/docked window rects keyed by ExtractDockKey(title)
    TEMap<TEString, UIRect> WindowRects;
    // Persistent scroll offsets & measured extents for ScrollView / Panel instances keyed by ForgeID
    TEMap<uint64_t, float> PanelScrollX;
    TEMap<uint64_t, float> PanelScrollY;
    TEMap<uint64_t, float> ScrollViewMaxY;
    TEMap<uint64_t, float> ScrollView2DContentW;
    TEMap<uint64_t, float> ScrollView2DContentH;
    uint64_t CurFrameInnermostScrollId = 0u;
    uint64_t LastCompletedInnermostScrollId = 0u;
    // Persistent open flags for native forge::Dropdown combos keyed by ForgeID
    TEMap<uint64_t, bool> DropdownOpen;
    // Cached popup heights for accurate overlay input-window hit-testing
    TEMap<uint64_t, float> ComboPopupHeights;
    TEMap<uint64_t, float> MenuPopupHeights;
    TEMap<uint64_t, uint64_t> ComboLastSeenFrame;
    TEMap<uint64_t, uint64_t> MenuLastSeenFrame;
    TEMap<uint64_t, bool> ModalFallbackOpen;
    // Deferred tab-bar index overrides keyed by literal tab-bar ID so cross-scope callers match the caller's ID stack
    TEMap<TEString, int32_t> PendingTabBarSelections;

    // Per-window hover/focus/modal/popup isolation tracking
    uint64_t FocusedWindowId = 0;
    uint64_t CurFrameHoveredWindowId = 0;
    uint64_t LastCompletedHoveredWindowId = 0;
    uint32_t ActiveModalDepth = 0;
    uint32_t CurFrameModalCount = 0;
    uint32_t LastCompletedModalCount = 0;
    uint32_t ActivePopupDepth = 0;
    uint32_t CurFramePopupCount = 0;
    uint32_t LastCompletedPopupCount = 0;
    uint32_t CurFrameOverlayMenuCount = 0;
    uint32_t LastCompletedOverlayMenuCount = 0;
    uint64_t CustomKeyboardFocusWidgetId = 0;
    TESet<uint64_t> CurPassthroughWindowIds;
    TESet<uint64_t> LastCompletedPassthroughWindowIds;
    TESet<uint64_t> HoveredWindowIdsThisFrame;

    // Optional deterministic pointer override for headless unit tests & --capture-input-audit
    bool AuditPointerOverrideActive = false;
    TEVector2 AuditMousePos = TEVector2(0.0f, 0.0f);
    bool AuditMouseDown[3] = {false, false, false};

    // Region rects captured each frame for --capture-region active-modal / active-window & audit probes
    UIRect CurFrameModalRect{0.0f, 0.0f, 0.0f, 0.0f};
    UIRect LastCompletedModalRect{0.0f, 0.0f, 0.0f, 0.0f};
    UIRect CurFrameActiveWindowRect{0.0f, 0.0f, 0.0f, 0.0f};
    UIRect LastCompletedActiveWindowRect{0.0f, 0.0f, 0.0f, 0.0f};
    // Per-dock-node active tab index & frame stamp so DrawDockNodeTabBar runs once/node/frame
    TEMap<uint32_t, int32_t> DockNodeActiveTab;
    TEMap<uint32_t, uint64_t> DockNodeTabBarFrame;
    TEMap<uint32_t, TEString> DockNodeActiveTitle;
    TEMap<uint32_t, TEString> DockNodeClosedTitle;
    TEMap<uint32_t, TEVector2> DockSpaceLastSizes;
    TEArray<ForgeUIWindowFrame> WindowFrameStack;
    TEArray<ForgeUIPanelFrame> PanelFrameStack;
    TEArray<ForgeUIRetainedFrame> RetainedFrameStack;
    TEArray<ForgeUIColumnFrame> ColumnFrameStack;
    TEArray<ForgeUIRowFrame> RowFrameStack;
    TEArray<ForgeUIMenuFrame> MenuFrameStack;
    TEArray<ForgeUIComboFrame> ComboFrameStack;
    TEArray<ForgeUISizedPopupEntry> SizedPopups;
    TEArray<ForgeUISizedPopupFrame> SizedPopupFrameStack;
    TEArray<ForgeUITooltipFrame> TooltipFrameStack;
    TEArray<ForgeUITableFrame> TableStack;
    TEArray<float> ClipBottomStack;
    TEArray<float> ViewportHeightStack;
    TEArray<ForgeUIScroll1DFrame> Scroll1DFrameStack;
    TEArray<ForgeUIScroll2DFrame> Scroll2DFrameStack;

    // OS cursor cache
    GLFWcursor *Cursors[9] = {};
    bool CursorsInit = false;
    forge::ForgeMouseCursor LastCursor = forge::ForgeMouseCursor::Arrow;

    // Multi-viewport coordinator & pinned main-viewport lock
    forge::ForgeViewportManager ViewportManager;
    TESet<TEString> PinnedMainViewportWindows;
    TEFunction<bool(UIViewportID id, const TEString &title)> SecondaryViewportCloseCallback;

    // Thread-safe event queue from Window/Application -> WidgetThread
    TEMutex InputQueueMutex;
    TEArray<uint8_t> PendingTextInput;
    TEArray<uint16_t> PendingKeyPresses;
    TEArray<uint16_t> FrameKeyPresses;
    TEString FrameTextInput;
    bool PendingKeyBackspace = false;
    bool PendingKeyDelete = false;
    bool PendingKeyEnter = false;
    bool PendingKeyEscape = false;
    bool PendingKeyTab = false;
    bool PendingKeyLeft = false;
    bool PendingKeyRight = false;
    bool PendingKeyUp = false;
    bool PendingKeyDown = false;
};

struct ForgeUIContextAccess
{
    static ForgeUIRuntimeState &GetState();
    static forge::ForgeContext *GetContext();
    static IForgeUIRenderBackend *GetRenderBackend();
};

inline forge::ForgeColor ForgeToColor(const TEColor &c) { return forge::ForgeColor(c.r, c.g, c.b, c.a); }

inline TEColor ForgeFromColor(const forge::ForgeColor &c) { return TEColor(c.r, c.g, c.b, c.a); }

inline uint32_t ForgeToColorU32(const TEColor &c)
{
    auto clampByte = [](float v) -> uint32_t
    {
        if (v <= 0.0f)
            return 0u;
        if (v >= 1.0f)
            return 255u;
        return static_cast<uint32_t>(v * 255.0f + 0.5f);
    };
    return clampByte(c.r) | (clampByte(c.g) << 8) | (clampByte(c.b) << 16) | (clampByte(c.a) << 24);
}

inline forge::ForgeVec2 ForgeToVec2(const TEVector2 &v) { return forge::ForgeVec2(v.x, v.y); }
inline TEVector2 ForgeFromVec2(const forge::ForgeVec2 &v) { return TEVector2(v.x, v.y); }
inline forge::ForgeRect ForgeToRect(const UIRect &r) { return forge::ForgeRect(r.X, r.Y, r.W, r.H); }
inline UIRect ForgeFromRect(const forge::ForgeRect &r) { return UIRect{r.x, r.y, r.w, r.h}; }

inline forge::ForgeDimension ForgeToDim(const UIDimension &d)
{
    switch (d.Kind)
    {
    case UIDimensionKind::Px:
        return forge::ForgeDimension::Px(d.Value);
    case UIDimensionKind::Percent:
        return forge::ForgeDimension::Pct(d.Value);
    case UIDimensionKind::Grow:
        return forge::ForgeDimension::Grow(d.Value);
    case UIDimensionKind::Fit:
    default:
        return forge::ForgeDimension::Fit();
    }
}

inline forge::ForgeAlignment ForgeToAlign(UIAlign a)
{
    switch (a)
    {
    case UIAlign::Start:
        return forge::ForgeAlignment::Start;
    case UIAlign::Center:
        return forge::ForgeAlignment::Center;
    case UIAlign::End:
        return forge::ForgeAlignment::End;
    case UIAlign::Stretch:
    default:
        return forge::ForgeAlignment::Stretch;
    }
}

inline forge::ForgeSplitDir ForgeToSplitDir(UISplitDir dir)
{
    switch (dir)
    {
    case UISplitDir::Left:
        return forge::ForgeSplitDir::Left;
    case UISplitDir::Right:
        return forge::ForgeSplitDir::Right;
    case UISplitDir::Up:
        return forge::ForgeSplitDir::Up;
    case UISplitDir::Down:
        return forge::ForgeSplitDir::Down;
    case UISplitDir::None:
    default:
        return forge::ForgeSplitDir::None;
    }
}

inline forge::ForgeDockDropZone ForgeToDockZone(UIDockZone zone)
{
    switch (zone)
    {
    case UIDockZone::Center:
        return forge::ForgeDockDropZone::Center;
    case UIDockZone::Left:
        return forge::ForgeDockDropZone::Left;
    case UIDockZone::Right:
        return forge::ForgeDockDropZone::Right;
    case UIDockZone::Top:
        return forge::ForgeDockDropZone::Top;
    case UIDockZone::Bottom:
        return forge::ForgeDockDropZone::Bottom;
    case UIDockZone::None:
    default:
        return forge::ForgeDockDropZone::None;
    }
}

inline UIDockZone ForgeFromDockZone(forge::ForgeDockDropZone zone)
{
    switch (zone)
    {
    case forge::ForgeDockDropZone::Center:
        return UIDockZone::Center;
    case forge::ForgeDockDropZone::Left:
        return UIDockZone::Left;
    case forge::ForgeDockDropZone::Right:
        return UIDockZone::Right;
    case forge::ForgeDockDropZone::Top:
        return UIDockZone::Top;
    case forge::ForgeDockDropZone::Bottom:
        return UIDockZone::Bottom;
    case forge::ForgeDockDropZone::None:
    default:
        return UIDockZone::None;
    }
}

inline forge::ForgeWindowFlags ForgeToWindowFlags(UIWindowFlags flags)
{
    forge::ForgeWindowFlags out = forge::ForgeWindowFlags::None;
    if (UIHasWindowFlag(flags, UIWindowFlags::NoClose))
        out |= forge::ForgeWindowFlags::NoClose;
    if (UIHasWindowFlag(flags, UIWindowFlags::NoCollapse))
        out |= forge::ForgeWindowFlags::NoCollapse;
    if (UIHasWindowFlag(flags, UIWindowFlags::NoResize))
        out |= forge::ForgeWindowFlags::NoResize;
    if (UIHasWindowFlag(flags, UIWindowFlags::NoTitleBar))
        out |= forge::ForgeWindowFlags::NoTitleBar;
    return out;
}

inline UIWindowFlags ForgeFromWindowFlags(forge::ForgeWindowFlags flags)
{
    UIWindowFlags out = UIWindowFlags::None;
    if (forge::HasWindowFlag(flags, forge::ForgeWindowFlags::NoClose))
        out |= UIWindowFlags::NoClose;
    if (forge::HasWindowFlag(flags, forge::ForgeWindowFlags::NoCollapse))
        out |= UIWindowFlags::NoCollapse;
    if (forge::HasWindowFlag(flags, forge::ForgeWindowFlags::NoResize))
        out |= UIWindowFlags::NoResize;
    if (forge::HasWindowFlag(flags, forge::ForgeWindowFlags::NoTitleBar))
        out |= UIWindowFlags::NoTitleBar;
    return out;
}

inline forge::ForgeRowFlags ForgeToRowFlags(UIRowFlags flags)
{
    forge::ForgeRowFlags out = forge::ForgeRowFlags::None;
    if (UIHasRowFlag(flags, UIRowFlags::Wrap))
        out |= forge::ForgeRowFlags::Wrap;
    if (UIHasRowFlag(flags, UIRowFlags::Shrink))
        out |= forge::ForgeRowFlags::Shrink;
    return out;
}

inline forge::ForgeNineSlice ForgeToNineSlice(const UINineSlice &s)
{
    forge::ForgeNineSlice f;
    f.texture = s.Texture;
    f.uvMin = ForgeToVec2(s.UVMin);
    f.uvMax = ForgeToVec2(s.UVMax);
    f.borderPx = forge::ForgeVec4(s.BorderPx.x, s.BorderPx.y, s.BorderPx.z, s.BorderPx.w);
    f.borderUV = forge::ForgeVec4(s.BorderUV.x, s.BorderUV.y, s.BorderUV.z, s.BorderUV.w);
    f.tint = ForgeToColor(s.Tint);
    return f;
}

inline UINineSlice ForgeFromNineSlice(const forge::ForgeNineSlice &f)
{
    UINineSlice s;
    s.Texture = f.texture;
    s.UVMin = ForgeFromVec2(f.uvMin);
    s.UVMax = ForgeFromVec2(f.uvMax);
    s.BorderPx = TEVector4(f.borderPx.x, f.borderPx.y, f.borderPx.z, f.borderPx.w);
    s.BorderUV = TEVector4(f.borderUV.x, f.borderUV.y, f.borderUV.z, f.borderUV.w);
    s.Tint = ForgeFromColor(f.tint);
    return s;
}

inline forge::ForgeTheme ForgeToTheme(const UITheme &t)
{
    forge::ForgeTheme f;
    f.background = ForgeToColor(t.Background);
    f.panelBg = ForgeToColor(t.PanelBg);
    f.panelHeader = ForgeToColor(t.PanelHeader);
    f.widgetBase = ForgeToColor(t.WidgetBase);
    f.widgetHover = ForgeToColor(t.WidgetHover);
    f.widgetActive = ForgeToColor(t.WidgetActive);
    f.accent = ForgeToColor(t.Accent);
    f.accentHover = ForgeToColor(t.AccentHover);
    f.textPrimary = ForgeToColor(t.TextPrimary);
    f.textMuted = ForgeToColor(t.TextMuted);
    f.border = ForgeToColor(t.Border);
    f.success = ForgeToColor(t.Success);
    f.warning = ForgeToColor(t.Warning);
    f.error = ForgeToColor(t.Error);
    f.windowRounding = t.WindowRounding;
    f.widgetRounding = t.WidgetRounding;
    f.borderWidth = t.BorderWidth;
    f.itemSpacing = t.ItemSpacing;
    f.scrollbarWidth = t.ScrollbarWidth;
    f.windowHeaderHeight = t.WindowHeaderHeight;
    f.windowMinWidth = t.WindowMinWidth;
    f.windowMinHeight = t.WindowMinHeight;
    f.windowPaddingX = t.WindowPaddingX;
    f.windowPaddingY = t.WindowPaddingY;
    f.windowEdgeGrip = t.WindowEdgeGrip;
    f.windowCornerGrip = t.WindowCornerGrip;
    f.scrollWheelStep = t.ScrollWheelStep;
    f.dockTabBarHeight = t.DockTabBarHeight;
    f.dockEdgeDropRatio = t.DockEdgeDropRatio;
    f.dockCompassBtnSize = t.DockCompassBtnSize;
    f.dockCompassOffset = t.DockCompassOffset;
    f.dockDragThreshold = t.DockDragThreshold;
    f.dockTabMinWidth = t.DockTabMinWidth;
    f.dockTabMaxWidth = t.DockTabMaxWidth;
    f.dockTabInactiveBg = ForgeToColor(t.DockTabInactiveBg);
    f.dockTabActiveBg = ForgeToColor(t.DockTabActiveBg);
    f.dockTabHoverBg = ForgeToColor(t.DockTabHoverBg);
    f.focusRingColor = ForgeToColor(t.FocusRingColor);
    f.focusRingThickness = t.FocusRingThickness;
    f.focusRingOffset = t.FocusRingOffset;
    f.panelBgSkin = ForgeToNineSlice(t.PanelBgSkin);
    f.buttonNormalSkin = ForgeToNineSlice(t.ButtonNormalSkin);
    f.buttonHoverSkin = ForgeToNineSlice(t.ButtonHoverSkin);
    f.buttonActiveSkin = ForgeToNineSlice(t.ButtonActiveSkin);
    f.buttonDisabledSkin = ForgeToNineSlice(t.ButtonDisabledSkin);
    f.sliderTrackSkin = ForgeToNineSlice(t.SliderTrackSkin);
    f.sliderFillSkin = ForgeToNineSlice(t.SliderFillSkin);
    f.sliderThumbSkin = ForgeToNineSlice(t.SliderThumbSkin);
    f.checkboxBoxSkin = ForgeToNineSlice(t.CheckboxBoxSkin);
    f.checkboxHoverSkin = ForgeToNineSlice(t.CheckboxHoverSkin);
    f.checkboxCheckedSkin = ForgeToNineSlice(t.CheckboxCheckedSkin);
    f.scrollbarTrackSkin = ForgeToNineSlice(t.ScrollbarTrackSkin);
    f.scrollbarThumbSkin = ForgeToNineSlice(t.ScrollbarThumbSkin);
    f.scrollbarThumbHoverSkin = ForgeToNineSlice(t.ScrollbarThumbHoverSkin);
    f.textInputBgSkin = ForgeToNineSlice(t.TextInputBgSkin);
    f.textInputFocusedSkin = ForgeToNineSlice(t.TextInputFocusedSkin);
    f.dropdownBoxSkin = ForgeToNineSlice(t.DropdownBoxSkin);
    f.dropdownPopupSkin = ForgeToNineSlice(t.DropdownPopupSkin);
    f.dropdownItemHoverSkin = ForgeToNineSlice(t.DropdownItemHoverSkin);
    f.tabBarBgSkin = ForgeToNineSlice(t.TabBarBgSkin);
    f.tabNormalSkin = ForgeToNineSlice(t.TabNormalSkin);
    f.tabActiveSkin = ForgeToNineSlice(t.TabActiveSkin);
    f.progressTrackSkin = ForgeToNineSlice(t.ProgressTrackSkin);
    f.progressFillSkin = ForgeToNineSlice(t.ProgressFillSkin);
    f.cursorSkin = ForgeToNineSlice(t.CursorSkin);
    return f;
}

inline UITheme ForgeFromTheme(const forge::ForgeTheme &f)
{
    UITheme t;
    t.Background = ForgeFromColor(f.background);
    t.PanelBg = ForgeFromColor(f.panelBg);
    t.PanelHeader = ForgeFromColor(f.panelHeader);
    t.WidgetBase = ForgeFromColor(f.widgetBase);
    t.WidgetHover = ForgeFromColor(f.widgetHover);
    t.WidgetActive = ForgeFromColor(f.widgetActive);
    t.Accent = ForgeFromColor(f.accent);
    t.AccentHover = ForgeFromColor(f.accentHover);
    t.TextPrimary = ForgeFromColor(f.textPrimary);
    t.TextMuted = ForgeFromColor(f.textMuted);
    t.Border = ForgeFromColor(f.border);
    t.Success = ForgeFromColor(f.success);
    t.Warning = ForgeFromColor(f.warning);
    t.Error = ForgeFromColor(f.error);
    t.WindowRounding = f.windowRounding;
    t.WidgetRounding = f.widgetRounding;
    t.BorderWidth = f.borderWidth;
    t.ItemSpacing = f.itemSpacing;
    t.ScrollbarWidth = f.scrollbarWidth;
    t.WindowHeaderHeight = f.windowHeaderHeight;
    t.WindowMinWidth = f.windowMinWidth;
    t.WindowMinHeight = f.windowMinHeight;
    t.WindowPaddingX = f.windowPaddingX;
    t.WindowPaddingY = f.windowPaddingY;
    t.WindowEdgeGrip = f.windowEdgeGrip;
    t.WindowCornerGrip = f.windowCornerGrip;
    t.ScrollWheelStep = f.scrollWheelStep;
    t.DockTabBarHeight = f.dockTabBarHeight;
    t.DockEdgeDropRatio = f.dockEdgeDropRatio;
    t.DockCompassBtnSize = f.dockCompassBtnSize;
    t.DockCompassOffset = f.dockCompassOffset;
    t.DockDragThreshold = f.dockDragThreshold;
    t.DockTabMinWidth = f.dockTabMinWidth;
    t.DockTabMaxWidth = f.dockTabMaxWidth;
    t.DockTabInactiveBg = ForgeFromColor(f.dockTabInactiveBg);
    t.DockTabActiveBg = ForgeFromColor(f.dockTabActiveBg);
    t.DockTabHoverBg = ForgeFromColor(f.dockTabHoverBg);
    t.FocusRingColor = ForgeFromColor(f.focusRingColor);
    t.FocusRingThickness = f.focusRingThickness;
    t.FocusRingOffset = f.focusRingOffset;
    t.PanelBgSkin = ForgeFromNineSlice(f.panelBgSkin);
    t.ButtonNormalSkin = ForgeFromNineSlice(f.buttonNormalSkin);
    t.ButtonHoverSkin = ForgeFromNineSlice(f.buttonHoverSkin);
    t.ButtonActiveSkin = ForgeFromNineSlice(f.buttonActiveSkin);
    t.ButtonDisabledSkin = ForgeFromNineSlice(f.buttonDisabledSkin);
    t.SliderTrackSkin = ForgeFromNineSlice(f.sliderTrackSkin);
    t.SliderFillSkin = ForgeFromNineSlice(f.sliderFillSkin);
    t.SliderThumbSkin = ForgeFromNineSlice(f.sliderThumbSkin);
    t.CheckboxBoxSkin = ForgeFromNineSlice(f.checkboxBoxSkin);
    t.CheckboxHoverSkin = ForgeFromNineSlice(f.checkboxHoverSkin);
    t.CheckboxCheckedSkin = ForgeFromNineSlice(f.checkboxCheckedSkin);
    t.ScrollbarTrackSkin = ForgeFromNineSlice(f.scrollbarTrackSkin);
    t.ScrollbarThumbSkin = ForgeFromNineSlice(f.scrollbarThumbSkin);
    t.ScrollbarThumbHoverSkin = ForgeFromNineSlice(f.scrollbarThumbHoverSkin);
    t.TextInputBgSkin = ForgeFromNineSlice(f.textInputBgSkin);
    t.TextInputFocusedSkin = ForgeFromNineSlice(f.textInputFocusedSkin);
    t.DropdownBoxSkin = ForgeFromNineSlice(f.dropdownBoxSkin);
    t.DropdownPopupSkin = ForgeFromNineSlice(f.dropdownPopupSkin);
    t.DropdownItemHoverSkin = ForgeFromNineSlice(f.dropdownItemHoverSkin);
    t.TabBarBgSkin = ForgeFromNineSlice(f.tabBarBgSkin);
    t.TabNormalSkin = ForgeFromNineSlice(f.tabNormalSkin);
    t.TabActiveSkin = ForgeFromNineSlice(f.tabActiveSkin);
    t.ProgressTrackSkin = ForgeFromNineSlice(f.progressTrackSkin);
    t.ProgressFillSkin = ForgeFromNineSlice(f.progressFillSkin);
    t.CursorSkin = ForgeFromNineSlice(f.cursorSkin);
    return t;
}

inline TEString ForgeStripHiddenID(const TEString &label)
{
    const size_t pos = label.Find("##");
    if (pos == TEString::npos)
        return label;
    return label.Substr(0, pos);
}

inline TEString ForgeExtractDockKey(const TEString &title)
{
    TEString key;
    const size_t triple = title.Find("###");
    if (triple != TEString::npos)
    {
        key = title.Substr(triple + 3);
    }
    else
    {
        const TEString stripped = ForgeStripHiddenID(title);
        key = stripped.IsEmpty() ? title : stripped;
    }

    // Defensive cap strictly < ForgeUI's char name[48] so DockBuilderDockWindow / GetWindowDockNode never
    // truncate-desync
    constexpr size_t kMaxForgeDockKey = 46u;
    if (key.Length() > kMaxForgeDockKey)
    {
        const uint64_t h = forge::HashString(key.c_str());
        static const char kHex[] = "0123456789abcdef";
        TEString tag("~");
        for (int shift = 24; shift >= 0; shift -= 4)
            tag.Append(kHex[(h >> shift) & 0xFu]);
        key = key.Substr(0, kMaxForgeDockKey - tag.Length()) + tag;
    }
    return key;
}

struct ForgeScopedHiddenID
{
    bool Pushed = false;
    explicit ForgeScopedHiddenID(const TEString &label)
    {
        if (label.Find("##") != TEString::npos)
        {
            if (auto *ctx = forge::GetCurrentContext())
            {
                ctx->PushID(label.c_str());
                Pushed = true;
            }
        }
    }
    ~ForgeScopedHiddenID()
    {
        if (Pushed)
        {
            if (auto *ctx = forge::GetCurrentContext())
                ctx->PopID();
        }
    }
};
