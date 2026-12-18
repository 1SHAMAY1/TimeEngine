#include "PreRequisites.h"
#include "ImGuiOpenGLESBackend.hpp"
#include "Log.h"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"

bool ImGuiOpenGLESBackend::Init(void *nativeWindow)
{
    (void)nativeWindow;
    if (m_Initialized)
        return true;

    const char *glsl_version = "#version 300 es";
    if (!ImGui_ImplOpenGL3_Init(glsl_version))
    {
        TE_CORE_ERROR("[OpenGLES UI] ImGui_ImplOpenGL3_Init failed.");
        return false;
    }

    if (!ImGui_ImplOpenGL3_CreateDeviceObjects())
    {
        TE_CORE_ERROR("[OpenGLES UI] ImGui_ImplOpenGL3_CreateDeviceObjects failed.");
        return false;
    }

    m_Initialized = true;
    TE_CORE_INFO("[OpenGLES UI] OpenGLES render backend initialized.");
    return true;
}

void ImGuiOpenGLESBackend::Shutdown()
{
    if (m_Initialized)
    {
        ImGui_ImplOpenGL3_Shutdown();
        m_Initialized = false;
    }
}

void ImGuiOpenGLESBackend::PrepareFrame()
{
    if (m_Initialized)
    {
        ImGui_ImplOpenGL3_NewFrame();
    }
}

void ImGuiOpenGLESBackend::RenderDrawData(void *drawData)
{
    if (drawData && m_Initialized)
    {
        ImGui_ImplOpenGL3_RenderDrawData(static_cast<ImDrawData *>(drawData));
    }
}
