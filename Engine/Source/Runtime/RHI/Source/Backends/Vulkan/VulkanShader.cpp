#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanShader.hpp"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include "Log.h"

static VkShaderModule CreateShaderModuleFromSource(VkDevice device, const TEString &source, const char *stageName)
{
    if (source.IsEmpty() || device == VK_NULL_HANDLE)
        return VK_NULL_HANDLE;

    // Check if source begins with SPIR-V binary magic number (0x07230203)
    bool isSpirV = false;
    if (source.Length() >= sizeof(uint32_t))
    {
        uint32_t magic = 0;
        TEMemory::Copy(&magic, source.c_str(), sizeof(uint32_t));
        if (magic == 0x07230203)
            isSpirV = true;
    }

    if (!isSpirV)
    {
        // Text GLSL source passed without pre-compiled SPIR-V
        TE_CORE_TRACE("[Vulkan] Shader stage '{0}' received GLSL text source ({1} bytes)", stageName, source.Length());
        return VK_NULL_HANDLE;
    }

    size_t wordCount = (source.Length() + sizeof(uint32_t) - 1) / sizeof(uint32_t);
    TEArray<uint32_t> alignedCode;
    alignedCode.Resize(wordCount);
    TEMemory::Set(alignedCode.GetData(), 0, wordCount * sizeof(uint32_t));
    TEMemory::Copy(alignedCode.GetData(), source.c_str(), source.Length());

    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = wordCount * sizeof(uint32_t);
    createInfo.pCode = alignedCode.GetData();

    VkShaderModule shaderModule = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Error: Failed to create {0} shader module", stageName);
        return VK_NULL_HANDLE;
    }
    return shaderModule;
}

VulkanShader::VulkanShader(const TEString &vertexSrc, const TEString &fragmentSrc)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device == VK_NULL_HANDLE)
    {
        TE_CORE_ERROR("[Vulkan] Error: Device is null, skipping Shader modules creation");
        return;
    }

    m_VertexModule = CreateShaderModuleFromSource(device, vertexSrc, "Vertex");
    m_FragmentModule = CreateShaderModuleFromSource(device, fragmentSrc, "Fragment");
}

VulkanShader::VulkanShader(const TEString &computeSrc)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device == VK_NULL_HANDLE)
    {
        TE_CORE_ERROR("[Vulkan] Error: Device is null, skipping Compute Shader module creation");
        return;
    }

    m_ComputeModule = CreateShaderModuleFromSource(device, computeSrc, "Compute");
}

VulkanShader::~VulkanShader()
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE)
    {
        if (m_VertexModule != VK_NULL_HANDLE)
        {
            vkDestroyShaderModule(device, m_VertexModule, nullptr);
        }
        if (m_FragmentModule != VK_NULL_HANDLE)
        {
            vkDestroyShaderModule(device, m_FragmentModule, nullptr);
        }
        if (m_ComputeModule != VK_NULL_HANDLE)
        {
            vkDestroyShaderModule(device, m_ComputeModule, nullptr);
        }
    }
}

void VulkanShader::Bind() const
{
    // Pipeline binding logic
}

void VulkanShader::Unbind() const {}

void VulkanShader::SetUniformMat4(const TEString &name, const TEMatrix4 &value) {}

void VulkanShader::SetUniform4f(const TEString &name, const TEVector4 &value) {}

void VulkanShader::SetUniform3f(const TEString &name, const TEVector &value) {}

void VulkanShader::SetUniform2f(const TEString &name, const TEVector2 &value) {}

void VulkanShader::SetUniform1f(const TEString &name, float value) {}

void VulkanShader::SetUniform1i(const TEString &name, int value) {}
