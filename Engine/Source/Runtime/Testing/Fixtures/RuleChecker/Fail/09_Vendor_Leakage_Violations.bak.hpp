#pragma once

#include <imgui.h>
#include <ForgeUI.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <vulkan/vulkan.h>
#include <d3d11.h>

class TestVendorLeakageViolations
{
public:
    void RenderUI()
    {
        ImGui::Begin("Leak");
        ImGui::End();
    }

    void CreateWindow()
    {
        GLFWwindow* w = glfwCreateWindow(800, 600, "Leak", nullptr, nullptr);
    }
};
