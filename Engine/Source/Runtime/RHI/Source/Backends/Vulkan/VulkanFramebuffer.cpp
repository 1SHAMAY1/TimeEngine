#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanFramebuffer.hpp"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "Log.h"

static void DestroyVkFramebufferDeferred(uint64_t handle, uint64_t /*aux*/)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && handle != 0u)
        vkDestroyFramebuffer(device, ReinterpretCast<VkFramebuffer>(handle), nullptr);
}

static void DestroyVkImageViewDeferred(uint64_t handle, uint64_t /*aux*/)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && handle != 0u)
        vkDestroyImageView(device, ReinterpretCast<VkImageView>(handle), nullptr);
}

static void DestroyVkImageDeferred(uint64_t handle, uint64_t /*aux*/)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && handle != 0u)
        vkDestroyImage(device, ReinterpretCast<VkImage>(handle), nullptr);
}

static void FreeVkMemoryDeferred(uint64_t handle, uint64_t /*aux*/)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && handle != 0u)
        vkFreeMemory(device, ReinterpretCast<VkDeviceMemory>(handle), nullptr);
}

static void RetireVulkanFramebufferResources(VkImageView &colorView, VkFramebuffer &fb, VkImage &colorImg,
                                             VkDeviceMemory &colorMem, VkImage &depthImg, VkDeviceMemory &depthMem)
{
    // Strict one-way RHI lifetime: never call into UI/TimeGUI from RHI.
    // Any future Vulkan UI backend caching descriptor sets must invalidate via a UI-side hook.
    if (colorView != VK_NULL_HANDLE)
    {
        RHIDeferredDestroyQueue::Enqueue(DestroyVkImageViewDeferred, ReinterpretCast<uint64_t>(colorView));
        colorView = VK_NULL_HANDLE;
    }
    if (fb != VK_NULL_HANDLE)
    {
        RHIDeferredDestroyQueue::Enqueue(DestroyVkFramebufferDeferred, ReinterpretCast<uint64_t>(fb));
        fb = VK_NULL_HANDLE;
    }
    if (colorImg != VK_NULL_HANDLE)
    {
        RHIDeferredDestroyQueue::Enqueue(DestroyVkImageDeferred, ReinterpretCast<uint64_t>(colorImg));
        colorImg = VK_NULL_HANDLE;
    }
    if (colorMem != VK_NULL_HANDLE)
    {
        RHIDeferredDestroyQueue::Enqueue(FreeVkMemoryDeferred, ReinterpretCast<uint64_t>(colorMem));
        colorMem = VK_NULL_HANDLE;
    }
    if (depthImg != VK_NULL_HANDLE)
    {
        RHIDeferredDestroyQueue::Enqueue(DestroyVkImageDeferred, ReinterpretCast<uint64_t>(depthImg));
        depthImg = VK_NULL_HANDLE;
    }
    if (depthMem != VK_NULL_HANDLE)
    {
        RHIDeferredDestroyQueue::Enqueue(FreeVkMemoryDeferred, ReinterpretCast<uint64_t>(depthMem));
        depthMem = VK_NULL_HANDLE;
    }
}

VulkanFramebuffer::VulkanFramebuffer(const FramebufferSpecification &spec) : m_Specification(spec) { Invalidate(); }

VulkanFramebuffer::~VulkanFramebuffer()
{
    RetireVulkanFramebufferResources(m_ColorImageView, m_Framebuffer, m_ColorImage, m_ColorMemory, m_DepthImage,
                                     m_DepthMemory);
}

void VulkanFramebuffer::Invalidate()
{
    VkDevice device = VulkanContext::GetDevice();
    if (device == VK_NULL_HANDLE)
    {
        return;
    }

    RetireVulkanFramebufferResources(m_ColorImageView, m_Framebuffer, m_ColorImage, m_ColorMemory, m_DepthImage,
                                     m_DepthMemory);

    if (m_Specification.Width == 0 || m_Specification.Height == 0)
        return;

    // 1. Create color attachment image
    VkImageCreateInfo colorImageInfo{};
    colorImageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    colorImageInfo.imageType = VK_IMAGE_TYPE_2D;
    colorImageInfo.extent.width = m_Specification.Width;
    colorImageInfo.extent.height = m_Specification.Height;
    colorImageInfo.extent.depth = 1;
    colorImageInfo.mipLevels = 1;
    colorImageInfo.arrayLayers = 1;
    colorImageInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
    colorImageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    colorImageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorImageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    colorImageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    colorImageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(device, &colorImageInfo, nullptr, &m_ColorImage) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Error: Failed to create framebuffer color attachment image");
        return;
    }

    // 2. Allocate & Bind memory for color attachment image
    VkMemoryRequirements memRequirements{};
    vkGetImageMemoryRequirements(device, m_ColorImage, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex =
        VulkanContext::FindMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &m_ColorMemory) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Error: Failed to allocate framebuffer color attachment memory");
        vkDestroyImage(device, m_ColorImage, nullptr);
        m_ColorImage = VK_NULL_HANDLE;
        return;
    }

    vkBindImageMemory(device, m_ColorImage, m_ColorMemory, 0);

    // 3. Create color image view
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = m_ColorImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    if (vkCreateImageView(device, &viewInfo, nullptr, &m_ColorImageView) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Error: Failed to create framebuffer color attachment image view");
        return;
    }
}

void VulkanFramebuffer::Bind()
{
    // Handled via RenderPass command buffer recording
}

void VulkanFramebuffer::Unbind() {}

void VulkanFramebuffer::Resize(uint32_t width, uint32_t height)
{
    m_Specification.Width = width;
    m_Specification.Height = height;
    Invalidate();
}

bool VulkanFramebuffer::ReadPixels(uint32_t attachmentIndex, TEArray<uint8> &outRGBA)
{
    (void)outRGBA;
    if (attachmentIndex != 0 || m_ColorImage == VK_NULL_HANDLE)
        return false;
    if (m_Specification.Width == 0 || m_Specification.Height == 0)
        return false;
    TE_CORE_WARN("[Vulkan] VulkanFramebuffer::ReadPixels requires a staging buffer transfer helper.");
    return false;
}
