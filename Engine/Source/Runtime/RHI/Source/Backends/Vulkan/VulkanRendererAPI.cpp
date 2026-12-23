#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanRendererAPI.hpp"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include "Log.h"
#include <volk.h>

static VkBlendFactor ToVulkanBlendFactor(BlendFactor factor)
{
    switch (factor)
    {
    case BlendFactor::Zero:
        return VK_BLEND_FACTOR_ZERO;
    case BlendFactor::One:
        return VK_BLEND_FACTOR_ONE;
    case BlendFactor::SrcAlpha:
        return VK_BLEND_FACTOR_SRC_ALPHA;
    case BlendFactor::OneMinusSrcAlpha:
        return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::DstColor:
        return VK_BLEND_FACTOR_DST_COLOR;
    }
    return VK_BLEND_FACTOR_ONE;
}

void VulkanRendererAPI::Init()
{
    TE_CORE_INFO("[Vulkan] Initializing VulkanRendererAPI");
}

bool VulkanRendererAPI::InitHeadless()
{
    if (VulkanContext::GetDevice() == VK_NULL_HANDLE)
        return false;
    Init();
    return true;
}

void VulkanRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    m_ViewportX = StaticCast<int>(x);
    m_ViewportY = StaticCast<int>(y);
    m_ViewportW = StaticCast<int>(width);
    m_ViewportH = StaticCast<int>(height);

    if (width > 0 && height > 0)
    {
        VkExtent2D currentExtent = VulkanContext::GetSwapChainExtent();
        if (width != currentExtent.width || height != currentExtent.height)
        {
            VulkanContext::RecreateSwapChain(width, height);
        }
    }

    if (VulkanContext::IsFrameInProgress())
    {
        VkCommandBuffer cmdBuffer = VulkanContext::GetCurrentCommandBuffer();
        if (cmdBuffer != VK_NULL_HANDLE)
        {
            VkViewport viewport{};
            viewport.x = StaticCast<float>(x);
            viewport.y = StaticCast<float>(y);
            viewport.width = StaticCast<float>(width);
            viewport.height = StaticCast<float>(height);
            viewport.minDepth = 0.0f;
            viewport.maxDepth = 1.0f;
            vkCmdSetViewport(cmdBuffer, 0, 1, &viewport);

            VkRect2D scissor{};
            scissor.offset = {StaticCast<int32_t>(x), StaticCast<int32_t>(y)};
            scissor.extent = {width, height};
            vkCmdSetScissor(cmdBuffer, 0, 1, &scissor);
        }
    }
}

void VulkanRendererAPI::SetClearColor(const TEVector4 &color)
{
    m_ClearColor = color;
}

void VulkanRendererAPI::Clear()
{
    // In Vulkan, ensure frame recording is active and swapchain image is acquired
    VulkanContext::BeginFrame();
}

void VulkanRendererAPI::DrawIndexed(uint32_t vao, uint32_t indexCount)
{
    VkCommandBuffer cmdBuffer = VulkanContext::GetCurrentCommandBuffer();
    if (cmdBuffer != VK_NULL_HANDLE && indexCount > 0 && VulkanContext::IsRenderPassActive())
    {
        vkCmdDrawIndexed(cmdBuffer, indexCount, 1, 0, 0, 0);
    }
}

void VulkanRendererAPI::SetBlendMode(int blendMode)
{
    m_BlendMode = blendMode;
    if (blendMode == 1) // Additive
    {
        SetBlendFunc(BlendFactor::One, BlendFactor::One);
    }
    else if (blendMode == 2) // Multiplicative
    {
        SetBlendFunc(BlendFactor::DstColor, BlendFactor::Zero);
    }
    else // Normal
    {
        SetBlendFunc(BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha);
    }
}

void VulkanRendererAPI::Present()
{
    VulkanContext::EndFrameAndPresent();
}

bool VulkanRendererAPI::LoadLoader(void *(*loadProc)(const char *))
{
    if (loadProc)
    {
        volkInitializeCustom(reinterpret_cast<PFN_vkGetInstanceProcAddr>(loadProc));
        return true;
    }
    return volkInitialize() == VK_SUCCESS;
}

TEString VulkanRendererAPI::GetVersionString()
{
    VkPhysicalDevice device = VulkanContext::GetPhysicalDevice();
    if (device != VK_NULL_HANDLE)
    {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(device, &properties);
        uint32_t major = VK_API_VERSION_MAJOR(properties.apiVersion);
        uint32_t minor = VK_API_VERSION_MINOR(properties.apiVersion);
        uint32_t patch = VK_API_VERSION_PATCH(properties.apiVersion);
        return TEString("Vulkan ") + major + "." + minor + "." + patch;
    }
    return "Vulkan 1.3";
}

TEString VulkanRendererAPI::GetGPUVendor()
{
    VkPhysicalDevice device = VulkanContext::GetPhysicalDevice();
    if (device != VK_NULL_HANDLE)
    {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(device, &properties);
        switch (properties.vendorID)
        {
        case 0x10DE:
            return "NVIDIA";
        case 0x1002:
            return "AMD";
        case 0x8086:
            return "Intel";
        case 0x13B5:
            return "ARM";
        case 0x5143:
            return "Qualcomm";
        default:
            return TEString("Vendor ID: ") + properties.vendorID;
        }
    }
    return "Vulkan Vendor";
}

TEString VulkanRendererAPI::GetGPURenderer()
{
    VkPhysicalDevice device = VulkanContext::GetPhysicalDevice();
    if (device != VK_NULL_HANDLE)
    {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(device, &properties);
        return properties.deviceName;
    }
    return "Vulkan Device";
}

void VulkanRendererAPI::GetViewport(int *viewport)
{
    if (viewport)
    {
        viewport[0] = m_ViewportX;
        viewport[1] = m_ViewportY;
        viewport[2] = m_ViewportW;
        viewport[3] = m_ViewportH;
    }
}

void VulkanRendererAPI::GetClearColor(float *color)
{
    if (color)
    {
        color[0] = m_ClearColor.x;
        color[1] = m_ClearColor.y;
        color[2] = m_ClearColor.z;
        color[3] = m_ClearColor.w;
    }
}

void VulkanRendererAPI::ReadPixelsRGBA(int x, int y, int width, int height, void *outPixels)
{
    if (!outPixels || width <= 0 || height <= 0)
        return;

    VkDevice device = VulkanContext::GetDevice();
    VkPhysicalDevice physicalDevice = VulkanContext::GetPhysicalDevice();
    if (device == VK_NULL_HANDLE || physicalDevice == VK_NULL_HANDLE)
        return;

    VkDeviceSize bufferSize = width * height * 4;

    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = bufferSize;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &stagingBuffer) != VK_SUCCESS)
        return;

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, stagingBuffer, &memRequirements);

    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

    uint32_t memoryTypeIndex = UINT32_MAX;
    VkMemoryPropertyFlags properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; ++i)
    {
        if ((memRequirements.memoryTypeBits & (1 << i)) &&
            (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
        {
            memoryTypeIndex = i;
            break;
        }
    }

    if (memoryTypeIndex == UINT32_MAX)
    {
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        return;
    }

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = memoryTypeIndex;

    if (vkAllocateMemory(device, &allocInfo, nullptr, &stagingBufferMemory) != VK_SUCCESS)
    {
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        return;
    }

    vkBindBufferMemory(device, stagingBuffer, stagingBufferMemory, 0);

    // Map memory and copy
    void *data = nullptr;
    if (vkMapMemory(device, stagingBufferMemory, 0, bufferSize, 0, &data) == VK_SUCCESS)
    {
        memcpy(outPixels, data, static_cast<size_t>(bufferSize));
        vkUnmapMemory(device, stagingBufferMemory);
    }

    vkDestroyBuffer(device, stagingBuffer, nullptr);
    vkFreeMemory(device, stagingBufferMemory, nullptr);
}

void VulkanRendererAPI::SetBlendFunc(BlendFactor src, BlendFactor dst)
{
    m_SrcRGB = src;
    m_DstRGB = dst;
    m_SrcAlpha = src;
    m_DstAlpha = dst;
}

void VulkanRendererAPI::SetBlendFuncSeparate(BlendFactor srcRGB, BlendFactor dstRGB, BlendFactor srcAlpha,
                                             BlendFactor dstAlpha)
{
    m_SrcRGB = srcRGB;
    m_DstRGB = dstRGB;
    m_SrcAlpha = srcAlpha;
    m_DstAlpha = dstAlpha;
}
