#include "PreRequisites.h"
#include "TimeGUI.hpp"
#include "ForgeUI/ForgeUIBackendAPI.hpp"

// =============================================================================
// Thin Vendor-Free TimeGUI Facade -> Native ForgeUI v0.1.2 Backend
// =============================================================================

bool TimeGUI::Init(void *nativeWindow) { return ForgeTimeGUIBackend::Init(nativeWindow); }
void TimeGUI::Shutdown() { ForgeTimeGUIBackend::Shutdown(); }
bool TimeGUI::InitRenderBackend() { return ForgeTimeGUIBackend::InitRenderBackend(); }
void TimeGUI::ShutdownRenderBackend() { ForgeTimeGUIBackend::ShutdownRenderBackend(); }
void TimeGUI::BindThreadContext() { ForgeTimeGUIBackend::BindThreadContext(); }
void TimeGUI::PrepareFrame() { ForgeTimeGUIBackend::PrepareFrame(); }
void TimeGUI::BeginFrame(uint32_t width, uint32_t height) { ForgeTimeGUIBackend::BeginFrame(width, height); }
void *TimeGUI::EndFrame(uint32_t width, uint32_t height) { return ForgeTimeGUIBackend::EndFrame(width, height); }
void TimeGUI::RenderDrawData(void *drawData) { ForgeTimeGUIBackend::RenderDrawData(drawData); }

bool TimeGUI::HasPendingFrameWork() { return ForgeTimeGUIBackend::HasPendingFrameWork(); }
void TimeGUI::MarkFramePresented() { ForgeTimeGUIBackend::MarkFramePresented(); }
void TimeGUI::RequestRedraw() { ForgeTimeGUIBackend::RequestRedraw(); }
void TimeGUI::SetDisplayScale(float scaleX, float scaleY) { ForgeTimeGUIBackend::SetDisplayScale(scaleX, scaleY); }
void TimeGUI::SetDeltaTime(float deltaSeconds) { ForgeTimeGUIBackend::SetDeltaTime(deltaSeconds); }
void TimeGUI::SyncOSCursor() { ForgeTimeGUIBackend::SyncOSCursor(); }

// Input & Queries
float TimeGUI::GetDeltaTime() { return ForgeTimeGUIBackend::GetDeltaTime(); }
TEVector2 TimeGUI::GetDisplaySize() { return ForgeTimeGUIBackend::GetDisplaySize(); }
TEVector2 TimeGUI::GetMousePos() { return ForgeTimeGUIBackend::GetMousePos(); }
TEVector2 TimeGUI::GetMouseDelta() { return ForgeTimeGUIBackend::GetMouseDelta(); }
float TimeGUI::GetMouseWheel() { return ForgeTimeGUIBackend::GetMouseWheel(); }
float TimeGUI::GetMouseWheelX() { return ForgeTimeGUIBackend::GetMouseWheelX(); }
TEVector2 TimeGUI::GetMouseWheelDelta() { return ForgeTimeGUIBackend::GetMouseWheelDelta(); }
bool TimeGUI::IsMouseDown(int32_t button) { return ForgeTimeGUIBackend::IsMouseDown(button); }
bool TimeGUI::IsMouseClicked(int32_t button) { return ForgeTimeGUIBackend::IsMouseClicked(button); }
bool TimeGUI::IsMouseReleased(int32_t button) { return ForgeTimeGUIBackend::IsMouseReleased(button); }
bool TimeGUI::IsMouseDoubleClicked(int32_t button) { return ForgeTimeGUIBackend::IsMouseDoubleClicked(button); }
float TimeGUI::GetContentWidth() { return ForgeTimeGUIBackend::GetContentWidth(); }
TEVector2 TimeGUI::GetAvailableRegion() { return ForgeTimeGUIBackend::GetAvailableRegion(); }
bool TimeGUI::WantCaptureMouse() { return ForgeTimeGUIBackend::WantCaptureMouse(); }
bool TimeGUI::WantCaptureKeyboard() { return ForgeTimeGUIBackend::WantCaptureKeyboard(); }
bool TimeGUI::WantTextInput() { return ForgeTimeGUIBackend::WantTextInput(); }
void TimeGUI::OnKeyEvent(uint16_t keyCode, bool pressed) { ForgeTimeGUIBackend::OnKeyEvent(keyCode, pressed); }
void TimeGUI::OnCharEvent(uint32_t codepoint) { ForgeTimeGUIBackend::OnCharEvent(codepoint); }
bool TimeGUI::WasKeyPressedThisFrame(uint16_t keyCode) { return ForgeTimeGUIBackend::WasKeyPressedThisFrame(keyCode); }
TEString TimeGUI::GetTextInputThisFrame() { return ForgeTimeGUIBackend::GetTextInputThisFrame(); }
bool TimeGUI::IsWindowHovered() { return ForgeTimeGUIBackend::IsWindowHovered(); }
bool TimeGUI::IsWindowHovered(const TEString &title) { return ForgeTimeGUIBackend::IsWindowHovered(title); }
bool TimeGUI::IsWindowFocused() { return ForgeTimeGUIBackend::IsWindowFocused(); }
bool TimeGUI::IsAnyItemHovered() { return ForgeTimeGUIBackend::IsAnyItemHovered(); }
bool TimeGUI::IsCurrentWindowInputAllowed() { return ForgeTimeGUIBackend::IsCurrentWindowInputAllowed(); }
bool TimeGUI::IsAnyModalOrPopupOpen() { return ForgeTimeGUIBackend::IsAnyModalOrPopupOpen(); }
void TimeGUI::SetKeyboardFocusWidget(uint64_t widgetId) { ForgeTimeGUIBackend::SetKeyboardFocusWidget(widgetId); }
uint64_t TimeGUI::GetKeyboardFocusWidget() { return ForgeTimeGUIBackend::GetKeyboardFocusWidget(); }
void TimeGUI::SetAuditPointer(const TEVector2 &pos, bool leftDown, bool rightDown, bool middleDown)
{
    ForgeTimeGUIBackend::SetAuditPointer(pos, leftDown, rightDown, middleDown);
}
void TimeGUI::ClearAuditPointer() { ForgeTimeGUIBackend::ClearAuditPointer(); }
UIRect TimeGUI::GetLastModalRect() { return ForgeTimeGUIBackend::GetLastModalRect(); }
UIRect TimeGUI::GetLastActiveWindowRect() { return ForgeTimeGUIBackend::GetLastActiveWindowRect(); }
void TimeGUI::SetFloatingWindowMinY(float minY) { ForgeTimeGUIBackend::SetFloatingWindowMinY(minY); }
TEVector2 TimeGUI::CalcTextSize(const TEString &text, float fontSize)
{
    return ForgeTimeGUIBackend::CalcTextSize(text, fontSize);
}

// Theme, Scale, IDs & Stacks
UITheme TimeGUI::GetTheme() { return ForgeTimeGUIBackend::GetTheme(); }
void TimeGUI::SetTheme(const UITheme &theme) { ForgeTimeGUIBackend::SetTheme(theme); }
void TimeGUI::PushTheme(const UITheme &theme) { ForgeTimeGUIBackend::PushTheme(theme); }
void TimeGUI::PopTheme() { ForgeTimeGUIBackend::PopTheme(); }

void TimeGUI::PushScale(float localScale) { ForgeTimeGUIBackend::PushScale(localScale); }
void TimeGUI::PopScale() { ForgeTimeGUIBackend::PopScale(); }
float TimeGUI::GetCurrentScale() { return ForgeTimeGUIBackend::GetCurrentScale(); }

void TimeGUI::PushID(const TEString &strId) { ForgeTimeGUIBackend::PushID(strId); }
void TimeGUI::PushID(int32_t intId) { ForgeTimeGUIBackend::PushID(intId); }
void TimeGUI::PopID() { ForgeTimeGUIBackend::PopID(); }
uint64_t TimeGUI::GetID(const TEString &strId) { return ForgeTimeGUIBackend::GetID(strId); }

void TimeGUI::BeginDisabled(bool disabled) { ForgeTimeGUIBackend::BeginDisabled(disabled); }
void TimeGUI::EndDisabled() { ForgeTimeGUIBackend::EndDisabled(); }
bool TimeGUI::IsDisabled() { return ForgeTimeGUIBackend::IsDisabled(); }

void TimeGUI::PushFont(UIFontHandle font) { ForgeTimeGUIBackend::PushFont(font); }
void TimeGUI::PopFont() { ForgeTimeGUIBackend::PopFont(); }
UIFontHandle TimeGUI::GetCurrentFont() { return ForgeTimeGUIBackend::GetCurrentFont(); }

void TimeGUI::SetDefaultLabelPlacement(UILabelPlacement placement)
{
    ForgeTimeGUIBackend::SetDefaultLabelPlacement(placement);
}
void TimeGUI::PushLabelPlacement(UILabelPlacement placement) { ForgeTimeGUIBackend::PushLabelPlacement(placement); }
void TimeGUI::PopLabelPlacement() { ForgeTimeGUIBackend::PopLabelPlacement(); }

void TimeGUI::SetContainerAlignment(UIAlign alignment) { ForgeTimeGUIBackend::SetContainerAlignment(alignment); }
void TimeGUI::BeginAlign(UIAlign alignment, float gap) { ForgeTimeGUIBackend::BeginAlign(alignment, gap); }
void TimeGUI::EndAlign() { ForgeTimeGUIBackend::EndAlign(); }
void TimeGUI::BeginCenter() { ForgeTimeGUIBackend::BeginCenter(); }
void TimeGUI::EndCenter() { ForgeTimeGUIBackend::EndCenter(); }

// Windows, Panels, Retained Panels, ScrollView & Layout
bool TimeGUI::BeginWindow(const TEString &title, float *posX, float *posY, float *width, float *height, bool *open,
                          UIWindowFlags flags)
{
    return ForgeTimeGUIBackend::BeginWindow(title, posX, posY, width, height, open, flags);
}
bool TimeGUI::BeginWindow(const TEString &title, const WindowConfig &cfg)
{
    return ForgeTimeGUIBackend::BeginWindow(title, cfg);
}
bool TimeGUI::BeginWindow(const TEString &title, bool *open, bool noTitleBar, const TEVector2 &pos,
                          const TEVector2 &size)
{
    WindowConfig cfg;
    cfg.Open = open;
    cfg.NoTitleBar = noTitleBar;
    cfg.Pos = pos;
    cfg.Size = size;
    return ForgeTimeGUIBackend::BeginWindow(title, cfg);
}
void TimeGUI::EndWindow() { ForgeTimeGUIBackend::EndWindow(); }

bool TimeGUI::IsWindowCollapsed(const TEString &title) { return ForgeTimeGUIBackend::IsWindowCollapsed(title); }
void TimeGUI::SetWindowCollapsed(const TEString &title, bool collapsed, float expandedH)
{
    ForgeTimeGUIBackend::SetWindowCollapsed(title, collapsed, expandedH);
}
float TimeGUI::GetWindowExpandedHeight(const TEString &title)
{
    return ForgeTimeGUIBackend::GetWindowExpandedHeight(title);
}

bool TimeGUI::BeginPanel(const TEString &title, const PanelConfig &cfg)
{
    return ForgeTimeGUIBackend::BeginPanel(title, cfg);
}
bool TimeGUI::BeginPanel(const TEString &title, UIDimension width, UIDimension height)
{
    return ForgeTimeGUIBackend::BeginPanel(title, width, height);
}
bool TimeGUI::BeginPanel(const TEString &title, const TEVector2 &size, bool border)
{
    return ForgeTimeGUIBackend::BeginPanel(title, size, border);
}
void TimeGUI::EndPanel() { ForgeTimeGUIBackend::EndPanel(); }

bool TimeGUI::BeginCard(const TEString &id, const CardConfig &cfg) { return ForgeTimeGUIBackend::BeginCard(id, cfg); }
float TimeGUI::EndCard(float *outHeight) { return ForgeTimeGUIBackend::EndCard(outHeight); }

bool TimeGUI::BeginRetainedPanel(const TEString &title, UIDimension width, UIDimension height,
                                 const UISignalID *signalIds, size_t signalCount)
{
    return ForgeTimeGUIBackend::BeginRetainedPanel(title, width, height, signalIds, signalCount);
}
void TimeGUI::EndRetainedPanel() { ForgeTimeGUIBackend::EndRetainedPanel(); }

UISignalID TimeGUI::RegisterSignal(const TEString &name) { return ForgeTimeGUIBackend::RegisterSignal(name); }
void TimeGUI::MarkSignalDirty(UISignalID signalId) { ForgeTimeGUIBackend::MarkSignalDirty(signalId); }

bool TimeGUI::BeginScrollView(const TEString &id, UIDimension width, UIDimension height, float *scrollY)
{
    return ForgeTimeGUIBackend::BeginScrollView(id, width, height, scrollY);
}
void TimeGUI::EndScrollView() { ForgeTimeGUIBackend::EndScrollView(); }
bool TimeGUI::BeginScrollView2D(const TEString &id, UIDimension width, UIDimension height, float *scrollX,
                                float *scrollY, float contentW, float contentH)
{
    return ForgeTimeGUIBackend::BeginScrollView2D(id, width, height, scrollX, scrollY, contentW, contentH);
}
void TimeGUI::EndScrollView2D() { ForgeTimeGUIBackend::EndScrollView2D(); }

void TimeGUI::BeginRow(float gap, float height, UIAlign align, UIRowFlags flags)
{
    ForgeTimeGUIBackend::BeginRow(gap, height, align, flags);
}
void TimeGUI::EndRow() { ForgeTimeGUIBackend::EndRow(); }
float TimeGUI::GetRemainingRowWidth() { return ForgeTimeGUIBackend::GetRemainingRowWidth(); }
void TimeGUI::BeginOverlay(const TEVector2 &pos, float width, float gap, bool isRow)
{
    ForgeTimeGUIBackend::BeginOverlay(pos, width, gap, isRow);
}
void TimeGUI::EndOverlay() { ForgeTimeGUIBackend::EndOverlay(); }
void TimeGUI::BeginChromeRegion(const TEString &id, const UIRect &bounds)
{
    ForgeTimeGUIBackend::BeginChromeRegion(id, bounds);
}
void TimeGUI::EndChromeRegion() { ForgeTimeGUIBackend::EndChromeRegion(); }
void TimeGUI::BeginColumn(float gap) { ForgeTimeGUIBackend::BeginColumn(gap); }
void TimeGUI::EndColumn() { ForgeTimeGUIBackend::EndColumn(); }
void TimeGUI::FlexSpacer(float minSize) { ForgeTimeGUIBackend::FlexSpacer(minSize); }
void TimeGUI::Spacer(float size) { ForgeTimeGUIBackend::Spacer(TEVector2(size, size)); }
void TimeGUI::Spacer(const TEVector2 &size) { ForgeTimeGUIBackend::Spacer(size); }
void TimeGUI::Separator() { ForgeTimeGUIBackend::Separator(); }
void TimeGUI::Spacing(float pixels) { ForgeTimeGUIBackend::Spacing(pixels); }
bool TimeGUI::Splitter(const TEString &id, const UIRect &parentBounds, float *ratio, UISplitDir dir, float minRatio,
                       float maxRatio)
{
    return ForgeTimeGUIBackend::Splitter(id, parentBounds, ratio, dir, minRatio, maxRatio);
}

// Docking & Layout Persistence
uint32_t TimeGUI::DockSpace(uint32_t id, const TEVector2 &size, const TEVector2 &origin)
{
    return ForgeTimeGUIBackend::DockSpace(id, size, origin);
}
uint32_t TimeGUI::DockSpace(const TEString &name, const TEVector2 &size, const TEVector2 &origin)
{
    return ForgeTimeGUIBackend::DockSpace(name, size, origin);
}
void TimeGUI::DockBuilderRemoveNode(uint32_t nodeId) { ForgeTimeGUIBackend::DockBuilderRemoveNode(nodeId); }
void TimeGUI::DockBuilderAddNode(uint32_t nodeId) { ForgeTimeGUIBackend::DockBuilderAddNode(nodeId); }
void TimeGUI::DockBuilderSetNodeSize(uint32_t nodeId, const TEVector2 &size)
{
    ForgeTimeGUIBackend::DockBuilderSetNodeSize(nodeId, size);
}
uint32_t TimeGUI::DockBuilderSplitNode(uint32_t nodeId, UISplitDir dir, float sizeRatio, uint32_t *outIdAtDir,
                                       uint32_t *outIdOpposite)
{
    return ForgeTimeGUIBackend::DockBuilderSplitNode(nodeId, dir, sizeRatio, outIdAtDir, outIdOpposite);
}
void TimeGUI::DockBuilderDockWindow(const TEString &windowName, uint32_t nodeId)
{
    ForgeTimeGUIBackend::DockBuilderDockWindow(windowName, nodeId);
}
void TimeGUI::DockBuilderFinish(uint32_t nodeId) { ForgeTimeGUIBackend::DockBuilderFinish(nodeId); }
UIRect TimeGUI::GetDockNodeRect(uint32_t nodeId) { return ForgeTimeGUIBackend::GetDockNodeRect(nodeId); }
uint32_t TimeGUI::GetActiveDockSpaceId() { return ForgeTimeGUIBackend::GetActiveDockSpaceId(); }
uint32_t TimeGUI::DockFindLeafAt(uint32_t rootId, const TEVector2 &pos, UIDockZone *outZone)
{
    return ForgeTimeGUIBackend::DockFindLeafAt(rootId, pos, outZone);
}
UIDockZone TimeGUI::HitTestDockCompass(uint32_t nodeId, const TEVector2 &pos)
{
    return ForgeTimeGUIBackend::HitTestDockCompass(nodeId, pos);
}
UIDockZone TimeGUI::HitTestDockDropZone(uint32_t nodeId, const TEVector2 &pos)
{
    return ForgeTimeGUIBackend::HitTestDockDropZone(nodeId, pos);
}
void TimeGUI::SetDockWindowFlags(const TEString &windowName, UIWindowFlags flags)
{
    ForgeTimeGUIBackend::SetDockWindowFlags(windowName, flags);
}
UIWindowFlags TimeGUI::GetDockWindowFlags(const TEString &windowName)
{
    return ForgeTimeGUIBackend::GetDockWindowFlags(windowName);
}
size_t TimeGUI::GetDockNodeWindowCount(uint32_t nodeId) { return ForgeTimeGUIBackend::GetDockNodeWindowCount(nodeId); }
bool TimeGUI::DrawDockNodeTabBar(uint32_t nodeId, int32_t *activeTabIdx, TEString *outUndockedName,
                                 TEString *outClosedName)
{
    return ForgeTimeGUIBackend::DrawDockNodeTabBar(nodeId, activeTabIdx, outUndockedName, outClosedName);
}
bool TimeGUI::ReorderDockNodeTab(uint32_t nodeId, size_t fromIdx, size_t toIdx)
{
    return ForgeTimeGUIBackend::ReorderDockNodeTab(nodeId, fromIdx, toIdx);
}
void TimeGUI::DrawDockCompassForRect(const UIRect &bounds, UIDockZone activeZone, bool isTabHeader)
{
    ForgeTimeGUIBackend::DrawDockCompassForRect(bounds, activeZone, isTabHeader);
}
void TimeGUI::RegisterFloatingWindow(const TEString &windowName, const UIRect &bounds)
{
    ForgeTimeGUIBackend::RegisterFloatingWindow(windowName, bounds);
}
bool TimeGUI::FindFloatingWindowDropTarget(const TEString &draggedName, const TEVector2 &pos, TEString *outTargetName,
                                           UIDockZone *outZone, UIRect *outTargetBounds)
{
    return ForgeTimeGUIBackend::FindFloatingWindowDropTarget(draggedName, pos, outTargetName, outZone, outTargetBounds);
}
uint32_t TimeGUI::DockWindowAt(const TEString &windowName, uint32_t targetNodeId, UIDockZone zone, float splitRatio)
{
    return ForgeTimeGUIBackend::DockWindowAt(windowName, targetNodeId, zone, splitRatio);
}
uint32_t TimeGUI::DockFloatingWindowOnto(const TEString &windowName, const TEString &targetFloatingName,
                                         UIDockZone zone, float splitRatio)
{
    return ForgeTimeGUIBackend::DockFloatingWindowOnto(windowName, targetFloatingName, zone, splitRatio);
}
bool TimeGUI::UndockWindow(const TEString &windowName) { return ForgeTimeGUIBackend::UndockWindow(windowName); }
uint32_t TimeGUI::GetWindowDockNode(const TEString &windowName)
{
    return ForgeTimeGUIBackend::GetWindowDockNode(windowName);
}
bool TimeGUI::ActivateDockedWindowTab(const TEString &windowName)
{
    return ForgeTimeGUIBackend::ActivateDockedWindowTab(windowName);
}
void TimeGUI::CollapseEmptyDockNodes(uint32_t rootId) { ForgeTimeGUIBackend::CollapseEmptyDockNodes(rootId); }
void TimeGUI::RegisterWindowRect(const TEString &windowName, const UIRect &rect)
{
    ForgeTimeGUIBackend::RegisterWindowRect(windowName, rect);
}
bool TimeGUI::GetSavedWindowRect(const TEString &windowName, UIRect &outRect)
{
    return ForgeTimeGUIBackend::GetSavedWindowRect(windowName, outRect);
}
void TimeGUI::ClearSavedLayout() { ForgeTimeGUIBackend::ClearSavedLayout(); }
void TimeGUI::SetLayoutDebugOverlay(bool enabled) { ForgeTimeGUIBackend::SetLayoutDebugOverlay(enabled); }
bool TimeGUI::SaveIniSettingsToDisk(const TEString &filename)
{
    return ForgeTimeGUIBackend::SaveIniSettingsToDisk(filename);
}
bool TimeGUI::LoadIniSettingsFromDisk(const TEString &filename)
{
    return ForgeTimeGUIBackend::LoadIniSettingsFromDisk(filename);
}

// Multi-Window / Multi-Monitor Viewports
UIViewportID TimeGUI::CreateSecondaryViewport(const UIViewportDesc &desc, const TEVector2 &dpiScale)
{
    return ForgeTimeGUIBackend::CreateSecondaryViewport(desc, dpiScale);
}
bool TimeGUI::DestroySecondaryViewport(UIViewportID id) { return ForgeTimeGUIBackend::DestroySecondaryViewport(id); }
void TimeGUI::DestroyAllSecondaryViewports() { ForgeTimeGUIBackend::DestroyAllSecondaryViewports(); }
bool TimeGUI::SyncViewportGeometry(UIViewportID id, const TEVector2 &screenPos, const TEVector2 &size,
                                   const TEVector2 &dpiScale)
{
    return ForgeTimeGUIBackend::SyncViewportGeometry(id, screenPos, size, dpiScale);
}
bool TimeGUI::UpdateMonitorDPI(UIViewportID id, const TEVector2 &dpiScale)
{
    return ForgeTimeGUIBackend::UpdateMonitorDPI(id, dpiScale);
}
UIViewportID TimeGUI::FindViewportAtScreenPos(const TEVector2 &screenPos, UIViewportID ignoreId)
{
    return ForgeTimeGUIBackend::FindViewportAtScreenPos(screenPos, ignoreId);
}
TEVector2 TimeGUI::ScreenToLocal(UIViewportID id, const TEVector2 &screenPos)
{
    return ForgeTimeGUIBackend::ScreenToLocal(id, screenPos);
}
TEVector2 TimeGUI::LocalToScreen(UIViewportID id, const TEVector2 &localPos)
{
    return ForgeTimeGUIBackend::LocalToScreen(id, localPos);
}
size_t TimeGUI::GetActiveViewportCount() { return ForgeTimeGUIBackend::GetActiveViewportCount(); }
void TimeGUI::SetWindowPinnedToMainViewport(const TEString &title, bool pinned)
{
    ForgeTimeGUIBackend::SetWindowPinnedToMainViewport(title, pinned);
}
bool TimeGUI::IsWindowPinnedToMainViewport(const TEString &title)
{
    return ForgeTimeGUIBackend::IsWindowPinnedToMainViewport(title);
}
UIViewportID TimeGUI::TearOffWindowToViewport(const TEString &title, const TEVector2 &screenPos, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::TearOffWindowToViewport(title, screenPos, size);
}
void TimeGUI::SetSecondaryViewportCloseCallback(TEFunction<bool(UIViewportID id, const TEString &title)> fn)
{
    ForgeTimeGUIBackend::SetSecondaryViewportCloseCallback(TEMove(fn));
}
void TimeGUI::PollSecondaryViewportEvents() { ForgeTimeGUIBackend::PollSecondaryViewportEvents(); }
void TimeGUI::RenderSecondaryViewports() { ForgeTimeGUIBackend::RenderSecondaryViewports(); }
bool TimeGUI::MinimizeViewport(UIViewportID id) { return ForgeTimeGUIBackend::MinimizeViewport(id); }
bool TimeGUI::ToggleMaximizeViewport(UIViewportID id) { return ForgeTimeGUIBackend::ToggleMaximizeViewport(id); }
bool TimeGUI::IsViewportMaximized(UIViewportID id) { return ForgeTimeGUIBackend::IsViewportMaximized(id); }
bool TimeGUI::SetViewportFullscreen(UIViewportID id, bool fullscreen)
{
    return ForgeTimeGUIBackend::SetViewportFullscreen(id, fullscreen);
}
bool TimeGUI::IsViewportFullscreen(UIViewportID id) { return ForgeTimeGUIBackend::IsViewportFullscreen(id); }
int32_t TimeGUI::GetViewportMonitorIndex(UIViewportID id) { return ForgeTimeGUIBackend::GetViewportMonitorIndex(id); }
TEArray<UIMonitorInfo> TimeGUI::GetConnectedMonitors() { return ForgeTimeGUIBackend::GetConnectedMonitors(); }
UIRect TimeGUI::ClampRectToMonitors(const UIRect &rect, const TEArray<UIMonitorInfo> &monitors)
{
    return ForgeTimeGUIBackend::ClampRectToMonitors(rect, monitors);
}

// Menus, Popups, Tooltips & Modals
bool TimeGUI::BeginMenuBar() { return ForgeTimeGUIBackend::BeginMenuBar(); }
void TimeGUI::EndMenuBar() { ForgeTimeGUIBackend::EndMenuBar(); }
bool TimeGUI::BeginMenu(const TEString &label, bool enabled) { return ForgeTimeGUIBackend::BeginMenu(label, enabled); }
void TimeGUI::EndMenu() { ForgeTimeGUIBackend::EndMenu(); }
bool TimeGUI::MenuItem(const TEString &label, const TEString &shortcut, bool selected, bool enabled)
{
    return ForgeTimeGUIBackend::MenuItem(label, shortcut, selected, enabled);
}
bool TimeGUI::MenuItem(const TEString &label, const TEString &shortcut, bool *selected, bool enabled)
{
    return ForgeTimeGUIBackend::MenuItem(label, shortcut, selected, enabled);
}

void TimeGUI::OpenPopup(const TEString &strId) { ForgeTimeGUIBackend::OpenPopup(strId); }
bool TimeGUI::IsPopupOpen(const TEString &strId) { return ForgeTimeGUIBackend::IsPopupOpen(strId); }
bool TimeGUI::BeginPopup(const TEString &strId) { return ForgeTimeGUIBackend::BeginPopup(strId); }
bool TimeGUI::BeginPopupContextWindow(const TEString &strId, int32_t mouseButton)
{
    return ForgeTimeGUIBackend::BeginPopupContextWindow(strId, mouseButton);
}
bool TimeGUI::BeginPopupContextItem(const TEString &strId, int32_t mouseButton)
{
    return ForgeTimeGUIBackend::BeginPopupContextItem(strId, mouseButton);
}
void TimeGUI::EndPopup() { ForgeTimeGUIBackend::EndPopup(); }
void TimeGUI::CloseCurrentPopup() { ForgeTimeGUIBackend::CloseCurrentPopup(); }
void TimeGUI::OpenSizedPopup(const TEString &strId, const TEVector2 &pos)
{
    ForgeTimeGUIBackend::OpenSizedPopup(strId, pos);
}
bool TimeGUI::BeginSizedPopup(const TEString &strId, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::BeginSizedPopup(strId, size);
}
void TimeGUI::EndSizedPopup() { ForgeTimeGUIBackend::EndSizedPopup(); }
void TimeGUI::CloseSizedPopup(const TEString &strId) { ForgeTimeGUIBackend::CloseSizedPopup(strId); }

bool TimeGUI::BeginTooltip() { return ForgeTimeGUIBackend::BeginTooltip(); }
void TimeGUI::EndTooltip() { ForgeTimeGUIBackend::EndTooltip(); }
void TimeGUI::SetTooltip(const TEString &text) { ForgeTimeGUIBackend::SetTooltip(text); }
void TimeGUI::Tooltip(const TEString &text)
{
    if (IsItemHovered())
        SetTooltip(text);
}

bool TimeGUI::BeginModalDialog(const TEString &title, bool *isOpen, UIDimension width, UIDimension height)
{
    return ForgeTimeGUIBackend::BeginModalDialog(title, isOpen, width, height);
}
void TimeGUI::EndModalDialog() { ForgeTimeGUIBackend::EndModalDialog(); }
bool TimeGUI::BeginModal(const TEString &title, bool *isOpen, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::BeginModalDialog(title, isOpen, UIDimension::Px(size.x), UIDimension::Px(size.y));
}
void TimeGUI::EndModal() { ForgeTimeGUIBackend::EndModalDialog(); }

// Tabs, Trees & Tables
bool TimeGUI::BeginTabBar(const TEString &id) { return ForgeTimeGUIBackend::BeginTabBar(id); }
bool TimeGUI::BeginTabItem(const TEString &label, bool *open) { return ForgeTimeGUIBackend::BeginTabItem(label, open); }
void TimeGUI::EndTabItem() { ForgeTimeGUIBackend::EndTabItem(); }
void TimeGUI::EndTabBar() { ForgeTimeGUIBackend::EndTabBar(); }
void TimeGUI::SetTabBarActiveIndex(const TEString &tabBarId, int32_t index)
{
    ForgeTimeGUIBackend::SetTabBarActiveIndex(tabBarId, index);
}
bool TimeGUI::TabBar(const TEString &id, const TEArray<TEString> &tabNames, int32_t *selectedTab)
{
    return ForgeTimeGUIBackend::TabBar(id, tabNames, selectedTab);
}

bool TimeGUI::CollapsingHeader(const TEString &label, bool defaultOpen)
{
    return ForgeTimeGUIBackend::CollapsingHeader(label, defaultOpen);
}
bool TimeGUI::CollapsingHeader(const TEString &label, bool *isExpanded)
{
    return ForgeTimeGUIBackend::CollapsingHeader(label, isExpanded);
}
void TimeGUI::SetNextItemOpen(bool isOpen) { ForgeTimeGUIBackend::SetNextItemOpen(isOpen); }
bool TimeGUI::TreeNodeEx(const TEString &label, bool defaultOpen, bool isLeaf)
{
    return ForgeTimeGUIBackend::TreeNodeEx(label, defaultOpen, isLeaf);
}
bool TimeGUI::TreeNode(const TEString &label, bool defaultOpen, bool selected, bool leaf)
{
    return ForgeTimeGUIBackend::TreeNode(label, defaultOpen, selected, leaf);
}
void TimeGUI::TreePop() { ForgeTimeGUIBackend::TreePop(); }

bool TimeGUI::BeginTable(const TEString &id, int32_t columnCount, float outerWidth)
{
    return ForgeTimeGUIBackend::BeginTable(id, columnCount, outerWidth);
}
bool TimeGUI::BeginTable(const TEString &id, const TableConfig &cfg)
{
    return ForgeTimeGUIBackend::BeginTable(id, cfg.ColumnCount, cfg.OuterWidth);
}
void TimeGUI::TableSetupColumn(const TEString &label, float initWidthOrWeight)
{
    ForgeTimeGUIBackend::TableSetupColumn(label, initWidthOrWeight);
}
void TimeGUI::TableHeadersRow() { ForgeTimeGUIBackend::TableHeadersRow(); }
void TimeGUI::TableNextRow(float minRowHeight) { ForgeTimeGUIBackend::TableNextRow(minRowHeight); }
bool TimeGUI::TableNextColumn() { return ForgeTimeGUIBackend::TableNextColumn(); }
void TimeGUI::EndTable() { ForgeTimeGUIBackend::EndTable(); }

// Widgets
void TimeGUI::Label(const TEString &text, float fontSize, const TEColor &color)
{
    ForgeTimeGUIBackend::Label(text, fontSize, color);
}
void TimeGUI::Text(const TEString &text) { ForgeTimeGUIBackend::Text(text); }
void TimeGUI::TextColored(const TEColor &color, const TEString &text) { ForgeTimeGUIBackend::TextColored(color, text); }
void TimeGUI::TextDisabled(const TEString &text) { ForgeTimeGUIBackend::TextDisabled(text); }
void TimeGUI::TextMuted(const TEString &text) { ForgeTimeGUIBackend::TextMuted(text); }
void TimeGUI::TextWrapped(const TEString &text, float maxWidth) { ForgeTimeGUIBackend::TextWrapped(text, maxWidth); }

bool TimeGUI::Button(const TEString &label, const ButtonConfig &cfg) { return ForgeTimeGUIBackend::Button(label, cfg); }
bool TimeGUI::Button(const TEString &label, UIDimension width, UIDimension height)
{
    return ForgeTimeGUIBackend::Button(label, width, height);
}
bool TimeGUI::Button(const TEString &label, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::Button(label, size.x > 0.0f ? UIDimension::Px(size.x) : UIDimension::Fit(),
                                       size.y > 0.0f ? UIDimension::Px(size.y) : UIDimension::Fit());
}
bool TimeGUI::InvisibleButton(const TEString &id, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::InvisibleButton(id, size);
}
bool TimeGUI::ImageButton(const TEString &id, UITextureID texture, const TEVector2 &size, const TEVector2 &uv0,
                          const TEVector2 &uv1)
{
    return ForgeTimeGUIBackend::ImageButton(id, texture, size, uv0, uv1);
}
void TimeGUI::Image(UITextureID texture, const TEVector2 &size, const TEVector2 &uv0, const TEVector2 &uv1,
                    const TEColor &tint)
{
    ForgeTimeGUIBackend::Image(texture, size, uv0, uv1, tint);
}

bool TimeGUI::Checkbox(const TEString &label, bool *value) { return ForgeTimeGUIBackend::Checkbox(label, value); }
bool TimeGUI::ToggleSwitch(const TEString &label, bool *value, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::ToggleSwitch(label, value, size);
}
bool TimeGUI::RadioButton(const TEString &label, bool active)
{
    return ForgeTimeGUIBackend::RadioButton(label, active);
}
bool TimeGUI::RadioButton(const TEString &label, int32_t *value, int32_t buttonValue)
{
    return ForgeTimeGUIBackend::RadioButton(label, value, buttonValue);
}
bool TimeGUI::Selectable(const TEString &label, bool selected, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::Selectable(label, selected, size);
}
bool TimeGUI::Selectable(const TEString &label, bool *selected, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::Selectable(label, selected, size);
}

bool TimeGUI::SliderFloat(const TEString &label, float *value, const SliderConfig &cfg)
{
    return ForgeTimeGUIBackend::SliderFloat(label, value, cfg);
}
bool TimeGUI::SliderFloat(const TEString &label, float *value, float minVal, float maxVal, UIDimension width)
{
    return ForgeTimeGUIBackend::SliderFloat(label, value, minVal, maxVal, width, nullptr);
}
bool TimeGUI::SliderFloat(const TEString &label, float *value, float minVal, float maxVal, const char *format)
{
    return ForgeTimeGUIBackend::SliderFloat(label, value, minVal, maxVal, UIDimension::Grow(), format);
}
bool TimeGUI::SliderInt(const TEString &label, int32_t *value, const SliderConfig &cfg)
{
    return ForgeTimeGUIBackend::SliderInt(label, value, cfg);
}
bool TimeGUI::SliderInt(const TEString &label, int32_t *value, int32_t minVal, int32_t maxVal, UIDimension width)
{
    return ForgeTimeGUIBackend::SliderInt(label, value, minVal, maxVal, width);
}

bool TimeGUI::DragFloat(const TEString &label, float *value, float speed, float minVal, float maxVal)
{
    return ForgeTimeGUIBackend::DragFloat(label, value, speed, minVal, maxVal, "%.2f");
}
bool TimeGUI::DragFloat(const TEString &label, float *value, const DragConfig &cfg)
{
    const bool changed = ForgeTimeGUIBackend::DragFloat(label, value, cfg.Speed, cfg.Min, cfg.Max, cfg.Format);
    if (!cfg.Tooltip.IsEmpty() && IsItemHovered())
        SetTooltip(cfg.Tooltip);
    return changed;
}
bool TimeGUI::DragFloat2(const TEString &label, float values[2], float speed, float minVal, float maxVal)
{
    return ForgeTimeGUIBackend::DragFloat2(label, values, speed, minVal, maxVal);
}
bool TimeGUI::DragFloat2(const TEString &label, TEVector2 &value, float speed, float minVal, float maxVal)
{
    float v[2] = {value.x, value.y};
    if (ForgeTimeGUIBackend::DragFloat2(label, v, speed, minVal, maxVal))
    {
        value.x = v[0];
        value.y = v[1];
        return true;
    }
    return false;
}
bool TimeGUI::DragFloat3(const TEString &label, float values[3], float speed, float minVal, float maxVal)
{
    return ForgeTimeGUIBackend::DragFloat3(label, values, speed, minVal, maxVal);
}
bool TimeGUI::DragFloat4(const TEString &label, float values[4], float speed, float minVal, float maxVal)
{
    return ForgeTimeGUIBackend::DragFloat4(label, values, speed, minVal, maxVal);
}
bool TimeGUI::DragInt(const TEString &label, int32_t *value, float speed, int32_t minVal, int32_t maxVal)
{
    return ForgeTimeGUIBackend::DragInt(label, value, speed, minVal, maxVal);
}

bool TimeGUI::InputInt(const TEString &label, int32_t *value, int32_t step, int32_t stepFast)
{
    return ForgeTimeGUIBackend::InputInt(label, value, step, stepFast);
}
bool TimeGUI::InputText(const TEString &label, TEString &value, const InputConfig &cfg)
{
    bool changed = false;
    if (cfg.Multiline)
        changed = ForgeTimeGUIBackend::InputTextMultiline(label, value, cfg.MultilineSize);
    else if (!cfg.Hint.IsEmpty())
        changed = ForgeTimeGUIBackend::InputTextWithHint(label, cfg.Hint, value, cfg.Width);
    else
        changed = ForgeTimeGUIBackend::InputText(label, value, cfg.Width);
    if (!cfg.Tooltip.IsEmpty() && IsItemHovered())
        SetTooltip(cfg.Tooltip);
    return changed;
}
bool TimeGUI::InputText(const TEString &label, TEString &value, UIDimension width)
{
    return ForgeTimeGUIBackend::InputText(label, value, width);
}
bool TimeGUI::InputText(const TEString &label, TEString &value, const char *hint)
{
    if (hint && hint[0] != '\0')
        return ForgeTimeGUIBackend::InputTextWithHint(label, TEString(hint), value, UIDimension::Grow());
    return ForgeTimeGUIBackend::InputText(label, value, UIDimension::Grow());
}
bool TimeGUI::InputTextWithHint(const TEString &label, const TEString &hint, TEString &value, UIDimension width)
{
    return ForgeTimeGUIBackend::InputTextWithHint(label, hint, value, width);
}
bool TimeGUI::InputTextMultiline(const TEString &label, TEString &value, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::InputTextMultiline(label, value, size);
}

bool TimeGUI::BeginCombo(const TEString &label, const TEString &previewValue, UIDimension width)
{
    return ForgeTimeGUIBackend::BeginCombo(label, previewValue, width);
}
void TimeGUI::EndCombo() { ForgeTimeGUIBackend::EndCombo(); }
bool TimeGUI::Combo(const TEString &label, int32_t *currentItem, const TEArray<TEString> &items, UIDimension width)
{
    return ForgeTimeGUIBackend::Combo(label, currentItem, items, width);
}
bool TimeGUI::Dropdown(const TEString &label, int32_t &currentItem, const TEArray<TEString> &items,
                       const ComboConfig &cfg)
{
    const bool changed = ForgeTimeGUIBackend::Combo(label, &currentItem, items, cfg.Width);
    if (!cfg.Tooltip.IsEmpty() && IsItemHovered())
        SetTooltip(cfg.Tooltip);
    return changed;
}

bool TimeGUI::ColorPicker(const TEString &label, TEColor &color, UIDimension width)
{
    return ForgeTimeGUIBackend::ColorPicker(label, color, width);
}
bool TimeGUI::ColorEdit4(const TEString &label, TEColor &color)
{
    return ForgeTimeGUIBackend::ColorEdit4(label, color);
}
bool TimeGUI::ColorButton(const TEString &descId, const TEColor &color, const TEVector2 &size)
{
    return ForgeTimeGUIBackend::ColorButton(descId, color, size);
}
void TimeGUI::ProgressBar(float fraction, UIDimension width, UIDimension height)
{
    ForgeTimeGUIBackend::ProgressBar(fraction, width, height);
}

// Ergonomic Property Helpers
bool TimeGUI::PropertyBool(const TEString &label, bool &value) { return ToggleSwitch(label, &value); }
bool TimeGUI::PropertyInt(const TEString &label, int32_t &value, int32_t minVal, int32_t maxVal)
{
    return DragInt(label, &value, 1.0f, minVal, maxVal);
}
bool TimeGUI::PropertyFloat(const TEString &label, float &value, const SliderConfig &cfg)
{
    if (cfg.Max > cfg.Min)
        return SliderFloat(label, &value, cfg);
    return DragFloat(label, &value, 0.1f, cfg.Min, cfg.Max);
}
bool TimeGUI::PropertyString(const TEString &label, TEString &value, const InputConfig &cfg)
{
    return InputText(label, value, cfg);
}
bool TimeGUI::PropertyVec2(const TEString &label, TEVector2 &value, float speed)
{
    return DragFloat2(label, value, speed);
}
bool TimeGUI::PropertyVec3(const TEString &label, TEVector &value, float speed)
{
    float v[3] = {value.x, value.y, value.z};
    if (DragFloat3(label, v, speed))
    {
        value.x = v[0];
        value.y = v[1];
        value.z = v[2];
        return true;
    }
    return false;
}
bool TimeGUI::PropertyVec4(const TEString &label, TEVector4 &value, float speed)
{
    float v[4] = {value.x, value.y, value.z, value.w};
    if (DragFloat4(label, v, speed))
    {
        value.x = v[0];
        value.y = v[1];
        value.z = v[2];
        value.w = v[3];
        return true;
    }
    return false;
}
bool TimeGUI::PropertyColor(const TEString &label, TEColor &value) { return ColorEdit4(label, value); }

// Drag & Drop
bool TimeGUI::BeginDragDropSource() { return ForgeTimeGUIBackend::BeginDragDropSource(); }
bool TimeGUI::SetDragDropPayload(const TEString &type, const void *data, size_t size)
{
    return ForgeTimeGUIBackend::SetDragDropPayload(type, data, size);
}
void TimeGUI::EndDragDropSource() { ForgeTimeGUIBackend::EndDragDropSource(); }
bool TimeGUI::BeginDragDropTarget() { return ForgeTimeGUIBackend::BeginDragDropTarget(); }
UIDragDropPayload TimeGUI::AcceptDragDropPayload(const TEString &type)
{
    return ForgeTimeGUIBackend::AcceptDragDropPayload(type);
}
void TimeGUI::EndDragDropTarget() { ForgeTimeGUIBackend::EndDragDropTarget(); }
UIDragDropPayload TimeGUI::GetDragDropPayload() { return ForgeTimeGUIBackend::GetDragDropPayload(); }

// Item Queries, Animations & DrawList
bool TimeGUI::IsItemHovered() { return ForgeTimeGUIBackend::IsItemHovered(); }
bool TimeGUI::IsItemActive() { return ForgeTimeGUIBackend::IsItemActive(); }
bool TimeGUI::IsItemFocused() { return ForgeTimeGUIBackend::IsItemFocused(); }
bool TimeGUI::IsItemClicked(int32_t button) { return ForgeTimeGUIBackend::IsItemClicked(button); }
bool TimeGUI::IsItemDeactivatedAfterEdit() { return ForgeTimeGUIBackend::IsItemDeactivatedAfterEdit(); }
UIRect TimeGUI::GetItemRect() { return ForgeTimeGUIBackend::GetItemRect(); }
void TimeGUI::SetKeyboardFocusHere(int32_t offset) { ForgeTimeGUIBackend::SetKeyboardFocusHere(offset); }
bool TimeGUI::IsItemNavFocused() { return ForgeTimeGUIBackend::IsItemNavFocused(); }
void TimeGUI::DrawFocusRing(const UIRect &bounds, float cornerRadius)
{
    ForgeTimeGUIBackend::DrawFocusRing(bounds, cornerRadius);
}

float TimeGUI::AnimateFloat(const TEString &id, float target, float speed)
{
    return ForgeTimeGUIBackend::AnimateFloat(id, target, speed);
}
float TimeGUI::SpringFloat(const TEString &id, float target, float stiffness, float damping)
{
    return ForgeTimeGUIBackend::SpringFloat(id, target, stiffness, damping);
}
TEColor TimeGUI::AnimateColor(const TEString &id, const TEColor &target, float speed)
{
    return ForgeTimeGUIBackend::AnimateColor(id, target, speed);
}

UIDrawList TimeGUI::GetWindowDrawList() { return ForgeTimeGUIBackend::GetDrawList(); }
UIDrawList TimeGUI::GetDrawList() { return ForgeTimeGUIBackend::GetDrawList(); }

// Textures
UITextureID TimeGUI::CreateTexture(uint32_t width, uint32_t height, const void *pixels, bool isRGBA)
{
    return ForgeTimeGUIBackend::CreateTexture(width, height, pixels, isRGBA);
}
void TimeGUI::UpdateTexture(UITextureID texture, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                            const void *pixels)
{
    ForgeTimeGUIBackend::UpdateTexture(texture, x, y, width, height, pixels);
}
void TimeGUI::DestroyTexture(UITextureID texture) { ForgeTimeGUIBackend::DestroyTexture(texture); }
