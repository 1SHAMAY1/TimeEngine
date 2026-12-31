#include "PreRequisites.h"
#include "ForgeUIContextAccess.hpp"
#include "ForgeUIBackendAPI.hpp"
#include "Input.hpp"
#include "KeyCodes.hpp"
#include "Log.h"

#include <ForgeUI/Font/ForgeDefaultFontData.h>
#include <GLFW/glfw3.h>

ForgeUIRuntimeState &ForgeUIContextAccess::GetState()
{
    static ForgeUIRuntimeState s_State;
    return s_State;
}

forge::ForgeContext *ForgeUIContextAccess::GetContext()
{
    auto &s = GetState();
    return s.Context.get();
}

IForgeUIRenderBackend *ForgeUIContextAccess::GetRenderBackend()
{
    auto &s = GetState();
    return s.Backend.get();
}

static void SyncAutoDPIScale(ForgeUIRuntimeState &s)
{
    if (!s.Window)
        return;
    float sx = 1.0f;
    float sy = 1.0f;
    glfwGetWindowContentScale(s.Window, &sx, &sy);
    if (sx <= 0.0f)
        sx = 1.0f;
    if (sy <= 0.0f)
        sy = 1.0f;
    if (sx != s.DisplayScaleX || sy != s.DisplayScaleY)
    {
        s.DisplayScaleX = sx;
        s.DisplayScaleY = sy;
        if (s.Backend)
            s.Backend->SetDisplayScale(sx, sy);
    }
}

// -----------------------------------------------------------------------------
// UITheme Native ForgeUI v0.1.0 Presets
// -----------------------------------------------------------------------------
UITheme UITheme::Dark() { return UITheme{}; }
UITheme UITheme::ObsidianIndigo() { return ForgeFromTheme(forge::ForgeTheme::ObsidianIndigo()); }
UITheme UITheme::MonochromeSlate() { return ForgeFromTheme(forge::ForgeTheme::MonochromeSlate()); }
UITheme UITheme::DeepCanvasSky() { return ForgeFromTheme(forge::ForgeTheme::DeepCanvasSky()); }
UITheme UITheme::CarbonCoral() { return ForgeFromTheme(forge::ForgeTheme::CarbonCoral()); }
UITheme UITheme::Glass() { return ForgeFromTheme(forge::ForgeTheme::Glass()); }
UITheme UITheme::Light() { return ForgeFromTheme(forge::ForgeTheme::Light()); }
UITheme UITheme::Cyberpunk() { return ForgeFromTheme(forge::ForgeTheme::Cyberpunk()); }

// -----------------------------------------------------------------------------
// Lifecycle & Frame
// -----------------------------------------------------------------------------
bool ForgeTimeGUIBackend::Init(void *nativeWindow)
{
    auto &s = ForgeUIContextAccess::GetState();
    if (s.Initialized)
        return true;

    s.Window = static_cast<GLFWwindow *>(nativeWindow);
    s.Context = CreateScope<forge::ForgeContext>();
    forge::SetCurrentContext(s.Context.get());

    s.Context->SetTheme(ForgeToTheme(UITheme::Dark()));

    s.LastTime = glfwGetTime();
    SyncAutoDPIScale(s);
    InitViewports(nativeWindow);

    s.Initialized = true;
    TE_CORE_INFO("[ForgeUI] Native ForgeUI v0.1.2 initialized (DPI: {0}x{1}).", s.DisplayScaleX, s.DisplayScaleY);
    return true;
}

void ForgeTimeGUIBackend::Shutdown()
{
    auto &s = ForgeUIContextAccess::GetState();
    ShutdownViewports();
    ShutdownRenderBackend();
    if (s.CursorsInit)
    {
        for (int i = 0; i < 9; ++i)
        {
            if (s.Cursors[i])
            {
                glfwDestroyCursor(s.Cursors[i]);
                s.Cursors[i] = nullptr;
            }
        }
        s.CursorsInit = false;
    }
    if (s.Context)
    {
        forge::SetCurrentContext(nullptr);
        s.Context.reset();
    }
    s.PendingTabBarSelections.Clear();
    s.PinnedMainViewportWindows.Clear();
    s.SecondaryViewportCloseCallback = nullptr;
    s.MainWinMetricsValid = false;
    s.Window = nullptr;
    s.Initialized = false;
}

bool ForgeTimeGUIBackend::InitRenderBackend()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (s.RenderInitialized)
        return true;

    s.Backend = IForgeUIRenderBackend::CreateForCurrentRHI();
    if (!s.Backend || !s.Backend->Initialize())
    {
        TE_CORE_ERROR("[ForgeUI] Failed to initialize RHI-selected ForgeUI render backend.");
        s.Backend.reset();
        return false;
    }

    s.Backend->SetDisplayScale(s.DisplayScaleX, s.DisplayScaleY);

    if (s.Context && !s.Context->GetFont().GetAtlasTextureHandle())
    {
        const uint32_t atlasSize = forge::kDefaultFontAtlasSize;
        TEArray<uint8_t> pixels;
        pixels.Resize(static_cast<size_t>(atlasSize) * atlasSize * 4u);
        forge::UnpackDefaultFontAtlas(pixels.Data(), atlasSize);
        const uint64_t fontHandle = s.Backend->CreateTexture(atlasSize, atlasSize, pixels.Data(), true);
        s.Context->GetFont().SetAtlasTextureHandle(fontHandle);
        s.Backend->SetMSDFParams(forge::kDefaultFontPxRange, static_cast<float>(atlasSize));
    }

    s.RenderInitialized = true;
    TE_CORE_INFO("[ForgeUI] Render backend ready ({0}).", s.Backend->GetBackendName());
    return true;
}

void ForgeTimeGUIBackend::ShutdownRenderBackend()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (!s.RenderInitialized)
        return;
    if (s.Backend)
    {
        s.Backend->Shutdown();
        s.Backend.reset();
    }
    s.RenderInitialized = false;
}

void ForgeTimeGUIBackend::BindThreadContext()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (s.Context)
        forge::SetCurrentContext(s.Context.get());
}

void ForgeTimeGUIBackend::PrepareFrame()
{
    auto &s = ForgeUIContextAccess::GetState();
    BindThreadContext();
    if (!s.Context)
        return;

    // Sample live OS input & window metrics on MainThread BEFORE Application checks HasPendingFrameWork(),
    // so mouse moves, clicks, wheel scroll, keyboard typing, window resize, or active drags ALWAYS wake the UI.
    bool inputActivity = false;
    auto [mx, my] = Input::GetMousePosition();
    if (mx != s.LastPolledMousePos.x || my != s.LastPolledMousePos.y)
    {
        s.LastPolledMousePos = TEVector2(mx, my);
        inputActivity = true;
    }

    const bool curButtons[3] = {
        Input::IsMouseButtonPressed(Mouse::ButtonLeft),
        Input::IsMouseButtonPressed(Mouse::ButtonRight),
        Input::IsMouseButtonPressed(Mouse::ButtonMiddle),
    };
    for (int i = 0; i < 3; ++i)
    {
        if (curButtons[i] || curButtons[i] != s.LastPolledMouseDown[i])
            inputActivity = true;
        s.LastPolledMouseDown[i] = curButtons[i];
    }

    const MouseDelta scroll = Input::PeekMouseScrollDelta();
    if (scroll.x != 0.0f || scroll.y != 0.0f)
        inputActivity = true;

    if (s.Window)
    {
        UpdateMainViewportMetrics();
        PollSecondaryViewportEvents();
        int fbW = 0;
        int fbH = 0;
        glfwGetFramebufferSize(s.Window, &fbW, &fbH);
        if (fbW > 0 && fbH > 0 &&
            (static_cast<uint32_t>(fbW) != s.LastPolledWidth || static_cast<uint32_t>(fbH) != s.LastPolledHeight))
        {
            s.LastPolledWidth = static_cast<uint32_t>(fbW);
            s.LastPolledHeight = static_cast<uint32_t>(fbH);
            inputActivity = true;
        }
    }

    {
        TELockGuard<TEMutex> lock(s.InputQueueMutex);
        if (!s.PendingTextInput.IsEmpty() || !s.PendingKeyPresses.IsEmpty() || s.PendingKeyBackspace ||
            s.PendingKeyDelete || s.PendingKeyEnter || s.PendingKeyEscape || s.PendingKeyTab || s.PendingKeyLeft ||
            s.PendingKeyRight || s.PendingKeyUp || s.PendingKeyDown)
        {
            inputActivity = true;
        }
    }

    const auto &ctxIn = s.Context->GetInput();
    if (ctxIn.activeId != forge::FORGE_INVALID_ID || ctxIn.focusedId != forge::FORGE_INVALID_ID)
        inputActivity = true;

    if (inputActivity)
        s.PendingRedrawNextFrame = true;
}

void ForgeTimeGUIBackend::BeginFrame(uint32_t width, uint32_t height)
{
    auto &s = ForgeUIContextAccess::GetState();
    BindThreadContext();
    if (!s.Context)
        return;

    s.PendingRedrawNextFrame = false;
    s.CurFrameHoveredWindowId = 0u;
    s.CurFrameInnermostScrollId = 0u;
    s.ActiveModalDepth = 0u;
    s.CurFrameModalCount = 0u;
    s.ActivePopupDepth = 0u;
    s.CurFrameModalRect = UIRect{0.0f, 0.0f, 0.0f, 0.0f};
    s.CurFrameActiveWindowRect = UIRect{0.0f, 0.0f, 0.0f, 0.0f};
    s.CurFramePopupCount = 0u;
    s.CurFrameOverlayMenuCount = 0u;
    s.CurPassthroughWindowIds.Clear();
    s.HoveredWindowIdsThisFrame.Clear();
    s.FrameKeyPresses.Clear();
    s.FrameTextInput.Clear();
    if (s.Context->GetInput().focusedId != forge::FORGE_INVALID_ID)
        s.CustomKeyboardFocusWidgetId = 0u;
    s.WindowFrameStack.Clear();
    s.PanelFrameStack.Clear();
    s.RetainedFrameStack.Clear();
    s.ColumnFrameStack.Clear();
    s.RowFrameStack.Clear();
    s.MenuFrameStack.Clear();
    s.ComboFrameStack.Clear();
    s.TooltipFrameStack.Clear();
    s.TableStack.Clear();
    s.ClipBottomStack.Clear();
    s.ViewportHeightStack.Clear();
    s.Scroll1DFrameStack.Clear();
    s.Scroll2DFrameStack.Clear();

    if (s.Window && width > 0 && height > 0)
    {
        if (s.LastPolledWidth > 0u && s.LastPolledHeight > 0u)
        {
            width = s.LastPolledWidth;
            height = s.LastPolledHeight;
        }
        else
        {
            int fbW = 0;
            int fbH = 0;
            glfwGetFramebufferSize(s.Window, &fbW, &fbH);
            if (fbW > 0 && fbH > 0)
            {
                width = static_cast<uint32_t>(fbW);
                height = static_cast<uint32_t>(fbH);
            }
        }
    }
    s.Width = width;
    s.Height = height;

    if (s.HasExternalDeltaTime)
    {
        s.AccumulatedTime += static_cast<double>(s.DeltaTime);
        s.HasExternalDeltaTime = false;
    }
    else
    {
        const double now = glfwGetTime();
        s.DeltaTime = (s.LastTime > 0.0 && now > s.LastTime) ? static_cast<float>(now - s.LastTime) : (1.0f / 60.0f);
        s.LastTime = now;
        s.AccumulatedTime = now;
    }

    const float logicalW = static_cast<float>(width) / s.DisplayScaleX;
    const float logicalH = static_cast<float>(height) / s.DisplayScaleY;
    s.Context->SetRootDimensions(logicalW, logicalH);
    s.Context->SetDeltaTime(s.DeltaTime);
    s.Context->SetTime(s.AccumulatedTime);
    s.Context->BeginFrame();
    // ForgeInputState::ResetFrameDeltas() never clears hotId, so hovering any widget (e.g. Play)
    // left TimeGUI::IsAnyItemHovered() and WantCaptureMouse() permanently true forever.
    s.Context->GetInput().hotId = forge::FORGE_INVALID_ID;

    auto [mx, my] = Input::GetMousePosition();
    float lmx = mx / s.DisplayScaleX;
    float lmy = my / s.DisplayScaleY;
    bool curLeft = Input::IsMouseButtonPressed(Mouse::ButtonLeft);
    bool curRight = Input::IsMouseButtonPressed(Mouse::ButtonRight);
    bool curMiddle = Input::IsMouseButtonPressed(Mouse::ButtonMiddle);
    if (s.AuditPointerOverrideActive)
    {
        lmx = s.AuditMousePos.x;
        lmy = s.AuditMousePos.y;
        curLeft = s.AuditMouseDown[0];
        curRight = s.AuditMouseDown[1];
        curMiddle = s.AuditMouseDown[2];
    }
    auto &input = s.Context->GetInput();
    input.mouseDelta.x = lmx - input.mousePos.x;
    input.mouseDelta.y = lmy - input.mousePos.y;
    input.mousePos.x = lmx;
    input.mousePos.y = lmy;

    input.mouseDown[0] = curLeft;
    input.mouseDown[1] = curRight;
    input.mouseDown[2] = curMiddle;
    input.mousePressed[0] = curLeft && !s.PrevMouseDown[0];
    input.mousePressed[1] = curRight && !s.PrevMouseDown[1];
    input.mousePressed[2] = curMiddle && !s.PrevMouseDown[2];
    input.mouseReleased[0] = !curLeft && s.PrevMouseDown[0];
    input.mouseReleased[1] = !curRight && s.PrevMouseDown[1];
    input.mouseReleased[2] = !curMiddle && s.PrevMouseDown[2];

    s.PrevMouseDown[0] = curLeft;
    s.PrevMouseDown[1] = curRight;
    s.PrevMouseDown[2] = curMiddle;

    for (int btn = 0; btn < 3; ++btn)
    {
        s.MouseDoubleClicked[btn] = false;
        if (input.mousePressed[btn])
        {
            const double dtClick = s.AccumulatedTime - s.LastClickTime[btn];
            const float dx = lmx - s.LastClickPos[btn].x;
            const float dy = lmy - s.LastClickPos[btn].y;
            if (dtClick > 0.0 && dtClick <= 0.35 && (dx * dx + dy * dy) <= 36.0f)
            {
                s.MouseDoubleClicked[btn] = true;
                s.LastClickTime[btn] = -10.0;
            }
            else
            {
                s.LastClickTime[btn] = s.AccumulatedTime;
                s.LastClickPos[btn] = TEVector2(lmx, lmy);
            }
        }
    }

    const MouseDelta scroll = Input::GetMouseScrollDelta();
    input.scrollDelta.x = scroll.x;
    input.scrollDelta.y = scroll.y;

    input.keyShift = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);
    input.keyCtrl = Input::IsKeyPressed(Key::LeftControl) || Input::IsKeyPressed(Key::RightControl);
    input.keyAlt = Input::IsKeyPressed(Key::LeftAlt) || Input::IsKeyPressed(Key::RightAlt);

    {
        TELockGuard<TEMutex> lock(s.InputQueueMutex);
        input.keyBackspace = s.PendingKeyBackspace;
        input.keyDelete = s.PendingKeyDelete;
        input.keyEnter = s.PendingKeyEnter;
        input.keyEscape = s.PendingKeyEscape;
        input.keyTab = s.PendingKeyTab;
        input.keyLeft = s.PendingKeyLeft;
        input.keyRight = s.PendingKeyRight;
        input.keyUp = s.PendingKeyUp;
        input.keyDown = s.PendingKeyDown;
        s.PendingKeyBackspace = s.PendingKeyDelete = s.PendingKeyEnter = s.PendingKeyEscape = false;
        s.PendingKeyTab = s.PendingKeyLeft = s.PendingKeyRight = s.PendingKeyUp = s.PendingKeyDown = false;

        s.FrameKeyPresses = TEMove(s.PendingKeyPresses);
        s.PendingKeyPresses.Clear();

        for (size_t i = 0; i < s.PendingTextInput.Num(); ++i)
            s.FrameTextInput.Append(static_cast<char>(s.PendingTextInput[i]));

        const size_t maxBytes = sizeof(input.textInputBuffer) - 1u;
        const size_t copyCount = s.PendingTextInput.Num() < maxBytes ? s.PendingTextInput.Num() : maxBytes;
        for (size_t i = 0; i < copyCount; ++i)
            input.textInputBuffer[i] = static_cast<char>(s.PendingTextInput[i]);
        input.textInputBuffer[copyCount] = '\0';
        input.textInputLength = static_cast<uint8_t>(copyCount);
        s.PendingTextInput.Clear();
    }

    if (input.mousePressed[0] || input.textInputLength > 0 || !s.FrameKeyPresses.IsEmpty() || input.keyBackspace ||
        input.keyDelete || input.keyLeft || input.keyRight || input.keyUp || input.keyDown || input.keyEnter)
    {
        s.CaretBlinkResetTime = s.AccumulatedTime;
    }

    s.Context->GetDrawList().PushClipRect(forge::ForgeVec4(0.0f, 0.0f, logicalW, logicalH));
    s.ClipBottomStack.Add(logicalH);
    s.ViewportHeightStack.Add(logicalH);
    if (s.Backend)
        s.Backend->BeginFrame(width, height);
}

void *ForgeTimeGUIBackend::EndFrame(uint32_t /*width*/, uint32_t /*height*/)
{
    auto &s = ForgeUIContextAccess::GetState();
    if (!s.Context)
        return nullptr;

    // Flush native unclipped dock compass overlay and optional layout debug overlay
    const float logicalW = s.Context->RootWidth();
    const float logicalH = s.Context->RootHeight();
    s.Context->GetDrawList().PushClipRect(forge::ForgeVec4(0.0f, 0.0f, logicalW, logicalH));
    forge::FlushDockCompassOverlay(s.Context.get());
    if (s.LayoutDebugOverlay)
        forge::DrawLayoutDebugOverlay(true, s.Context.get());
    s.Context->GetDrawList().PopClipRect();

    s.LastCompletedHoveredWindowId = s.CurFrameHoveredWindowId;
    s.LastCompletedInnermostScrollId = s.CurFrameInnermostScrollId;
    s.LastCompletedModalCount = s.CurFrameModalCount;
    s.LastCompletedPopupCount = s.CurFramePopupCount;
    s.LastCompletedOverlayMenuCount = s.CurFrameOverlayMenuCount;
    s.LastCompletedPassthroughWindowIds = s.CurPassthroughWindowIds;
    s.LastCompletedModalRect = s.CurFrameModalRect;
    s.LastCompletedActiveWindowRect = s.CurFrameActiveWindowRect;

    s.Context->GetDrawList().PopClipRect();
    SyncOSCursor();
    s.Context->EndFrame();
    return &s.Context->GetDrawList();
}

void ForgeTimeGUIBackend::RenderDrawData(void *drawData)
{
    auto &s = ForgeUIContextAccess::GetState();
    if (!s.Backend || !drawData)
        return;
    s.Backend->RenderDrawList(static_cast<const forge::ForgeDrawList *>(drawData));
    s.Backend->EndFrame();
}

bool ForgeTimeGUIBackend::HasPendingFrameWork()
{
    auto &s = ForgeUIContextAccess::GetState();
    return s.PendingRedrawNextFrame || (s.Context ? s.Context->HasPendingFrameWork() : true);
}

void ForgeTimeGUIBackend::MarkFramePresented()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (s.Context)
        s.Context->MarkFramePresented();
}

void ForgeTimeGUIBackend::RequestRedraw()
{
    auto &s = ForgeUIContextAccess::GetState();
    s.PendingRedrawNextFrame = true;
    if (s.Context)
        s.Context->RequestRedraw();
}

void ForgeTimeGUIBackend::SetDisplayScale(float scaleX, float scaleY)
{
    auto &s = ForgeUIContextAccess::GetState();
    s.DisplayScaleX = scaleX > 0.0f ? scaleX : 1.0f;
    s.DisplayScaleY = scaleY > 0.0f ? scaleY : 1.0f;
    if (s.Backend)
        s.Backend->SetDisplayScale(s.DisplayScaleX, s.DisplayScaleY);
}

void ForgeTimeGUIBackend::SetDeltaTime(float deltaSeconds)
{
    auto &s = ForgeUIContextAccess::GetState();
    s.DeltaTime = deltaSeconds > 0.0f ? deltaSeconds : (1.0f / 60.0f);
    s.HasExternalDeltaTime = true;
}

void ForgeTimeGUIBackend::SyncOSCursor()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (!s.Window || !s.Context)
        return;
    if (!s.CursorsInit)
    {
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::Arrow)] = glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::IBeam)] = glfwCreateStandardCursor(GLFW_IBEAM_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNS)] =
            glfwCreateStandardCursor(GLFW_VRESIZE_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeEW)] =
            glfwCreateStandardCursor(GLFW_HRESIZE_CURSOR);
#ifdef GLFW_RESIZE_NWSE_CURSOR
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNWSE)] =
            glfwCreateStandardCursor(GLFW_RESIZE_NWSE_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNESW)] =
            glfwCreateStandardCursor(GLFW_RESIZE_NESW_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeAll)] =
            glfwCreateStandardCursor(GLFW_RESIZE_ALL_CURSOR);
#else
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNWSE)] =
            glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeNESW)] =
            glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::ResizeAll)] =
            glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
#endif
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::Hand)] = glfwCreateStandardCursor(GLFW_HAND_CURSOR);
        s.Cursors[static_cast<size_t>(forge::ForgeMouseCursor::NotAllowed)] =
            glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
        s.CursorsInit = true;
    }
    const forge::ForgeMouseCursor want = s.Context->GetMouseCursor();
    if (want != s.LastCursor)
    {
        const size_t idx = static_cast<size_t>(want);
        glfwSetCursor(s.Window, (idx < 9 && s.Cursors[idx]) ? s.Cursors[idx] : s.Cursors[0]);
        s.LastCursor = want;
    }
}

// -----------------------------------------------------------------------------
// Input & Queries
// -----------------------------------------------------------------------------
float ForgeTimeGUIBackend::GetDeltaTime() { return ForgeUIContextAccess::GetState().DeltaTime; }

TEVector2 ForgeTimeGUIBackend::GetDisplaySize()
{
    auto &s = ForgeUIContextAccess::GetState();
    return TEVector2(static_cast<float>(s.Width) / s.DisplayScaleX, static_cast<float>(s.Height) / s.DisplayScaleY);
}

TEVector2 ForgeTimeGUIBackend::GetMousePos()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ForgeFromVec2(ctx->GetInput().mousePos) : TEVector2(0.0f, 0.0f);
}

TEVector2 ForgeTimeGUIBackend::GetMouseDelta()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ForgeFromVec2(ctx->GetInput().mouseDelta) : TEVector2(0.0f, 0.0f);
}

float ForgeTimeGUIBackend::GetMouseWheel()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetInput().scrollDelta.y : 0.0f;
}

float ForgeTimeGUIBackend::GetMouseWheelX()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetInput().scrollDelta.x : 0.0f;
}

TEVector2 ForgeTimeGUIBackend::GetMouseWheelDelta()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? TEVector2(ctx->GetInput().scrollDelta.x, ctx->GetInput().scrollDelta.y) : TEVector2(0.0f, 0.0f);
}

bool ForgeTimeGUIBackend::IsMouseDown(int32_t button)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return (ctx && button >= 0 && button < 3) ? ctx->GetInput().mouseDown[button] : false;
}

bool ForgeTimeGUIBackend::IsMouseClicked(int32_t button)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return (ctx && button >= 0 && button < 3) ? ctx->GetInput().mousePressed[button] : false;
}

bool ForgeTimeGUIBackend::IsMouseReleased(int32_t button)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return (ctx && button >= 0 && button < 3) ? ctx->GetInput().mouseReleased[button] : false;
}

bool ForgeTimeGUIBackend::IsMouseDoubleClicked(int32_t button)
{
    auto &s = ForgeUIContextAccess::GetState();
    return (button >= 0 && button < 3) ? s.MouseDoubleClicked[button] : false;
}

float ForgeTimeGUIBackend::GetContentWidth() { return forge::GetContentWidth(ForgeUIContextAccess::GetContext()); }

TEVector2 ForgeTimeGUIBackend::GetAvailableRegion()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    const float w = forge::GetRemainingRowWidth(ctx);
    const forge::ForgeVec2 cur = forge::GetLayoutCursor();
    float bottomY = ctx ? ctx->RootHeight() : 720.0f;
    if (!s.ClipBottomStack.IsEmpty())
        bottomY = s.ClipBottomStack.Back();
    float h = (bottomY - cur.y > 0.0f) ? (bottomY - cur.y) : 0.0f;
    if (!s.ViewportHeightStack.IsEmpty() && s.ViewportHeightStack.Back() > 0.0f && h > s.ViewportHeightStack.Back())
        h = s.ViewportHeightStack.Back();
    return TEVector2(w, h);
}

bool ForgeTimeGUIBackend::IsAnyModalOrPopupOpen()
{
    auto &s = ForgeUIContextAccess::GetState();
    return s.ActiveModalDepth > 0u || s.CurFrameModalCount > 0u || s.LastCompletedModalCount > 0u ||
           s.ActivePopupDepth > 0u || s.CurFramePopupCount > 0u || s.LastCompletedPopupCount > 0u ||
           !s.MenuFrameStack.IsEmpty() || !s.ComboFrameStack.IsEmpty() || s.CurFrameOverlayMenuCount > 0u ||
           s.LastCompletedOverlayMenuCount > 0u;
}

bool ForgeTimeGUIBackend::IsCurrentWindowInputAllowed()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    if (s.ActiveModalDepth == 0u && s.LastCompletedModalCount > 0u)
        return false;
    return ctx->IsInputAllowedForCurrentWindow();
}

void ForgeTimeGUIBackend::SetKeyboardFocusWidget(uint64_t widgetId)
{
    auto &s = ForgeUIContextAccess::GetState();
    s.CustomKeyboardFocusWidgetId = widgetId;
    if (widgetId != 0u && s.Context)
        s.Context->SetFocusedID(forge::FORGE_INVALID_ID);
}

uint64_t ForgeTimeGUIBackend::GetKeyboardFocusWidget()
{
    return ForgeUIContextAccess::GetState().CustomKeyboardFocusWidgetId;
}

void ForgeTimeGUIBackend::SetAuditPointer(const TEVector2 &pos, bool leftDown, bool rightDown, bool middleDown)
{
    auto &s = ForgeUIContextAccess::GetState();
    s.AuditPointerOverrideActive = true;
    s.AuditMousePos = pos;
    s.AuditMouseDown[0] = leftDown;
    s.AuditMouseDown[1] = rightDown;
    s.AuditMouseDown[2] = middleDown;
}

void ForgeTimeGUIBackend::ClearAuditPointer()
{
    auto &s = ForgeUIContextAccess::GetState();
    s.AuditPointerOverrideActive = false;
    s.AuditMouseDown[0] = s.AuditMouseDown[1] = s.AuditMouseDown[2] = false;
}

bool ForgeTimeGUIBackend::WantCaptureMouse()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    if (IsAnyModalOrPopupOpen())
        return true;
    const auto &in = ctx->GetInput();
    if (in.hotId != forge::FORGE_INVALID_ID || in.activeId != forge::FORGE_INVALID_ID)
        return true;
    const uint64_t hoveredWin =
        (s.LastCompletedHoveredWindowId != 0u) ? s.LastCompletedHoveredWindowId : ctx->GetHoveredWindowID();
    if (hoveredWin != 0u && !s.LastCompletedPassthroughWindowIds.Contains(hoveredWin))
        return true;
    return false;
}

bool ForgeTimeGUIBackend::WantTextInput()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    return ctx->GetInput().focusedId != forge::FORGE_INVALID_ID || s.CustomKeyboardFocusWidgetId != 0u;
}

bool ForgeTimeGUIBackend::WantCaptureKeyboard() { return WantTextInput() || IsAnyModalOrPopupOpen(); }

void ForgeTimeGUIBackend::OnKeyEvent(uint16_t keyCode, bool pressed)
{
    if (!pressed)
        return;
    auto &s = ForgeUIContextAccess::GetState();
    TELockGuard<TEMutex> lock(s.InputQueueMutex);
    if (s.PendingKeyPresses.Num() < 64u)
        s.PendingKeyPresses.Add(keyCode);
    switch (keyCode)
    {
    case Key::Backspace:
        s.PendingKeyBackspace = true;
        break;
    case Key::Delete:
        s.PendingKeyDelete = true;
        break;
    case Key::Enter:
    case Key::KPEnter:
        s.PendingKeyEnter = true;
        break;
    case Key::Escape:
        s.PendingKeyEscape = true;
        break;
    case Key::Tab:
        s.PendingKeyTab = true;
        break;
    case Key::Left:
        s.PendingKeyLeft = true;
        break;
    case Key::Right:
        s.PendingKeyRight = true;
        break;
    case Key::Up:
        s.PendingKeyUp = true;
        break;
    case Key::Down:
        s.PendingKeyDown = true;
        break;
    default:
        break;
    }
}

void ForgeTimeGUIBackend::OnCharEvent(uint32_t codepoint)
{
    if (codepoint < 32u || codepoint == 127u || codepoint > 0x10FFFFu)
        return;
    auto &s = ForgeUIContextAccess::GetState();
    TELockGuard<TEMutex> lock(s.InputQueueMutex);
    if (s.PendingTextInput.Num() >= 120u)
        return;

    if (codepoint < 0x80u)
    {
        s.PendingTextInput.Add(static_cast<uint8_t>(codepoint));
    }
    else if (codepoint < 0x800u)
    {
        s.PendingTextInput.Add(static_cast<uint8_t>(0xC0u | (codepoint >> 6)));
        s.PendingTextInput.Add(static_cast<uint8_t>(0x80u | (codepoint & 0x3Fu)));
    }
    else if (codepoint < 0x10000u)
    {
        s.PendingTextInput.Add(static_cast<uint8_t>(0xE0u | (codepoint >> 12)));
        s.PendingTextInput.Add(static_cast<uint8_t>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        s.PendingTextInput.Add(static_cast<uint8_t>(0x80u | (codepoint & 0x3Fu)));
    }
    else
    {
        s.PendingTextInput.Add(static_cast<uint8_t>(0xF0u | (codepoint >> 18)));
        s.PendingTextInput.Add(static_cast<uint8_t>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        s.PendingTextInput.Add(static_cast<uint8_t>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        s.PendingTextInput.Add(static_cast<uint8_t>(0x80u | (codepoint & 0x3Fu)));
    }
}

bool ForgeTimeGUIBackend::WasKeyPressedThisFrame(uint16_t keyCode)
{
    auto &s = ForgeUIContextAccess::GetState();
    for (size_t i = 0; i < s.FrameKeyPresses.Num(); ++i)
    {
        if (s.FrameKeyPresses[i] == keyCode)
            return true;
    }
    return false;
}

TEString ForgeTimeGUIBackend::GetTextInputThisFrame() { return ForgeUIContextAccess::GetState().FrameTextInput; }

bool ForgeTimeGUIBackend::IsWindowHovered()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || s.WindowFrameStack.IsEmpty())
        return false;
    const ForgeUIWindowFrame &frame = s.WindowFrameStack.Back();
    const TEVector2 mp = ForgeFromVec2(ctx->GetInput().mousePos);
    return IsCurrentWindowInputAllowed() && frame.WindowRect.Contains(mp);
}

bool ForgeTimeGUIBackend::IsWindowHovered(const TEString &title)
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx)
        return false;
    const TEString dockKey = ForgeExtractDockKey(title);
    const uint64_t winId = ctx->GetID(dockKey.c_str());
    return s.HoveredWindowIdsThisFrame.Contains(winId);
}

bool ForgeTimeGUIBackend::IsWindowFocused()
{
    auto &s = ForgeUIContextAccess::GetState();
    auto *ctx = s.Context.get();
    if (!ctx || s.WindowFrameStack.IsEmpty())
        return false;
    if (s.ActiveModalDepth == 0u && (s.LastCompletedModalCount > 0u || s.CurFrameModalCount > 0u))
        return false;
    const ForgeUIWindowFrame &frame = s.WindowFrameStack.Back();
    return (frame.WindowId != 0u) && (frame.WindowId == s.FocusedWindowId);
}

bool ForgeTimeGUIBackend::IsAnyItemHovered()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? (ctx->GetInput().hotId != forge::FORGE_INVALID_ID) : false;
}

UIRect ForgeTimeGUIBackend::GetLastModalRect()
{
    const auto &s = ForgeUIContextAccess::GetState();
    return (s.CurFrameModalRect.W > 0.0f && s.CurFrameModalRect.H > 0.0f) ? s.CurFrameModalRect
                                                                          : s.LastCompletedModalRect;
}

UIRect ForgeTimeGUIBackend::GetLastActiveWindowRect()
{
    const auto &s = ForgeUIContextAccess::GetState();
    return (s.CurFrameActiveWindowRect.W > 0.0f && s.CurFrameActiveWindowRect.H > 0.0f)
               ? s.CurFrameActiveWindowRect
               : s.LastCompletedActiveWindowRect;
}

TEVector2 ForgeTimeGUIBackend::CalcTextSize(const TEString &text, float fontSize)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    if (!ctx)
        return TEVector2(0.0f, fontSize);
    const forge::ForgeVec2 sz = ctx->GetActiveFont().MeasureText(text.c_str(), fontSize);
    return ForgeFromVec2(sz);
}

// -----------------------------------------------------------------------------
// Theme, Nested Scale, IDs & Stacks
// -----------------------------------------------------------------------------
UITheme ForgeTimeGUIBackend::GetTheme()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ForgeFromTheme(ctx->GetTheme()) : UITheme::Dark();
}

void ForgeTimeGUIBackend::SetTheme(const UITheme &theme)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->SetTheme(ForgeToTheme(theme));
}

void ForgeTimeGUIBackend::PushTheme(const UITheme &theme)
{
    forge::PushTheme(ForgeToTheme(theme), ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::PopTheme() { forge::PopTheme(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::PushScale(float localScale)
{
    forge::PushScale(localScale, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::PopScale() { forge::PopScale(ForgeUIContextAccess::GetContext()); }

float ForgeTimeGUIBackend::GetCurrentScale() { return forge::GetCurrentScale(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::PushID(const TEString &strId)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->PushID(strId.c_str());
}

void ForgeTimeGUIBackend::PushID(int32_t intId)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->PushID(intId);
}

void ForgeTimeGUIBackend::PopID()
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->PopID();
}

uint64_t ForgeTimeGUIBackend::GetID(const TEString &strId)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    return ctx ? ctx->GetID(strId.c_str()) : forge::HashString(strId.c_str());
}

void ForgeTimeGUIBackend::BeginDisabled(bool disabled)
{
    forge::BeginDisabled(disabled, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::EndDisabled() { forge::EndDisabled(ForgeUIContextAccess::GetContext()); }

bool ForgeTimeGUIBackend::IsDisabled() { return forge::IsDisabled(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::PushFont(UIFontHandle font) { forge::PushFont(font, ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::PopFont() { forge::PopFont(ForgeUIContextAccess::GetContext()); }

UIFontHandle ForgeTimeGUIBackend::GetCurrentFont() { return forge::GetCurrentFont(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::SetDefaultLabelPlacement(UILabelPlacement placement)
{
    forge::SetDefaultLabelPlacement(static_cast<forge::ForgeLabelPlacement>(placement));
}

void ForgeTimeGUIBackend::PushLabelPlacement(UILabelPlacement placement)
{
    forge::PushLabelPlacement(static_cast<forge::ForgeLabelPlacement>(placement));
}

void ForgeTimeGUIBackend::PopLabelPlacement() { forge::PopLabelPlacement(); }

void ForgeTimeGUIBackend::SetContainerAlignment(UIAlign alignment)
{
    forge::SetContainerAlignment(ForgeToAlign(alignment), ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::BeginAlign(UIAlign alignment, float gap)
{
    forge::BeginAlign(ForgeToAlign(alignment), gap, ForgeUIContextAccess::GetContext());
}

void ForgeTimeGUIBackend::EndAlign() { forge::EndAlign(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::BeginCenter() { forge::BeginCenter(ForgeUIContextAccess::GetContext()); }

void ForgeTimeGUIBackend::EndCenter() { forge::EndCenter(ForgeUIContextAccess::GetContext()); }

// -----------------------------------------------------------------------------
// Signals, Animations & Textures
// -----------------------------------------------------------------------------
UISignalID ForgeTimeGUIBackend::RegisterSignal(const TEString &name)
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    const forge::ForgeID id = forge::HashString(name.c_str());
    if (ctx)
        ctx->GetSignals().MarkDirty(id);
    return id;
}

void ForgeTimeGUIBackend::MarkSignalDirty(UISignalID signalId)
{
    if (auto *ctx = ForgeUIContextAccess::GetContext())
        ctx->GetSignals().MarkDirty(signalId);
}

float ForgeTimeGUIBackend::AnimateFloat(const TEString &id, float target, float speed)
{
    return forge::AnimateFloat(id.c_str(), target, speed, ForgeUIContextAccess::GetContext());
}

float ForgeTimeGUIBackend::SpringFloat(const TEString &id, float target, float stiffness, float damping)
{
    return forge::SpringFloat(id.c_str(), target, stiffness, damping, ForgeUIContextAccess::GetContext());
}

TEColor ForgeTimeGUIBackend::AnimateColor(const TEString &id, const TEColor &target, float speed)
{
    return ForgeFromColor(
        forge::AnimateColor(id.c_str(), ForgeToColor(target), speed, ForgeUIContextAccess::GetContext()));
}

UIDrawList ForgeTimeGUIBackend::GetDrawList()
{
    auto *ctx = ForgeUIContextAccess::GetContext();
    UIDrawList dl;
    if (ctx)
        dl.NativeHandle = &ctx->GetDrawList();
    return dl;
}

UITextureID ForgeTimeGUIBackend::CreateTexture(uint32_t width, uint32_t height, const void *pixels, bool isRGBA)
{
    auto *backend = ForgeUIContextAccess::GetRenderBackend();
    return backend ? backend->CreateTexture(width, height, pixels, isRGBA) : 0u;
}

void ForgeTimeGUIBackend::UpdateTexture(UITextureID texture, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                                        const void *pixels)
{
    if (auto *backend = ForgeUIContextAccess::GetRenderBackend())
        backend->UpdateTexture(texture, x, y, width, height, pixels);
}

void ForgeTimeGUIBackend::DestroyTexture(UITextureID texture)
{
    if (auto *backend = ForgeUIContextAccess::GetRenderBackend())
        backend->DestroyTexture(texture);
}
