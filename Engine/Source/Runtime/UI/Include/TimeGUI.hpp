#pragma once
#include "PreRequisites.h"
#include "TimeUITypes.hpp"
#include "TimeUIConfigs.hpp"

/// Flat Editor/Tooling UI API backed directly by native ForgeUI v0.1.2.
/// Zero namespaces, zero vendor types, zero legacy bypass stacks.
class TE_API TimeGUI
{
public:
    // -------------------------------------------------------------------------
    // Lifecycle & Frame
    // -------------------------------------------------------------------------
    static bool Init(void *nativeWindow);
    static void Shutdown();
    static bool InitRenderBackend();
    static void ShutdownRenderBackend();
    static void BindThreadContext();
    static void PrepareFrame();
    static void BeginFrame(uint32_t width, uint32_t height);
    static void *EndFrame(uint32_t width, uint32_t height);
    static void RenderDrawData(void *drawData);

    static bool HasPendingFrameWork();
    static void MarkFramePresented();
    static void RequestRedraw();
    static void SetDisplayScale(float scaleX, float scaleY);
    static void SetDeltaTime(float deltaSeconds);
    static void SyncOSCursor();

    // -------------------------------------------------------------------------
    // Input & Queries
    // -------------------------------------------------------------------------
    static float GetDeltaTime();
    static TEVector2 GetDisplaySize();
    static TEVector2 GetMousePos();
    static TEVector2 GetMouseDelta();
    static float GetMouseWheel();
    static float GetMouseWheelX();
    static TEVector2 GetMouseWheelDelta();
    static bool IsMouseDown(int32_t button = 0);
    static bool IsMouseClicked(int32_t button = 0);
    static bool IsMouseReleased(int32_t button = 0);
    static bool IsMouseDoubleClicked(int32_t button = 0);
    static float GetContentWidth();
    static TEVector2 GetAvailableRegion();
    static bool WantCaptureMouse();
    static bool WantCaptureKeyboard();
    static bool WantTextInput();
    static void OnKeyEvent(uint16_t keyCode, bool pressed);
    static void OnCharEvent(uint32_t codepoint);
    static bool WasKeyPressedThisFrame(uint16_t keyCode);
    static TEString GetTextInputThisFrame();
    static bool IsWindowHovered();
    static bool IsWindowHovered(const TEString &title);
    static bool IsWindowFocused();
    static bool IsAnyItemHovered();
    static bool IsCurrentWindowInputAllowed();
    static bool IsAnyModalOrPopupOpen();
    static void SetKeyboardFocusWidget(uint64_t widgetId);
    static uint64_t GetKeyboardFocusWidget();
    static void SetAuditPointer(const TEVector2 &pos, bool leftDown = false, bool rightDown = false,
                                bool middleDown = false);
    static void ClearAuditPointer();
    static UIRect GetLastModalRect();
    static UIRect GetLastActiveWindowRect();
    static void SetFloatingWindowMinY(float minY);
    static TEVector2 CalcTextSize(const TEString &text, float fontSize = 14.0f);

    // -------------------------------------------------------------------------
    // Theme, Nested Scale, IDs & Stacks
    // -------------------------------------------------------------------------
    static UITheme GetTheme();
    static void SetTheme(const UITheme &theme);
    static void PushTheme(const UITheme &theme);
    static void PopTheme();

    static void PushScale(float localScale);
    static void PopScale();
    static float GetCurrentScale();

    static void PushID(const TEString &strId);
    static void PushID(int32_t intId);
    static void PopID();
    static uint64_t GetID(const TEString &strId);

    static void BeginDisabled(bool disabled = true);
    static void EndDisabled();
    static bool IsDisabled();

    static void PushFont(UIFontHandle font);
    static void PopFont();
    static UIFontHandle GetCurrentFont();

    static void SetDefaultLabelPlacement(UILabelPlacement placement);
    static void PushLabelPlacement(UILabelPlacement placement);
    static void PopLabelPlacement();

    static void SetContainerAlignment(UIAlign alignment);
    static void BeginAlign(UIAlign alignment, float gap = -1.0f);
    static void EndAlign();
    static void BeginCenter();
    static void EndCenter();

    // -------------------------------------------------------------------------
    // Native Windows, Panels, Retained Panels, ScrollView & Layout
    // -------------------------------------------------------------------------
    static bool BeginWindow(const TEString &title, float *posX, float *posY, float *width, float *height,
                            bool *open = nullptr, UIWindowFlags flags = UIWindowFlags::None);
    static bool BeginWindow(const TEString &title, const WindowConfig &cfg);
    static bool BeginWindow(const TEString &title, bool *open = nullptr, bool noTitleBar = false,
                            const TEVector2 &pos = TEVector2(-1.0f, -1.0f),
                            const TEVector2 &size = TEVector2(0.0f, 0.0f));
    static void EndWindow();

    static bool IsWindowCollapsed(const TEString &title);
    static void SetWindowCollapsed(const TEString &title, bool collapsed, float expandedH = 0.0f);
    static float GetWindowExpandedHeight(const TEString &title);

    static bool BeginPanel(const TEString &title, const PanelConfig &cfg);
    static bool BeginPanel(const TEString &title, UIDimension width = UIDimension::Grow(),
                           UIDimension height = UIDimension::Grow());
    static bool BeginPanel(const TEString &title, const TEVector2 &size, bool border = true);
    static void EndPanel();

    static bool BeginCard(const TEString &id, const CardConfig &cfg = {});
    static float EndCard(float *outHeight = nullptr);

    static bool BeginRetainedPanel(const TEString &title, UIDimension width, UIDimension height,
                                   const UISignalID *signalIds = nullptr, size_t signalCount = 0);
    static void EndRetainedPanel();

    static UISignalID RegisterSignal(const TEString &name);
    static void MarkSignalDirty(UISignalID signalId);

    static bool BeginScrollView(const TEString &id, UIDimension width, UIDimension height, float *scrollY);
    static void EndScrollView();
    static bool BeginScrollView2D(const TEString &id, UIDimension width, UIDimension height, float *scrollX,
                                  float *scrollY, float contentW = 0.0f, float contentH = 0.0f);
    static void EndScrollView2D();

    static void BeginRow(float gap = 8.0f, float height = 0.0f, UIAlign align = UIAlign::Center,
                         UIRowFlags flags = UIRowFlags::Shrink);
    static void EndRow();
    static float GetRemainingRowWidth();
    static void BeginOverlay(const TEVector2 &pos, float width, float gap = 4.0f, bool isRow = true);
    static void EndOverlay();
    static void BeginChromeRegion(const TEString &id, const UIRect &bounds);
    static void EndChromeRegion();
    static void BeginColumn(float gap = 6.0f);
    static void EndColumn();
    static void FlexSpacer(float minSize = 0.0f);
    static void Spacer(float size);
    static void Spacer(const TEVector2 &size);
    static void Separator();
    static void Spacing(float pixels = 6.0f);
    static bool Splitter(const TEString &id, const UIRect &parentBounds, float *ratio, UISplitDir dir,
                         float minRatio = 0.1f, float maxRatio = 0.9f);

    // -------------------------------------------------------------------------
    // Native Docking & Layout Persistence
    // -------------------------------------------------------------------------
    static uint32_t DockSpace(uint32_t id, const TEVector2 &size = TEVector2(0.0f, 0.0f),
                              const TEVector2 &origin = TEVector2(0.0f, 0.0f));
    static uint32_t DockSpace(const TEString &name, const TEVector2 &size = TEVector2(0.0f, 0.0f),
                              const TEVector2 &origin = TEVector2(0.0f, 0.0f));
    static void DockBuilderRemoveNode(uint32_t nodeId);
    static void DockBuilderAddNode(uint32_t nodeId);
    static void DockBuilderSetNodeSize(uint32_t nodeId, const TEVector2 &size);
    static uint32_t DockBuilderSplitNode(uint32_t nodeId, UISplitDir dir, float sizeRatio, uint32_t *outIdAtDir,
                                         uint32_t *outIdOpposite);
    static void DockBuilderDockWindow(const TEString &windowName, uint32_t nodeId);
    static void DockBuilderFinish(uint32_t nodeId);
    static UIRect GetDockNodeRect(uint32_t nodeId);
    static uint32_t GetActiveDockSpaceId();
    static uint32_t DockFindLeafAt(uint32_t rootId, const TEVector2 &pos, UIDockZone *outZone = nullptr);
    static UIDockZone HitTestDockCompass(uint32_t nodeId, const TEVector2 &pos);
    static UIDockZone HitTestDockDropZone(uint32_t nodeId, const TEVector2 &pos);
    static void SetDockWindowFlags(const TEString &windowName, UIWindowFlags flags);
    static UIWindowFlags GetDockWindowFlags(const TEString &windowName);
    static size_t GetDockNodeWindowCount(uint32_t nodeId);
    static bool DrawDockNodeTabBar(uint32_t nodeId, int32_t *activeTabIdx, TEString *outUndockedName = nullptr,
                                   TEString *outClosedName = nullptr);
    static bool ReorderDockNodeTab(uint32_t nodeId, size_t fromIdx, size_t toIdx);
    static void DrawDockCompassForRect(const UIRect &bounds, UIDockZone activeZone, bool isTabHeader = false);
    static void RegisterFloatingWindow(const TEString &windowName, const UIRect &bounds);
    static bool FindFloatingWindowDropTarget(const TEString &draggedName, const TEVector2 &pos,
                                             TEString *outTargetName, UIDockZone *outZone,
                                             UIRect *outTargetBounds = nullptr);
    static uint32_t DockWindowAt(const TEString &windowName, uint32_t targetNodeId, UIDockZone zone,
                                 float splitRatio = 0.5f);
    static uint32_t DockFloatingWindowOnto(const TEString &windowName, const TEString &targetFloatingName,
                                           UIDockZone zone, float splitRatio = 0.5f);
    static bool UndockWindow(const TEString &windowName);
    static uint32_t GetWindowDockNode(const TEString &windowName);
    static bool ActivateDockedWindowTab(const TEString &windowName);
    static void CollapseEmptyDockNodes(uint32_t rootId = 0);
    static void RegisterWindowRect(const TEString &windowName, const UIRect &rect);
    static bool GetSavedWindowRect(const TEString &windowName, UIRect &outRect);
    static void ClearSavedLayout();
    static void SetLayoutDebugOverlay(bool enabled);
    static bool SaveIniSettingsToDisk(const TEString &filename);
    static bool LoadIniSettingsFromDisk(const TEString &filename);

    // -------------------------------------------------------------------------
    // Native Multi-Window / Multi-Monitor Viewports
    // -------------------------------------------------------------------------
    static UIViewportID CreateSecondaryViewport(const UIViewportDesc &desc,
                                                const TEVector2 &dpiScale = TEVector2(1.0f, 1.0f));
    static bool DestroySecondaryViewport(UIViewportID id);
    static void DestroyAllSecondaryViewports();
    static bool SyncViewportGeometry(UIViewportID id, const TEVector2 &screenPos, const TEVector2 &size,
                                     const TEVector2 &dpiScale);
    static bool UpdateMonitorDPI(UIViewportID id, const TEVector2 &dpiScale);
    static UIViewportID FindViewportAtScreenPos(const TEVector2 &screenPos, UIViewportID ignoreId = 0xFFFFFFFFu);
    static TEVector2 ScreenToLocal(UIViewportID id, const TEVector2 &screenPos);
    static TEVector2 LocalToScreen(UIViewportID id, const TEVector2 &localPos);
    static size_t GetActiveViewportCount();

    static void SetWindowPinnedToMainViewport(const TEString &title, bool pinned);
    static bool IsWindowPinnedToMainViewport(const TEString &title);
    static UIViewportID TearOffWindowToViewport(const TEString &title, const TEVector2 &screenPos,
                                                const TEVector2 &size);
    static void SetSecondaryViewportCloseCallback(TEFunction<bool(UIViewportID id, const TEString &title)> fn);
    static void PollSecondaryViewportEvents();
    static void RenderSecondaryViewports();
    static bool MinimizeViewport(UIViewportID id);
    static bool ToggleMaximizeViewport(UIViewportID id);
    static bool IsViewportMaximized(UIViewportID id);
    static bool SetViewportFullscreen(UIViewportID id, bool fullscreen);
    static bool IsViewportFullscreen(UIViewportID id);
    static int32_t GetViewportMonitorIndex(UIViewportID id);
    static TEArray<UIMonitorInfo> GetConnectedMonitors();
    static UIRect ClampRectToMonitors(const UIRect &rect, const TEArray<UIMonitorInfo> &monitors);

    // -------------------------------------------------------------------------
    // Native Menus, Popups, Tooltips & Modals
    // -------------------------------------------------------------------------
    static bool BeginMenuBar();
    static void EndMenuBar();
    static bool BeginMenu(const TEString &label, bool enabled = true);
    static void EndMenu();
    static bool MenuItem(const TEString &label, const TEString &shortcut = "", bool selected = false,
                         bool enabled = true);
    static bool MenuItem(const TEString &label, const TEString &shortcut, bool *selected, bool enabled = true);

    static void OpenPopup(const TEString &strId);
    static bool IsPopupOpen(const TEString &strId);
    static bool BeginPopup(const TEString &strId);
    static bool BeginPopupContextWindow(const TEString &strId = "ContextWindow", int32_t mouseButton = 1);
    static bool BeginPopupContextItem(const TEString &strId = "ContextItem", int32_t mouseButton = 1);
    static void EndPopup();
    static void CloseCurrentPopup();
    static void OpenSizedPopup(const TEString &strId, const TEVector2 &pos);
    static bool BeginSizedPopup(const TEString &strId, const TEVector2 &size);
    static void EndSizedPopup();
    static void CloseSizedPopup(const TEString &strId);

    static bool BeginTooltip();
    static void EndTooltip();
    static void SetTooltip(const TEString &text);
    static void Tooltip(const TEString &text);

    static bool BeginModalDialog(const TEString &title, bool *isOpen, UIDimension width = UIDimension::Px(400.0f),
                                 UIDimension height = UIDimension::Px(250.0f));
    static void EndModalDialog();
    static bool BeginModal(const TEString &title, bool *isOpen = nullptr,
                           const TEVector2 &size = TEVector2(420.0f, 280.0f));
    static void EndModal();

    // -------------------------------------------------------------------------
    // Native Tabs, Trees & Tables
    // -------------------------------------------------------------------------
    static bool BeginTabBar(const TEString &id);
    static bool BeginTabItem(const TEString &label, bool *open = nullptr);
    static void EndTabItem();
    static void EndTabBar();
    static void SetTabBarActiveIndex(const TEString &tabBarId, int32_t index);
    static bool TabBar(const TEString &id, const TEArray<TEString> &tabNames, int32_t *selectedTab);

    static bool CollapsingHeader(const TEString &label, bool defaultOpen = false);
    static bool CollapsingHeader(const TEString &label, bool *isExpanded);
    static void SetNextItemOpen(bool isOpen);
    static bool TreeNodeEx(const TEString &label, bool defaultOpen = false, bool isLeaf = false);
    static bool TreeNode(const TEString &label, bool defaultOpen = false, bool selected = false, bool leaf = false);
    static void TreePop();

    static bool BeginTable(const TEString &id, int32_t columnCount, float outerWidth = 0.0f);
    static bool BeginTable(const TEString &id, const TableConfig &cfg);
    static void TableSetupColumn(const TEString &label, float initWidthOrWeight = 0.0f);
    static void TableHeadersRow();
    static void TableNextRow(float minRowHeight = 24.0f);
    static bool TableNextColumn();
    static void EndTable();

    // -------------------------------------------------------------------------
    // Native Widgets
    // -------------------------------------------------------------------------
    static void Label(const TEString &text, float fontSize = 14.0f,
                      const TEColor &color = TEColor(0.953f, 0.957f, 0.965f, 1.0f));
    static void Text(const TEString &text);
    static void TextColored(const TEColor &color, const TEString &text);
    static void TextDisabled(const TEString &text);
    static void TextMuted(const TEString &text);
    static void TextWrapped(const TEString &text, float maxWidth = 0.0f);

    static bool Button(const TEString &label, const ButtonConfig &cfg);
    static bool Button(const TEString &label, UIDimension width = UIDimension::Fit(),
                       UIDimension height = UIDimension::Fit());
    static bool Button(const TEString &label, const TEVector2 &size);
    static bool InvisibleButton(const TEString &id, const TEVector2 &size);
    static bool ImageButton(const TEString &id, UITextureID texture, const TEVector2 &size,
                            const TEVector2 &uv0 = TEVector2(0.0f, 0.0f),
                            const TEVector2 &uv1 = TEVector2(1.0f, 1.0f));
    static void Image(UITextureID texture, const TEVector2 &size, const TEVector2 &uv0 = TEVector2(0.0f, 0.0f),
                      const TEVector2 &uv1 = TEVector2(1.0f, 1.0f),
                      const TEColor &tint = TEColor(1.0f, 1.0f, 1.0f, 1.0f));

    static bool Checkbox(const TEString &label, bool *value);
    static bool ToggleSwitch(const TEString &label, bool *value, const TEVector2 &size = TEVector2(38.0f, 20.0f));
    static bool RadioButton(const TEString &label, bool active);
    static bool RadioButton(const TEString &label, int32_t *value, int32_t buttonValue);
    static bool Selectable(const TEString &label, bool selected = false,
                           const TEVector2 &size = TEVector2(0.0f, 0.0f));
    static bool Selectable(const TEString &label, bool *selected, const TEVector2 &size = TEVector2(0.0f, 0.0f));

    static bool SliderFloat(const TEString &label, float *value, const SliderConfig &cfg);
    static bool SliderFloat(const TEString &label, float *value, float minVal, float maxVal,
                            UIDimension width = UIDimension::Grow());
    static bool SliderFloat(const TEString &label, float *value, float minVal, float maxVal, const char *format);
    static bool SliderInt(const TEString &label, int32_t *value, const SliderConfig &cfg);
    static bool SliderInt(const TEString &label, int32_t *value, int32_t minVal, int32_t maxVal,
                          UIDimension width = UIDimension::Grow());

    static bool DragFloat(const TEString &label, float *value, float speed = 0.1f, float minVal = 0.0f,
                          float maxVal = 0.0f);
    static bool DragFloat(const TEString &label, float *value, const DragConfig &cfg);
    static bool DragFloat2(const TEString &label, float values[2], float speed = 0.1f, float minVal = 0.0f,
                           float maxVal = 0.0f);
    static bool DragFloat2(const TEString &label, TEVector2 &value, float speed = 0.1f, float minVal = 0.0f,
                           float maxVal = 0.0f);
    static bool DragFloat3(const TEString &label, float values[3], float speed = 0.1f, float minVal = 0.0f,
                           float maxVal = 0.0f);
    static bool DragFloat4(const TEString &label, float values[4], float speed = 0.1f, float minVal = 0.0f,
                           float maxVal = 0.0f);
    static bool DragInt(const TEString &label, int32_t *value, float speed = 1.0f, int32_t minVal = 0,
                        int32_t maxVal = 0);

    static bool InputInt(const TEString &label, int32_t *value, int32_t step = 1, int32_t stepFast = 10);
    static bool InputText(const TEString &label, TEString &value, const InputConfig &cfg);
    static bool InputText(const TEString &label, TEString &value, UIDimension width = UIDimension::Grow());
    static bool InputText(const TEString &label, TEString &value, const char *hint);
    static bool InputTextWithHint(const TEString &label, const TEString &hint, TEString &value,
                                  UIDimension width = UIDimension::Grow());
    static bool InputTextMultiline(const TEString &label, TEString &value,
                                   const TEVector2 &size = TEVector2(260.0f, 100.0f));

    static bool BeginCombo(const TEString &label, const TEString &previewValue,
                           UIDimension width = UIDimension::Grow());
    static void EndCombo();
    static bool Combo(const TEString &label, int32_t *currentItem, const TEArray<TEString> &items,
                      UIDimension width = UIDimension::Grow());
    static bool Dropdown(const TEString &label, int32_t &currentItem, const TEArray<TEString> &items,
                         const ComboConfig &cfg = {});

    static bool ColorPicker(const TEString &label, TEColor &color, UIDimension width = UIDimension::Px(200.0f));
    static bool ColorEdit4(const TEString &label, TEColor &color);
    static bool ColorButton(const TEString &descId, const TEColor &color,
                            const TEVector2 &size = TEVector2(24.0f, 24.0f));
    static void ProgressBar(float fraction, UIDimension width = UIDimension::Px(200.0f),
                            UIDimension height = UIDimension::Px(16.0f));

    // Ergonomic one-liner property wrappers (theme-driven, zero boilerplate)
    static bool PropertyBool(const TEString &label, bool &value);
    static bool PropertyInt(const TEString &label, int32_t &value, int32_t minVal = 0, int32_t maxVal = 0);
    static bool PropertyFloat(const TEString &label, float &value, const SliderConfig &cfg = {});
    static bool PropertyString(const TEString &label, TEString &value, const InputConfig &cfg = {});
    static bool PropertyVec2(const TEString &label, TEVector2 &value, float speed = 0.1f);
    static bool PropertyVec3(const TEString &label, TEVector &value, float speed = 0.1f);
    static bool PropertyVec4(const TEString &label, TEVector4 &value, float speed = 0.1f);
    static bool PropertyColor(const TEString &label, TEColor &value);

    // -------------------------------------------------------------------------
    // Native Drag & Drop
    // -------------------------------------------------------------------------
    static bool BeginDragDropSource();
    static bool SetDragDropPayload(const TEString &type, const void *data, size_t size);
    static void EndDragDropSource();
    static bool BeginDragDropTarget();
    static UIDragDropPayload AcceptDragDropPayload(const TEString &type);
    static void EndDragDropTarget();
    static UIDragDropPayload GetDragDropPayload();

    // -------------------------------------------------------------------------
    // Item Queries, Animations & DrawList
    // -------------------------------------------------------------------------
    static bool IsItemHovered();
    static bool IsItemActive();
    static bool IsItemFocused();
    static bool IsItemClicked(int32_t button = 0);
    static bool IsItemDeactivatedAfterEdit();
    static UIRect GetItemRect();
    static void SetKeyboardFocusHere(int32_t offset = 0);
    static bool IsItemNavFocused();
    static void DrawFocusRing(const UIRect &bounds, float cornerRadius = 6.0f);

    static float AnimateFloat(const TEString &id, float target, float speed);
    static float SpringFloat(const TEString &id, float target, float stiffness, float damping);
    static TEColor AnimateColor(const TEString &id, const TEColor &target, float speed);

    static UIDrawList GetWindowDrawList();
    static UIDrawList GetDrawList();

    // -------------------------------------------------------------------------
    // Textures
    // -------------------------------------------------------------------------
    static UITextureID CreateTexture(uint32_t width, uint32_t height, const void *pixels, bool isRGBA = true);
    static void UpdateTexture(UITextureID texture, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                              const void *pixels);
    static void DestroyTexture(UITextureID texture);
};
