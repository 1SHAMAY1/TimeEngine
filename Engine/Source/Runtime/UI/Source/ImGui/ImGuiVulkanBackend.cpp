#include "PreRequisites.h"
#include "ImGuiVulkanBackend.hpp"
#include "Log.h"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include <volk.h>
#include "imgui.h"
#include "backends/imgui_impl_vulkan.h"

namespace
{
static VkDescriptorPool s_UIDescriptorPool = VK_NULL_HANDLE;
static VkRenderPass s_UIRenderPass = VK_NULL_HANDLE;
static TEArray<VkFramebuffer> s_UIFramebuffers;
static TEMap<VkImageView, VkDescriptorSet> s_TextureDescriptors;
static TEArray<VkDescriptorSet> s_PendingDescriptorDeletions;
static TEMutex s_TextureDescriptorMutex;

static void CheckVkResult(VkResult err)
{
    if (err == 0)
        return;
    TE_CORE_ERROR("[Vulkan UI ImGui] Error: VkResult = {0}", (int)err);
}
} // namespace

bool ImGuiVulkanBackend::Init(void *nativeWindow)
{
    (void)nativeWindow;
    if (m_Initialized)
        return true;

    VkDevice device = VulkanContext::GetDevice();
    VkPhysicalDevice physicalDevice = VulkanContext::GetPhysicalDevice();
    VkInstance instance = VulkanContext::GetInstance();
    VkQueue graphicsQueue = VulkanContext::GetGraphicsQueue();

    if (device == VK_NULL_HANDLE || physicalDevice == VK_NULL_HANDLE || instance == VK_NULL_HANDLE)
    {
        TE_CORE_ERROR("[Vulkan UI] VulkanContext is not initialized.");
        return false;
    }

    // Ensure Volk function pointers are fully initialized for this translation unit / module
    volkInitialize();
    volkLoadInstance(instance);
    volkLoadDevice(device);

    // 1. Create Descriptor Pool for ImGui
    VkDescriptorPoolSize pool_sizes[] = {{VK_DESCRIPTOR_TYPE_SAMPLER, 1000},
                                         {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000},
                                         {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000},
                                         {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000},
                                         {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000},
                                         {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000},
                                         {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000},
                                         {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000},
                                         {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000},
                                         {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000},
                                         {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000}};
    const uint32_t poolSizeCount = static_cast<uint32_t>(sizeof(pool_sizes) / sizeof(pool_sizes[0]));

    VkDescriptorPoolCreateInfo pool_info = {};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool_info.maxSets = 1000 * poolSizeCount;
    pool_info.poolSizeCount = poolSizeCount;
    pool_info.pPoolSizes = pool_sizes;
    if (vkCreateDescriptorPool(device, &pool_info, nullptr, &s_UIDescriptorPool) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan UI] Failed to create descriptor pool for ImGui.");
        return false;
    }

    // 2. Create RenderPass for ImGui UI overlay
    VkAttachmentDescription attachment = {};
    attachment.format = VulkanContext::GetSwapChainImageFormat();
    attachment.samples = VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference color_attachment = {};
    color_attachment.attachment = 0;
    color_attachment.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &color_attachment;

    VkSubpassDependency dependency = {};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rp_info = {};
    rp_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rp_info.attachmentCount = 1;
    rp_info.pAttachments = &attachment;
    rp_info.subpassCount = 1;
    rp_info.pSubpasses = &subpass;
    rp_info.dependencyCount = 1;
    rp_info.pDependencies = &dependency;
    if (vkCreateRenderPass(device, &rp_info, nullptr, &s_UIRenderPass) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan UI] Failed to create render pass for ImGui.");
        return false;
    }

    // 3. Create UI Framebuffers for each swapchain image view
    const auto &imageViews = VulkanContext::GetSwapChainImageViews();
    VkExtent2D extent = VulkanContext::GetSwapChainExtent();
    s_UIFramebuffers.Resize(imageViews.Num());
    for (size_t i = 0; i < imageViews.Num(); ++i)
    {
        VkImageView attachView = imageViews[i];
        VkFramebufferCreateInfo fb_info{};
        fb_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fb_info.renderPass = s_UIRenderPass;
        fb_info.attachmentCount = 1;
        fb_info.pAttachments = &attachView;
        fb_info.width = extent.width;
        fb_info.height = extent.height;
        fb_info.layers = 1;
        if (vkCreateFramebuffer(device, &fb_info, nullptr, &s_UIFramebuffers[i]) != VK_SUCCESS)
        {
            TE_CORE_ERROR("[Vulkan UI] Failed to create UI framebuffer for swapchain image [{0}].", i);
            return false;
        }
    }

    // 4. Init ImGui Vulkan
    VulkanQueueFamilyIndices indices = VulkanContext::FindQueueFamilies(physicalDevice);
    ImGui_ImplVulkan_InitInfo init_info = {};
    init_info.Instance = instance;
    init_info.PhysicalDevice = physicalDevice;
    init_info.Device = device;
    init_info.QueueFamily = static_cast<uint32_t>(indices.GraphicsFamily);
    init_info.Queue = graphicsQueue;
    init_info.PipelineCache = VK_NULL_HANDLE;
    init_info.DescriptorPool = s_UIDescriptorPool;
    init_info.PipelineInfoMain.RenderPass = s_UIRenderPass;
    init_info.PipelineInfoMain.Subpass = 0;
    init_info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    init_info.MinImageCount = 2;
    init_info.ImageCount = static_cast<uint32_t>(VulkanContext::GetSwapChainImages().Num());
    init_info.CheckVkResultFn = CheckVkResult;

    if (!ImGui_ImplVulkan_Init(&init_info))
    {
        TE_CORE_ERROR("[Vulkan UI] ImGui_ImplVulkan_Init failed.");
        return false;
    }

    m_Initialized = true;
    return true;
}

void ImGuiVulkanBackend::Shutdown()
{
    if (m_Initialized)
    {
        VkDevice device = VulkanContext::GetDevice();
        if (s_UIDescriptorPool != VK_NULL_HANDLE)
        {
            ImGui_ImplVulkan_Shutdown();
        }

        if (device != VK_NULL_HANDLE)
        {
            {
                TELockGuard<TEMutex> lock(s_TextureDescriptorMutex);
                for (size_t i = 0; i < s_PendingDescriptorDeletions.Num(); ++i)
                {
                    if (s_PendingDescriptorDeletions[i] != VK_NULL_HANDLE)
                    {
                        ImGui_ImplVulkan_RemoveTexture(s_PendingDescriptorDeletions[i]);
                    }
                }
                s_PendingDescriptorDeletions.Clear();
                s_TextureDescriptors.Clear();
            }

            for (size_t i = 0; i < s_UIFramebuffers.Num(); ++i)
            {
                if (s_UIFramebuffers[i] != VK_NULL_HANDLE)
                {
                    vkDestroyFramebuffer(device, s_UIFramebuffers[i], nullptr);
                }
            }
            s_UIFramebuffers.Clear();

            if (s_UIRenderPass != VK_NULL_HANDLE)
            {
                vkDestroyRenderPass(device, s_UIRenderPass, nullptr);
                s_UIRenderPass = VK_NULL_HANDLE;
            }
            if (s_UIDescriptorPool != VK_NULL_HANDLE)
            {
                vkDestroyDescriptorPool(device, s_UIDescriptorPool, nullptr);
                s_UIDescriptorPool = VK_NULL_HANDLE;
            }
        }
        m_Initialized = false;
    }
}

void ImGuiVulkanBackend::PrepareFrame()
{
    if (m_Initialized)
    {
        {
            TELockGuard<TEMutex> lock(s_TextureDescriptorMutex);
            for (size_t i = 0; i < s_PendingDescriptorDeletions.Num(); ++i)
            {
                if (s_PendingDescriptorDeletions[i] != VK_NULL_HANDLE)
                {
                    ImGui_ImplVulkan_RemoveTexture(s_PendingDescriptorDeletions[i]);
                }
            }
            s_PendingDescriptorDeletions.Clear();
        }

        ImGui_ImplVulkan_NewFrame();
    }
}

void ImGuiVulkanBackend::RenderDrawData(void *drawData)
{
    if (drawData && m_Initialized)
    {
        VkCommandBuffer cmdBuffer = VulkanContext::GetCurrentCommandBuffer();
        uint32_t imageIndex = VulkanContext::GetCurrentImageIndex();
        const auto &imageViews = VulkanContext::GetSwapChainImageViews();
        VkExtent2D extent = VulkanContext::GetSwapChainExtent();
        VkDevice device = VulkanContext::GetDevice();

        // Dynamically recreate UI framebuffers if swapchain size/views changed
        static VkExtent2D s_LastExtent = {0, 0};
        if (s_UIFramebuffers.Num() != imageViews.Num() || s_LastExtent.width != extent.width ||
            s_LastExtent.height != extent.height)
        {
            for (size_t i = 0; i < s_UIFramebuffers.Num(); ++i)
            {
                if (s_UIFramebuffers[i] != VK_NULL_HANDLE)
                    vkDestroyFramebuffer(device, s_UIFramebuffers[i], nullptr);
            }
            s_UIFramebuffers.Resize(imageViews.Num());
            for (size_t i = 0; i < imageViews.Num(); ++i)
            {
                VkImageView attachView = imageViews[i];
                VkFramebufferCreateInfo fb_info{};
                fb_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
                fb_info.renderPass = s_UIRenderPass;
                fb_info.attachmentCount = 1;
                fb_info.pAttachments = &attachView;
                fb_info.width = extent.width;
                fb_info.height = extent.height;
                fb_info.layers = 1;
                vkCreateFramebuffer(device, &fb_info, nullptr, &s_UIFramebuffers[i]);
            }
            s_LastExtent = extent;
        }

        if (cmdBuffer != VK_NULL_HANDLE && s_UIRenderPass != VK_NULL_HANDLE && imageIndex < s_UIFramebuffers.Num())
        {
            ImDrawData *imDrawData = StaticCast<ImDrawData *>(drawData);

            // 1. Update font atlas / textures outside the render pass recording
            if (imDrawData && imDrawData->Textures != nullptr)
            {
                for (ImTextureData *tex : *imDrawData->Textures)
                {
                    if (tex && tex->Status != ImTextureStatus_OK)
                    {
                        ImGui_ImplVulkan_UpdateTexture(tex);
                    }
                }
            }

            // 2. Begin UI render pass and submit ImGui draw lists
            VkRenderPassBeginInfo rpBeginInfo{};
            rpBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            rpBeginInfo.renderPass = s_UIRenderPass;
            rpBeginInfo.framebuffer = s_UIFramebuffers[imageIndex];
            rpBeginInfo.renderArea.offset = {0, 0};
            rpBeginInfo.renderArea.extent = extent;
            VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};
            rpBeginInfo.clearValueCount = 1;
            rpBeginInfo.pClearValues = &clearColor;

            vkCmdBeginRenderPass(cmdBuffer, &rpBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
            ImGui_ImplVulkan_RenderDrawData(imDrawData, cmdBuffer);
            vkCmdEndRenderPass(cmdBuffer);
        }
    }
}

void *ImGuiVulkanBackend::GetTextureID(void *userTextureId)
{
    if (!userTextureId || !m_Initialized)
        return nullptr;

    TELockGuard<TEMutex> lock(s_TextureDescriptorMutex);

    VkImageView imageView = ReinterpretCast<VkImageView>(userTextureId);
    VkDescriptorSet *cachedSet = s_TextureDescriptors.Find(imageView);
    if (cachedSet && *cachedSet != VK_NULL_HANDLE)
    {
        return StaticCast<void *>(*cachedSet);
    }

    VkDescriptorSet descriptorSet = ImGui_ImplVulkan_AddTexture(imageView, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    if (descriptorSet != VK_NULL_HANDLE)
    {
        s_TextureDescriptors.Add(imageView, descriptorSet);
    }
    return StaticCast<void *>(descriptorSet);
}

void ImGuiVulkanBackend::InvalidateTexture(void *userTextureId)
{
    if (!userTextureId || !m_Initialized)
        return;

    TELockGuard<TEMutex> lock(s_TextureDescriptorMutex);

    VkImageView imageView = ReinterpretCast<VkImageView>(userTextureId);
    VkDescriptorSet *cachedSet = s_TextureDescriptors.Find(imageView);
    if (cachedSet && *cachedSet != VK_NULL_HANDLE)
    {
        s_PendingDescriptorDeletions.Add(*cachedSet);
        s_TextureDescriptors.Remove(imageView);
    }
}
