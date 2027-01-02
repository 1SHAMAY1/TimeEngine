#include "PreRequisites.h"
#include "IWindow.hpp"
#include "Log.h"
#include <GLFW/glfw3.h>

#ifdef TE_PLATFORM_WINDOWS
#include "WindowsWindow.hpp"
#elif defined(TE_PLATFORM_LINUX)
#include "LinuxWindow.hpp"
#elif defined(TE_PLATFORM_MACOS)
#include "MacWindow.hpp"
#endif

void IWindow::Terminate() { glfwTerminate(); }

void *IWindow::GetCurrentContext() { return glfwGetCurrentContext(); }

void IWindow::MakeContextCurrent(void *context) { glfwMakeContextCurrent(static_cast<GLFWwindow *>(context)); }

void IWindow::SwapBuffers(void *nativeWindow)
{
    if (nativeWindow)
        glfwSwapBuffers(static_cast<GLFWwindow *>(nativeWindow));
}

float IWindow::GetMonitorRefreshIntervalMs(void *nativeWindow)
{
    static float s_CachedIntervalMs = 16.6667f;
    static void *s_LastWindow = nullptr;
    static double s_LastQuerySec = -10.0;

    const double nowSec = glfwGetTime();
    if (nativeWindow == s_LastWindow && (nowSec - s_LastQuerySec) < 1.0 && s_LastQuerySec >= 0.0)
        return s_CachedIntervalMs;

    GLFWmonitor *targetMon = nullptr;
    if (nativeWindow)
    {
        auto *win = static_cast<GLFWwindow *>(nativeWindow);
        targetMon = glfwGetWindowMonitor(win);
        if (!targetMon)
        {
            int wx = 0, wy = 0, ww = 0, wh = 0;
            glfwGetWindowPos(win, &wx, &wy);
            glfwGetWindowSize(win, &ww, &wh);
            const int cx = wx + ww / 2;
            const int cy = wy + wh / 2;
            int monCount = 0;
            GLFWmonitor **monitors = glfwGetMonitors(&monCount);
            for (int i = 0; i < monCount; ++i)
            {
                int mx = 0, my = 0, mw = 0, mh = 0;
                glfwGetMonitorWorkarea(monitors[i], &mx, &my, &mw, &mh);
                if (cx >= mx && cx < mx + mw && cy >= my && cy < my + mh)
                {
                    targetMon = monitors[i];
                    break;
                }
            }
        }
    }
    if (!targetMon)
        targetMon = glfwGetPrimaryMonitor();

    float detected = s_CachedIntervalMs;
    if (targetMon)
    {
        if (const GLFWvidmode *mode = glfwGetVideoMode(targetMon))
        {
            if (mode->refreshRate >= 24 && mode->refreshRate <= 500)
                detected = 1000.0f / static_cast<float>(mode->refreshRate);
        }
    }

    s_CachedIntervalMs = detected;
    s_LastWindow = nativeWindow;
    s_LastQuerySec = nowSec;
    return s_CachedIntervalMs;
}

void *IWindow::GetProcAddressFunction() { return (void *)glfwGetProcAddress; }

TEScope<IWindow> IWindow::Create(const WindowProps &props)
{
#ifdef TE_PLATFORM_WINDOWS
    return CreateScope<WindowsWindow>(props);
#elif defined(TE_PLATFORM_LINUX)
    return CreateScope<LinuxWindow>(props);
#elif defined(TE_PLATFORM_MACOS)
    return CreateScope<MacWindow>(props);
#else
    TE_CORE_ASSERT(false, "Unknown platform for IWindow::Create!");
    return nullptr;
#endif
}
