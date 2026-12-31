#include "PreRequisites.h"
#ifdef TE_PLATFORM_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifdef ERROR
#undef ERROR
#endif
#endif

#include <GLFW/glfw3.h>
#ifdef TE_PLATFORM_WINDOWS
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include "ForgeUIContextAccess.hpp"
#include "ForgeUIBackendAPI.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include "RenderCommand.hpp"
#include "RendererAPI.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "Threading/TaskSystem.hpp"

#include <ForgeUI/Font/ForgeDefaultFontData.h>
#include <ForgeUI/Render/IForgeViewportBackend.h>

namespace
{
struct SecondaryViewportSlot
{
    forge::ForgeViewportID ID = forge::FORGE_MAIN_VIEWPORT_ID;
    GLFWwindow *Window = nullptr;
    void *NativeHandle = nullptr;
    TEString Title;
    TEScope<forge::ForgeContext> Context;
    TEScope<IForgeUIRenderBackend> GLBackend;
    TEVector2 DPIScale = TEVector2(1.0f, 1.0f);
    UIRect WindowedRect{100.0f, 100.0f, 800.0f, 600.0f};
    forge::ForgeMouseCursor LastCursor = forge::ForgeMouseCursor::Arrow;
    bool Active = false;
    bool SwapChainCreated = false;
    bool CloseRequested = false;
    bool Fullscreen = false;
};

static bool IsOpenGLFamilyAPI()
{
    const GraphicsAPI api = RendererAPI::GetAPI();
    return api == GraphicsAPI::OpenGL || api == GraphicsAPI::OpenGLES;
}

class TimeEngineViewportBackend final : public forge::IForgeViewportBackend
{
public:
    TimeEngineViewportBackend() = default;
    ~TimeEngineViewportBackend() override { Shutdown(); }

    void Initialize(GLFWwindow *mainWindow) noexcept
    {
        m_MainWindow = mainWindow;
        m_MainLastCursor = forge::ForgeMouseCursor::Arrow;
        m_MainFullscreen = false;
    }

    void Shutdown() noexcept
    {
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            if (m_Slots[i].Active)
                DestroySlot(m_Slots[i]);
        }
        m_MainWindow = nullptr;
        m_MainFullscreen = false;
    }

    GLFWwindow *GetMainWindow() const noexcept { return m_MainWindow; }

    GLFWwindow *GetGLFWWindow(forge::ForgeViewportID id) const noexcept
    {
        if (id == forge::FORGE_MAIN_VIEWPORT_ID)
            return m_MainWindow;
        const SecondaryViewportSlot *slot = FindSlotConst(id);
        return slot ? slot->Window : nullptr;
    }

    bool CreateViewport(const forge::ForgeViewportDesc &desc) override
    {
        if (!m_MainWindow || desc.id == forge::FORGE_MAIN_VIEWPORT_ID)
            return false;
        if (FindSlot(desc.id) != nullptr)
            return true;

        SecondaryViewportSlot *slot = nullptr;
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            if (!m_Slots[i].Active)
            {
                slot = &m_Slots[i];
                break;
            }
        }
        if (!slot)
            return false;

        const TEArray<UIMonitorInfo> monitors = GetConnectedMonitorsInternal();
        const UIRect clamped =
            ForgeTimeGUIBackend::ClampRectToMonitors(UIRect{desc.pos.x, desc.pos.y, desc.size.x, desc.size.y}, monitors);

        GLFWwindow *prevCtx = glfwGetCurrentContext();
        const bool isGL = IsOpenGLFamilyAPI();

        glfwDefaultWindowHints();
        if (isGL)
        {
            if (RendererAPI::GetAPI() == GraphicsAPI::OpenGLES)
            {
                glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
            }
            else
            {
                glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
                glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
            }
        }
        else
        {
            glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        }

        glfwWindowHint(GLFW_DECORATED, desc.decorated ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUSED, desc.focused ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_FLOATING, desc.topMost ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_RESIZABLE, desc.resizable ? GLFW_TRUE : GLFW_FALSE);

        const int w = static_cast<int>(Max(240.0f, clamped.W));
        const int h = static_cast<int>(Max(160.0f, clamped.H));
        const TEString title = (desc.title && desc.title[0] != '\0') ? TEString(desc.title) : TEString("TimeEngine");
        GLFWwindow *win = glfwCreateWindow(w, h, title.c_str(), nullptr, isGL ? m_MainWindow : nullptr);
        glfwDefaultWindowHints();

        if (!win)
        {
            if (prevCtx)
                glfwMakeContextCurrent(prevCtx);
            TE_CORE_ERROR("[ForgeUI Viewport] glfwCreateWindow failed for secondary viewport {0} ('{1}')", desc.id,
                          title.c_str());
            return false;
        }

        glfwSetWindowPos(win, static_cast<int>(clamped.X), static_cast<int>(clamped.Y));

        void *nativeHandle = win;
#ifdef TE_PLATFORM_WINDOWS
        HWND hwnd = glfwGetWin32Window(win);
        if (hwnd)
        {
            BOOL useDarkMode = TRUE;
            DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDarkMode, sizeof(useDarkMode));
            if (!isGL)
                nativeHandle = hwnd;
        }
#endif

        float sx = 1.0f;
        float sy = 1.0f;
        glfwGetWindowContentScale(win, &sx, &sy);

        slot->ID = desc.id;
        slot->Window = win;
        slot->NativeHandle = nativeHandle;
        slot->Title = title;
        slot->Context = CreateScope<forge::ForgeContext>();
        if (auto *mainCtx = ForgeUIContextAccess::GetContext())
        {
            slot->Context->SetTheme(mainCtx->GetTheme());
            slot->Context->GetFont().SetAtlasTextureHandle(mainCtx->GetFont().GetAtlasTextureHandle());
        }
        slot->GLBackend.reset();
        slot->DPIScale = TEVector2(sx > 0.0f ? sx : 1.0f, sy > 0.0f ? sy : 1.0f);
        slot->WindowedRect = UIRect{clamped.X, clamped.Y, static_cast<float>(w), static_cast<float>(h)};
        slot->LastCursor = forge::ForgeMouseCursor::Arrow;
        slot->SwapChainCreated = false;
        slot->CloseRequested = false;
        slot->Fullscreen = false;
        slot->Active = true;

        AttachSecondaryWindowCallbacks(slot);

        if (prevCtx)
            glfwMakeContextCurrent(prevCtx);

        TE_CORE_INFO("[ForgeUI Viewport] Created native OS viewport {0} ('{1}', {2}x{3} @ monitor {4})", desc.id,
                     title.c_str(), w, h, GetViewportMonitorIndex(desc.id));
        return true;
    }

    void DestroyViewport(forge::ForgeViewportID id) override
    {
        if (SecondaryViewportSlot *slot = FindSlot(id))
            DestroySlot(*slot);
    }

    void SetViewportPos(forge::ForgeViewportID id, const forge::ForgeVec2 &pos) override
    {
        if (GLFWwindow *win = GetGLFWWindow(id))
            glfwSetWindowPos(win, static_cast<int>(pos.x), static_cast<int>(pos.y));
    }

    void SetViewportSize(forge::ForgeViewportID id, const forge::ForgeVec2 &size) override
    {
        if (GLFWwindow *win = GetGLFWWindow(id))
        {
            const int w = static_cast<int>(Max(220.0f, size.x));
            const int h = static_cast<int>(Max(140.0f, size.y));
            glfwSetWindowSize(win, w, h);
        }
    }

    void FocusViewport(forge::ForgeViewportID id) override
    {
        if (GLFWwindow *win = GetGLFWWindow(id))
            glfwFocusWindow(win);
    }

    bool GetGlobalCursorPos(forge::ForgeVec2 *outPos) const noexcept override
    {
        if (!outPos)
            return false;
#ifdef TE_PLATFORM_WINDOWS
        POINT pt{};
        if (GetCursorPos(&pt))
        {
            *outPos = forge::ForgeVec2(static_cast<float>(pt.x), static_cast<float>(pt.y));
            return true;
        }
#endif
        GLFWwindow *refWin = m_MainWindow;
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            if (m_Slots[i].Active && m_Slots[i].Window && glfwGetWindowAttrib(m_Slots[i].Window, GLFW_FOCUSED))
            {
                refWin = m_Slots[i].Window;
                break;
            }
        }
        if (!refWin)
            return false;
        int wx = 0;
        int wy = 0;
        double cx = 0.0;
        double cy = 0.0;
        glfwGetWindowPos(refWin, &wx, &wy);
        glfwGetCursorPos(refWin, &cx, &cy);
        *outPos = forge::ForgeVec2(static_cast<float>(wx) + static_cast<float>(cx),
                                   static_cast<float>(wy) + static_cast<float>(cy));
        return true;
    }

    bool IsPrimaryMouseDown() const noexcept override
    {
#ifdef TE_PLATFORM_WINDOWS
        return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
#else
        if (m_MainWindow && glfwGetMouseButton(m_MainWindow, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
            return true;
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            if (m_Slots[i].Active && m_Slots[i].Window &&
                glfwGetMouseButton(m_Slots[i].Window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
                return true;
        }
        return false;
#endif
    }

    void SetViewportCursor(forge::ForgeViewportID id, forge::ForgeMouseCursor cursor) noexcept override
    {
        auto &s = ForgeUIContextAccess::GetState();
        if (!s.CursorsInit)
            return;
        const size_t idx = static_cast<size_t>(cursor);
        GLFWcursor *native = (idx < 9 && s.Cursors[idx]) ? s.Cursors[idx] : s.Cursors[0];
        if (id == forge::FORGE_MAIN_VIEWPORT_ID)
        {
            if (m_MainWindow && m_MainLastCursor != cursor)
            {
                glfwSetCursor(m_MainWindow, native);
                m_MainLastCursor = cursor;
            }
            return;
        }
        if (SecondaryViewportSlot *slot = FindSlot(id); slot && slot->Window && slot->LastCursor != cursor)
        {
            glfwSetCursor(slot->Window, native);
            slot->LastCursor = cursor;
        }
    }

    bool ShouldCloseViewport(forge::ForgeViewportID id) const noexcept override
    {
        if (id == forge::FORGE_MAIN_VIEWPORT_ID)
            return m_MainWindow ? (glfwWindowShouldClose(m_MainWindow) != 0) : false;
        const SecondaryViewportSlot *slot = FindSlotConst(id);
        return slot ? (slot->CloseRequested || (slot->Window && glfwWindowShouldClose(slot->Window) != 0)) : false;
    }

    bool GetViewportGeometry(forge::ForgeViewportID id, forge::ForgeVec2 *outPos, forge::ForgeVec2 *outSize,
                             forge::ForgeVec2 *outDpi) const noexcept override
    {
        GLFWwindow *win = GetGLFWWindow(id);
        if (!win)
            return false;
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        float sx = 1.0f;
        float sy = 1.0f;
        glfwGetWindowPos(win, &x, &y);
        glfwGetWindowSize(win, &w, &h);
        glfwGetWindowContentScale(win, &sx, &sy);
        if (outPos)
            *outPos = forge::ForgeVec2(static_cast<float>(x), static_cast<float>(y));
        if (outSize)
            *outSize = forge::ForgeVec2(static_cast<float>(w), static_cast<float>(h));
        if (outDpi)
            *outDpi = forge::ForgeVec2(sx > 0.0f ? sx : 1.0f, sy > 0.0f ? sy : 1.0f);
        return true;
    }

    int32_t GetViewportMonitorIndex(forge::ForgeViewportID id) const noexcept override
    {
        GLFWwindow *win = GetGLFWWindow(id);
        if (!win)
            return 0;
        int wx = 0;
        int wy = 0;
        int ww = 0;
        int wh = 0;
        glfwGetWindowPos(win, &wx, &wy);
        glfwGetWindowSize(win, &ww, &wh);
        const int cx = wx + ww / 2;
        const int cy = wy + wh / 2;
        int count = 0;
        GLFWmonitor **monitors = glfwGetMonitors(&count);
        for (int i = 0; i < count; ++i)
        {
            int mx = 0;
            int my = 0;
            int mw = 0;
            int mh = 0;
            glfwGetMonitorWorkarea(monitors[i], &mx, &my, &mw, &mh);
            if (cx >= mx && cx <= mx + mw && cy >= my && cy <= my + mh)
                return static_cast<int32_t>(i);
        }
        return 0;
    }

    void RenderViewport(forge::ForgeViewportID id, const forge::ForgeDrawList *drawList) override
    {
        SecondaryViewportSlot *slot = FindSlot(id);
        if (!slot || !slot->Window || !drawList)
            return;

        if (glfwGetWindowAttrib(slot->Window, GLFW_ICONIFIED))
            return;

        int winW = 0;
        int winH = 0;
        int fbW = 0;
        int fbH = 0;
        glfwGetWindowSize(slot->Window, &winW, &winH);
        glfwGetFramebufferSize(slot->Window, &fbW, &fbH);
        if (fbW <= 0 || fbH <= 0)
            return;

        const float dpiX = (winW > 0) ? (static_cast<float>(fbW) / static_cast<float>(winW)) : 1.0f;
        const float dpiY = (winH > 0) ? (static_cast<float>(fbH) / static_cast<float>(winH)) : 1.0f;
        slot->DPIScale = TEVector2(dpiX, dpiY);

        auto &s = ForgeUIContextAccess::GetState();
        const forge::ForgeColor bg = s.Context ? s.Context->GetTheme().background : forge::ForgeColor(0.03f, 0.03f, 0.04f, 1.0f);
        const TEVector4 clearColor(bg.r, bg.g, bg.b, 1.0f);

        if (IsOpenGLFamilyAPI())
        {
            GLFWwindow *prevCtx = glfwGetCurrentContext();
            glfwMakeContextCurrent(slot->Window);
            glfwSwapInterval(0);

            if (!slot->GLBackend)
            {
                slot->GLBackend = IForgeUIRenderBackend::CreateForCurrentRHI();
                if (slot->GLBackend && slot->GLBackend->Initialize())
                {
                    slot->GLBackend->SetMSDFParams(forge::kDefaultFontPxRange,
                                                   static_cast<float>(forge::kDefaultFontAtlasSize));
                    slot->SwapChainCreated = true;
                }
                else
                {
                    slot->GLBackend.reset();
                }
            }

            if (slot->GLBackend && RenderCommand::BeginSecondarySwapChain(id, static_cast<uint32_t>(fbW),
                                                                          static_cast<uint32_t>(fbH), clearColor))
            {
                slot->GLBackend->SetDisplayScale(dpiX, dpiY);
                slot->GLBackend->BeginFrame(static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH));
                slot->GLBackend->RenderDrawList(drawList);
                slot->GLBackend->EndFrame();
                RenderCommand::EndSecondarySwapChain(id);
            }

            if (prevCtx)
                glfwMakeContextCurrent(prevCtx);
            return;
        }

        // DirectX 11 / non-GL RHI path: shares main IForgeUIRenderBackend & device textures across all secondary OS windows
        if (!s.Backend)
            return;
        if (!slot->SwapChainCreated)
        {
            slot->SwapChainCreated = RenderCommand::CreateSecondarySwapChain(
                id, slot->NativeHandle, static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH));
            if (!slot->SwapChainCreated)
                return;
        }

        if (RenderCommand::BeginSecondarySwapChain(id, static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH),
                                                   clearColor))
        {
            s.Backend->SetDisplayScale(dpiX, dpiY);
            s.Backend->BeginFrame(static_cast<uint32_t>(fbW), static_cast<uint32_t>(fbH));
            s.Backend->RenderDrawList(drawList);
            s.Backend->EndFrame();
            s.Backend->SetDisplayScale(s.DisplayScaleX, s.DisplayScaleY);
            RenderCommand::EndSecondarySwapChain(id);
        }
    }

    void SwapViewportBuffers(forge::ForgeViewportID id) override
    {
        SecondaryViewportSlot *slot = FindSlot(id);
        if (!slot || !slot->Window || !slot->SwapChainCreated)
            return;
        if (glfwGetWindowAttrib(slot->Window, GLFW_ICONIFIED))
            return;

        if (IsOpenGLFamilyAPI())
        {
            glfwSwapBuffers(slot->Window);
        }
        else
        {
            RenderCommand::PresentSecondarySwapChain(id);
        }
    }

    void RenderAllSecondary()
    {
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            SecondaryViewportSlot &slot = m_Slots[i];
            if (!slot.Active || !slot.Window || !slot.Context)
                continue;
            const forge::ForgeDrawList &dl = slot.Context->GetDrawList();
            if (dl.GetVertexCount() == 0u && !slot.SwapChainCreated)
                continue;
            RenderViewport(slot.ID, &dl);
            SwapViewportBuffers(slot.ID);
        }
    }

    void PollCloseRequestsAndGeometry()
    {
        auto &s = ForgeUIContextAccess::GetState();
        TEArray<forge::ForgeViewportID> toClose;
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            SecondaryViewportSlot &slot = m_Slots[i];
            if (!slot.Active || !slot.Window)
                continue;

            forge::ForgeVec2 pos{};
            forge::ForgeVec2 sz{};
            forge::ForgeVec2 dpi{};
            if (GetViewportGeometry(slot.ID, &pos, &sz, &dpi))
                s.ViewportManager.SyncViewportGeometry(slot.ID, pos, sz, dpi, GetViewportMonitorIndex(slot.ID));

            if (slot.CloseRequested || glfwWindowShouldClose(slot.Window) != 0)
            {
                slot.CloseRequested = false;
                glfwSetWindowShouldClose(slot.Window, GLFW_FALSE);
                bool allowClose = true;
                if (s.SecondaryViewportCloseCallback)
                    allowClose = s.SecondaryViewportCloseCallback(slot.ID, slot.Title);
                if (allowClose)
                    toClose.Add(slot.ID);
            }
        }

        for (size_t i = 0; i < toClose.Num(); ++i)
            s.ViewportManager.DestroyViewport(toClose[i]);
    }

    bool Minimize(forge::ForgeViewportID id)
    {
        GLFWwindow *win = GetGLFWWindow(id);
        if (!win)
            return false;
        glfwIconifyWindow(win);
        return true;
    }

    bool ToggleMaximize(forge::ForgeViewportID id)
    {
        GLFWwindow *win = GetGLFWWindow(id);
        if (!win)
            return false;
        if (glfwGetWindowAttrib(win, GLFW_MAXIMIZED))
            glfwRestoreWindow(win);
        else
            glfwMaximizeWindow(win);
        return true;
    }

    bool IsMaximized(forge::ForgeViewportID id) const
    {
        GLFWwindow *win = GetGLFWWindow(id);
        return win ? (glfwGetWindowAttrib(win, GLFW_MAXIMIZED) != 0) : false;
    }

    bool SetFullscreen(forge::ForgeViewportID id, bool fullscreen)
    {
        GLFWwindow *win = GetGLFWWindow(id);
        if (!win)
            return false;

        bool *fsFlag = &m_MainFullscreen;
        UIRect *savedRect = &m_MainWindowedRect;
        if (id != forge::FORGE_MAIN_VIEWPORT_ID)
        {
            SecondaryViewportSlot *slot = FindSlot(id);
            if (!slot)
                return false;
            fsFlag = &slot->Fullscreen;
            savedRect = &slot->WindowedRect;
        }

        if (*fsFlag == fullscreen)
            return true;

        if (fullscreen)
        {
            int x = 0;
            int y = 0;
            int w = 0;
            int h = 0;
            glfwGetWindowPos(win, &x, &y);
            glfwGetWindowSize(win, &w, &h);
            *savedRect = UIRect{static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
                                static_cast<float>(h)};

            int count = 0;
            GLFWmonitor **monitors = glfwGetMonitors(&count);
            const int32_t monIdx = GetViewportMonitorIndex(id);
            GLFWmonitor *mon = (monitors && monIdx >= 0 && monIdx < count) ? monitors[monIdx] : glfwGetPrimaryMonitor();
            if (!mon)
                return false;
            const GLFWvidmode *mode = glfwGetVideoMode(mon);
            if (!mode)
                return false;
            glfwSetWindowMonitor(win, mon, 0, 0, mode->width, mode->height, mode->refreshRate);
            *fsFlag = true;
        }
        else
        {
            const int rx = static_cast<int>(savedRect->X);
            const int ry = static_cast<int>(savedRect->Y);
            const int rw = static_cast<int>(Max(320.0f, savedRect->W));
            const int rh = static_cast<int>(Max(200.0f, savedRect->H));
            glfwSetWindowMonitor(win, nullptr, rx, ry, rw, rh, GLFW_DONT_CARE);
            *fsFlag = false;
        }
        return true;
    }

    bool IsFullscreen(forge::ForgeViewportID id) const
    {
        if (id == forge::FORGE_MAIN_VIEWPORT_ID)
            return m_MainFullscreen;
        const SecondaryViewportSlot *slot = FindSlotConst(id);
        return slot ? slot->Fullscreen : false;
    }

    static TEArray<UIMonitorInfo> GetConnectedMonitorsInternal()
    {
        TEArray<UIMonitorInfo> out;
        int count = 0;
        GLFWmonitor **monitors = glfwGetMonitors(&count);
        GLFWmonitor *primary = glfwGetPrimaryMonitor();
        for (int i = 0; i < count; ++i)
        {
            int mx = 0;
            int my = 0;
            int mw = 0;
            int mh = 0;
            float sx = 1.0f;
            float sy = 1.0f;
            glfwGetMonitorWorkarea(monitors[i], &mx, &my, &mw, &mh);
            glfwGetMonitorContentScale(monitors[i], &sx, &sy);
            UIMonitorInfo info;
            info.Index = static_cast<int32_t>(i);
            info.WorkArea = UIRect{static_cast<float>(mx), static_cast<float>(my), static_cast<float>(mw),
                                   static_cast<float>(mh)};
            info.DPIScale = TEVector2(sx > 0.0f ? sx : 1.0f, sy > 0.0f ? sy : 1.0f);
            info.IsPrimary = (monitors[i] == primary);
            out.Add(info);
        }
        return out;
    }

private:
    SecondaryViewportSlot *FindSlot(forge::ForgeViewportID id) noexcept
    {
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            if (m_Slots[i].Active && m_Slots[i].ID == id)
                return &m_Slots[i];
        }
        return nullptr;
    }

    const SecondaryViewportSlot *FindSlotConst(forge::ForgeViewportID id) const noexcept
    {
        for (size_t i = 0; i < forge::FORGE_MAX_VIEWPORTS; ++i)
        {
            if (m_Slots[i].Active && m_Slots[i].ID == id)
                return &m_Slots[i];
        }
        return nullptr;
    }

    static void AttachSecondaryWindowCallbacks(SecondaryViewportSlot *slot)
    {
        if (!slot || !slot->Window)
            return;
        glfwSetWindowUserPointer(slot->Window, slot);
        glfwSetWindowCloseCallback(slot->Window,
                                   [](GLFWwindow *win)
                                   {
                                       auto *sl = static_cast<SecondaryViewportSlot *>(glfwGetWindowUserPointer(win));
                                       if (sl)
                                           sl->CloseRequested = true;
                                       glfwSetWindowShouldClose(win, GLFW_FALSE);
                                   });
        glfwSetWindowContentScaleCallback(
            slot->Window,
            [](GLFWwindow *win, float xscale, float yscale)
            {
                auto *sl = static_cast<SecondaryViewportSlot *>(glfwGetWindowUserPointer(win));
                if (!sl)
                    return;
                sl->DPIScale = TEVector2(xscale > 0.0f ? xscale : 1.0f, yscale > 0.0f ? yscale : 1.0f);
                ForgeUIContextAccess::GetState().ViewportManager.UpdateMonitorDPI(
                    sl->ID, forge::ForgeVec2(sl->DPIScale.x, sl->DPIScale.y));
            });
        glfwSetWindowFocusCallback(slot->Window,
                                   [](GLFWwindow *win, int focused)
                                   {
                                       auto *sl = static_cast<SecondaryViewportSlot *>(glfwGetWindowUserPointer(win));
                                       if (sl && focused)
                                           ForgeUIContextAccess::GetState().ViewportManager.NotifyFocused(sl->ID);
                                   });
        glfwSetCursorPosCallback(slot->Window,
                                 [](GLFWwindow *win, double x, double y)
                                 {
                                     auto *sl = static_cast<SecondaryViewportSlot *>(glfwGetWindowUserPointer(win));
                                     if (sl && sl->Context)
                                         sl->Context->GetInput().mousePos =
                                             forge::ForgeVec2(static_cast<float>(x), static_cast<float>(y));
                                 });
        glfwSetMouseButtonCallback(slot->Window,
                                   [](GLFWwindow *win, int button, int action, int /*mods*/)
                                   {
                                       auto *sl = static_cast<SecondaryViewportSlot *>(glfwGetWindowUserPointer(win));
                                       if (!sl || !sl->Context || button < 0 || button >= 3)
                                           return;
                                       auto &in = sl->Context->GetInput();
                                       const bool down = (action == GLFW_PRESS);
                                       if (down && !in.mouseDown[button])
                                           in.mousePressed[button] = true;
                                       if (!down && in.mouseDown[button])
                                           in.mouseReleased[button] = true;
                                       in.mouseDown[button] = down;
                                   });
        glfwSetScrollCallback(slot->Window,
                              [](GLFWwindow *win, double xoff, double yoff)
                              {
                                  auto *sl = static_cast<SecondaryViewportSlot *>(glfwGetWindowUserPointer(win));
                                  if (sl && sl->Context)
                                  {
                                      sl->Context->GetInput().scrollDelta.x += static_cast<float>(xoff);
                                      sl->Context->GetInput().scrollDelta.y += static_cast<float>(yoff);
                                  }
                              });
    }

    void DestroySlot(SecondaryViewportSlot &slot) noexcept
    {
        if (slot.SwapChainCreated)
        {
            const forge::ForgeViewportID surfId = slot.ID;
            if (IsOpenGLFamilyAPI())
            {
                auto releaseGL = [&slot]()
                {
                    if (slot.GLBackend)
                    {
                        GLFWwindow *prevCtx = glfwGetCurrentContext();
                        if (slot.Window)
                            glfwMakeContextCurrent(slot.Window);
                        slot.GLBackend->Shutdown();
                        slot.GLBackend.reset();
                        if (prevCtx && prevCtx != slot.Window)
                            glfwMakeContextCurrent(prevCtx);
                    }
                };
                if (TaskSystem::IsRenderThreadRunning())
                    TaskSystem::ExecuteOnRenderThreadBlocking(releaseGL);
                else
                    releaseGL();
            }
            else
            {
                auto releaseRHI = [surfId]()
                {
                    RenderCommand::DestroySecondarySwapChain(surfId);
                    RHIDeferredDestroyQueue::FlushAll();
                };
                if (TaskSystem::IsRenderThreadRunning())
                    TaskSystem::ExecuteOnRenderThreadBlocking(releaseRHI);
                else
                    releaseRHI();
            }
            slot.SwapChainCreated = false;
        }

        slot.Context.reset();
        if (slot.Window)
        {
            glfwSetWindowUserPointer(slot.Window, nullptr);
            glfwDestroyWindow(slot.Window);
            slot.Window = nullptr;
        }
        slot.NativeHandle = nullptr;
        slot.Title.Clear();
        slot.Active = false;
        slot.CloseRequested = false;
        slot.Fullscreen = false;
    }

    GLFWwindow *m_MainWindow = nullptr;
    forge::ForgeMouseCursor m_MainLastCursor = forge::ForgeMouseCursor::Arrow;
    bool m_MainFullscreen = false;
    UIRect m_MainWindowedRect{100.0f, 100.0f, 1280.0f, 720.0f};
    SecondaryViewportSlot m_Slots[forge::FORGE_MAX_VIEWPORTS]{};
};

static TimeEngineViewportBackend &GetViewportBackend()
{
    static TimeEngineViewportBackend s_Backend;
    return s_Backend;
}
} // namespace

void ForgeTimeGUIBackend::InitViewports(void *mainWindow)
{
    auto &s = ForgeUIContextAccess::GetState();
    s.ViewportManager.Reset();

    auto *win = static_cast<GLFWwindow *>(mainWindow);
    if (win)
    {
        auto &vpBackend = GetViewportBackend();
        vpBackend.Initialize(win);
        s.ViewportManager.SetBackend(&vpBackend);
    }
    else
    {
        s.ViewportManager.SetBackend(nullptr);
    }

    UpdateMainViewportMetrics();
}

void ForgeTimeGUIBackend::ShutdownViewports()
{
    auto &s = ForgeUIContextAccess::GetState();
    s.ViewportManager.DestroyAllSecondary();
    GetViewportBackend().Shutdown();
    s.ViewportManager.SetBackend(nullptr);
    s.ViewportManager.Reset();
}

void ForgeTimeGUIBackend::UpdateMainViewportMetrics()
{
    auto &s = ForgeUIContextAccess::GetState();
    int sx = 0;
    int sy = 0;
    int ww = static_cast<int>(s.Width);
    int wh = static_cast<int>(s.Height);
    if (s.Window)
    {
        glfwGetWindowPos(s.Window, &sx, &sy);
        glfwGetWindowSize(s.Window, &ww, &wh);
    }

    const bool geometryChanged = !s.MainWinMetricsValid || sx != s.MainWinPosX || sy != s.MainWinPosY ||
                                 ww != s.MainWinW || wh != s.MainWinH;
    if (!geometryChanged)
        return;

    s.MainWinPosX = sx;
    s.MainWinPosY = sy;
    s.MainWinW = ww;
    s.MainWinH = wh;
    s.MainWinMetricsValid = true;

    if (s.Window)
    {
        s.MainWinMonitorIdx = GetViewportBackend().GetViewportMonitorIndex(forge::FORGE_MAIN_VIEWPORT_ID);
        float dpx = 1.0f;
        float dpy = 1.0f;
        glfwGetWindowContentScale(s.Window, &dpx, &dpy);
        if (dpx <= 0.0f)
            dpx = 1.0f;
        if (dpy <= 0.0f)
            dpy = 1.0f;
        if (dpx != s.DisplayScaleX || dpy != s.DisplayScaleY)
        {
            s.DisplayScaleX = dpx;
            s.DisplayScaleY = dpy;
            if (s.Backend)
                s.Backend->SetDisplayScale(dpx, dpy);
        }
    }
    else
    {
        s.MainWinMonitorIdx = 0;
    }

    s.ViewportManager.RegisterMainViewport(forge::ForgeVec2(static_cast<float>(sx), static_cast<float>(sy)),
                                           forge::ForgeVec2(static_cast<float>(ww), static_cast<float>(wh)),
                                           forge::ForgeVec2(s.DisplayScaleX, s.DisplayScaleY), 1u, s.MainWinMonitorIdx);
}

UIViewportID ForgeTimeGUIBackend::CreateSecondaryViewport(const UIViewportDesc &desc, const TEVector2 &dpiScale)
{
    auto &s = ForgeUIContextAccess::GetState();
    const TEString key = ForgeExtractDockKey(desc.Title);
    if (!key.IsEmpty() && s.PinnedMainViewportWindows.Contains(key))
    {
        TE_CORE_WARN("[ForgeUI Viewport] Refused secondary OS viewport for pinned main window '{0}'.", key.c_str());
        return UI_MAIN_VIEWPORT_ID;
    }

    forge::ForgeViewportDesc fdesc{};
    fdesc.id = desc.ID;
    fdesc.pos = ForgeToVec2(desc.Pos);
    fdesc.size = ForgeToVec2(desc.Size);
    fdesc.title = desc.Title.IsEmpty() ? "TimeEngine Viewport" : desc.Title.c_str();
    fdesc.focused = desc.Focused;
    fdesc.decorated = desc.Decorated;
    fdesc.resizable = desc.Resizable;
    fdesc.topMost = desc.TopMost;
    const int32_t monIdx = s.Window ? GetViewportBackend().GetViewportMonitorIndex(forge::FORGE_MAIN_VIEWPORT_ID) : 0;
    return s.ViewportManager.CreateSecondaryViewport(fdesc, ForgeToVec2(dpiScale), 0u, monIdx);
}

bool ForgeTimeGUIBackend::DestroySecondaryViewport(UIViewportID id)
{
    if (id == UI_MAIN_VIEWPORT_ID)
        return false;
    return ForgeUIContextAccess::GetState().ViewportManager.DestroyViewport(id);
}

void ForgeTimeGUIBackend::DestroyAllSecondaryViewports()
{
    ForgeUIContextAccess::GetState().ViewportManager.DestroyAllSecondary();
}

bool ForgeTimeGUIBackend::SyncViewportGeometry(UIViewportID id, const TEVector2 &screenPos, const TEVector2 &size,
                                               const TEVector2 &dpiScale)
{
    return ForgeUIContextAccess::GetState().ViewportManager.SyncViewportGeometry(
        id, ForgeToVec2(screenPos), ForgeToVec2(size), ForgeToVec2(dpiScale));
}

bool ForgeTimeGUIBackend::UpdateMonitorDPI(UIViewportID id, const TEVector2 &dpiScale)
{
    return ForgeUIContextAccess::GetState().ViewportManager.UpdateMonitorDPI(id, ForgeToVec2(dpiScale));
}

UIViewportID ForgeTimeGUIBackend::FindViewportAtScreenPos(const TEVector2 &screenPos, UIViewportID ignoreId)
{
    return ForgeUIContextAccess::GetState().ViewportManager.FindViewportAtScreenPos(ForgeToVec2(screenPos), ignoreId);
}

TEVector2 ForgeTimeGUIBackend::ScreenToLocal(UIViewportID id, const TEVector2 &screenPos)
{
    return ForgeFromVec2(ForgeUIContextAccess::GetState().ViewportManager.ScreenToLocal(id, ForgeToVec2(screenPos)));
}

TEVector2 ForgeTimeGUIBackend::LocalToScreen(UIViewportID id, const TEVector2 &localPos)
{
    return ForgeFromVec2(ForgeUIContextAccess::GetState().ViewportManager.LocalToScreen(id, ForgeToVec2(localPos)));
}

size_t ForgeTimeGUIBackend::GetActiveViewportCount()
{
    return ForgeUIContextAccess::GetState().ViewportManager.ActiveCount();
}

void ForgeTimeGUIBackend::SetWindowPinnedToMainViewport(const TEString &title, bool pinned)
{
    const TEString key = ForgeExtractDockKey(title);
    if (key.IsEmpty())
        return;
    auto &s = ForgeUIContextAccess::GetState();
    if (pinned)
        s.PinnedMainViewportWindows.Add(key);
    else
        s.PinnedMainViewportWindows.Remove(key);
}

bool ForgeTimeGUIBackend::IsWindowPinnedToMainViewport(const TEString &title)
{
    const TEString key = ForgeExtractDockKey(title);
    return !key.IsEmpty() && ForgeUIContextAccess::GetState().PinnedMainViewportWindows.Contains(key);
}

UIViewportID ForgeTimeGUIBackend::TearOffWindowToViewport(const TEString &title, const TEVector2 &screenPos,
                                                          const TEVector2 &size)
{
    const TEString key = ForgeExtractDockKey(title);
    if (key.IsEmpty() || IsWindowPinnedToMainViewport(key))
        return UI_MAIN_VIEWPORT_ID;

    UndockWindow(key);
    UIViewportDesc desc;
    desc.Title = key;
    desc.Pos = screenPos;
    desc.Size = TEVector2(Max(240.0f, size.x), Max(160.0f, size.y));
    desc.Focused = true;
    desc.Decorated = true;
    desc.Resizable = true;
    auto &s = ForgeUIContextAccess::GetState();
    return CreateSecondaryViewport(desc, TEVector2(s.DisplayScaleX, s.DisplayScaleY));
}

void ForgeTimeGUIBackend::SetSecondaryViewportCloseCallback(
    TEFunction<bool(UIViewportID id, const TEString &title)> fn)
{
    ForgeUIContextAccess::GetState().SecondaryViewportCloseCallback = TEMove(fn);
}

void ForgeTimeGUIBackend::PollSecondaryViewportEvents()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (!s.Window || s.ViewportManager.ActiveCount() <= 1u)
        return;
    GetViewportBackend().PollCloseRequestsAndGeometry();
}

void ForgeTimeGUIBackend::RenderSecondaryViewports()
{
    auto &s = ForgeUIContextAccess::GetState();
    if (!s.Window)
        return;
    GetViewportBackend().RenderAllSecondary();
}

bool ForgeTimeGUIBackend::MinimizeViewport(UIViewportID id) { return GetViewportBackend().Minimize(id); }

bool ForgeTimeGUIBackend::ToggleMaximizeViewport(UIViewportID id) { return GetViewportBackend().ToggleMaximize(id); }

bool ForgeTimeGUIBackend::IsViewportMaximized(UIViewportID id) { return GetViewportBackend().IsMaximized(id); }

bool ForgeTimeGUIBackend::SetViewportFullscreen(UIViewportID id, bool fullscreen)
{
    return GetViewportBackend().SetFullscreen(id, fullscreen);
}

bool ForgeTimeGUIBackend::IsViewportFullscreen(UIViewportID id) { return GetViewportBackend().IsFullscreen(id); }

int32_t ForgeTimeGUIBackend::GetViewportMonitorIndex(UIViewportID id)
{
    const auto *entry = ForgeUIContextAccess::GetState().ViewportManager.Find(id);
    if (entry && !ForgeUIContextAccess::GetState().Window)
        return entry->monitorIndex;
    return GetViewportBackend().GetViewportMonitorIndex(id);
}

TEArray<UIMonitorInfo> ForgeTimeGUIBackend::GetConnectedMonitors()
{
    if (!ForgeUIContextAccess::GetState().Window)
        return TEArray<UIMonitorInfo>();
    return TimeEngineViewportBackend::GetConnectedMonitorsInternal();
}

UIRect ForgeTimeGUIBackend::ClampRectToMonitors(const UIRect &rect, const TEArray<UIMonitorInfo> &monitors)
{
    UIRect out = rect;
    out.W = Max(240.0f, out.W);
    out.H = Max(160.0f, out.H);
    if (monitors.IsEmpty())
        return out;

    const float cx = out.X + out.W * 0.5f;
    const float cy = out.Y + out.H * 0.5f;
    const UIMonitorInfo *target = &monitors[0];
    for (size_t i = 0; i < monitors.Num(); ++i)
    {
        if (monitors[i].IsPrimary)
            target = &monitors[i];
    }

    for (size_t i = 0; i < monitors.Num(); ++i)
    {
        const UIRect &wa = monitors[i].WorkArea;
        if (cx >= wa.X && cx <= wa.X + wa.W && cy >= wa.Y && cy <= wa.Y + wa.H)
        {
            target = &monitors[i];
            break;
        }
    }

    const UIRect &wa = target->WorkArea;
    if (wa.W > 240.0f && out.W > wa.W)
        out.W = wa.W;
    if (wa.H > 160.0f && out.H > wa.H)
        out.H = wa.H;

    const float maxX = wa.X + Max(0.0f, wa.W - out.W);
    const float maxY = wa.Y + Max(0.0f, wa.H - out.H);
    out.X = Clamp(out.X, wa.X, maxX);
    out.Y = Clamp(out.Y, wa.Y, maxY);
    return out;
}
