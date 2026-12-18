#include "PreRequisites.h"
#include "ImGuiOpenGLBackend.hpp"
#include "Log.h"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"

bool ImGuiOpenGLBackend::Init(void *nativeWindow)
{
    (void)nativeWindow;
    if (m_Initialized)
        return true;

    const char *glsl_version = "#version 410";
    if (!ImGui_ImplOpenGL3_Init(glsl_version))
    {
        TE_CORE_ERROR("[OpenGL UI] ImGui_ImplOpenGL3_Init failed.");
        return false;
    }

    if (!ImGui_ImplOpenGL3_CreateDeviceObjects())
    {
        TE_CORE_ERROR("[OpenGL UI] ImGui_ImplOpenGL3_CreateDeviceObjects failed.");
        return false;
    }

    m_Initialized = true;
    TE_CORE_INFO("[OpenGL UI] OpenGL render backend initialized.");
    return true;
}

void ImGuiOpenGLBackend::Shutdown()
{
    if (m_Initialized)
    {
        ImGui_ImplOpenGL3_Shutdown();
        m_Initialized = false;
    }
}

void ImGuiOpenGLBackend::PrepareFrame()
{
    if (m_Initialized)
    {
        ImGui_ImplOpenGL3_NewFrame();
    }
}

void ImGuiOpenGLBackend::RenderDrawData(void *drawData)
{
    if (drawData && m_Initialized)
    {
        ImGui_ImplOpenGL3_RenderDrawData(static_cast<ImDrawData *>(drawData));
    }
}
