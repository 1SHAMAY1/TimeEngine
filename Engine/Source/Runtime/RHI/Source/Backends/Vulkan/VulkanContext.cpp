#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "Settings/GeneralEngineSettings.hpp"
#include "Log.h"
#include "MathUtils.hpp"
#include <GLFW/glfw3.h>

bool VulkanContext::Init(void *windowHandle)
{
    if (s_Initialized)
        return true;

    s_WindowHandle = windowHandle;
    TE_CORE_INFO("[Vulkan] Initializing Volk Loader and VulkanContext...");

    if (volkInitialize() != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Failed to initialize Volk! Vulkan driver may not be installed on this system.");
        return false;
    }

    if (!CreateInstance())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create Vulkan Instance.");
        return false;
    }

    if (!CreateSurface())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create Window Surface.");
        return false;
    }

    if (!SelectPhysicalDevice())
    {
        TE_CORE_ERROR("[Vulkan] Failed to find a suitable Physical Device (GPU).");
        return false;
    }

    if (!CreateLogicalDevice())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create Logical Device.");
        return false;
    }

    int width = 1280, height = 720;
    if (s_WindowHandle)
    {
        glfwGetFramebufferSize(static_cast<GLFWwindow *>(s_WindowHandle), &width, &height);
    }

    if (!CreateSwapChain(static_cast<uint32_t>(width), static_cast<uint32_t>(height)))
    {
        TE_CORE_ERROR("[Vulkan] Failed to create SwapChain.");
        return false;
    }

    if (!CreateImageViews())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create SwapChain Image Views.");
        return false;
    }

    if (!CreateCommandPool())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create Command Pool.");
        return false;
    }

    if (!CreateCommandBuffers())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create Command Buffers.");
        return false;
    }

    if (!CreateSyncObjects())
    {
        TE_CORE_ERROR("[Vulkan] Failed to create Synchronization Objects.");
        return false;
    }

    s_Initialized = true;
    TE_CORE_INFO("[Vulkan] VulkanContext initialized successfully.");
    return true;
}

void VulkanContext::Shutdown()
{
    if (!s_Initialized)
        return;

    TE_CORE_INFO("[Vulkan] Shutting down VulkanContext...");

    if (s_Device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(s_Device);
    }

    RHIDeferredDestroyQueue::FlushAll();

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
    {
        if (i < s_RenderFinishedSemaphores.Num() && s_RenderFinishedSemaphores[i] != VK_NULL_HANDLE)
            vkDestroySemaphore(s_Device, s_RenderFinishedSemaphores[i], nullptr);
        if (i < s_ImageAvailableSemaphores.Num() && s_ImageAvailableSemaphores[i] != VK_NULL_HANDLE)
            vkDestroySemaphore(s_Device, s_ImageAvailableSemaphores[i], nullptr);
        if (i < s_InFlightFences.Num() && s_InFlightFences[i] != VK_NULL_HANDLE)
            vkDestroyFence(s_Device, s_InFlightFences[i], nullptr);
    }
    s_RenderFinishedSemaphores.Clear();
    s_ImageAvailableSemaphores.Clear();
    s_InFlightFences.Clear();

    CleanupSwapChain();

    if (s_UploadCommandPool != VK_NULL_HANDLE)
    {
        vkDestroyCommandPool(s_Device, s_UploadCommandPool, nullptr);
        s_UploadCommandPool = VK_NULL_HANDLE;
    }

    if (s_CommandPool != VK_NULL_HANDLE)
    {
        vkDestroyCommandPool(s_Device, s_CommandPool, nullptr);
        s_CommandPool = VK_NULL_HANDLE;
    }

    if (s_Device != VK_NULL_HANDLE)
    {
        vkDestroyDevice(s_Device, nullptr);
        s_Device = VK_NULL_HANDLE;
    }

    if (s_Surface != VK_NULL_HANDLE)
    {
        vkDestroySurfaceKHR(s_Instance, s_Surface, nullptr);
        s_Surface = VK_NULL_HANDLE;
    }

    if (s_Instance != VK_NULL_HANDLE)
    {
        vkDestroyInstance(s_Instance, nullptr);
        s_Instance = VK_NULL_HANDLE;
    }

    s_Initialized = false;
    TE_CORE_INFO("[Vulkan] VulkanContext shutdown complete.");
}

bool VulkanContext::CreateInstance()
{
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "TimeEngine";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "TimeEngine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_3;

    uint32_t glfwExtensionCount = 0;
    const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    TEArray<const char *> extensions;
    if (glfwExtensions && glfwExtensionCount > 0)
    {
        for (uint32_t i = 0; i < glfwExtensionCount; ++i)
            extensions.Add(glfwExtensions[i]);
    }
    else
    {
        extensions.Add(VK_KHR_SURFACE_EXTENSION_NAME);
#if defined(TE_PLATFORM_WINDOWS)
        extensions.Add("VK_KHR_win32_surface");
#endif
    }

    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.Num());
    createInfo.ppEnabledExtensionNames = extensions.GetData();

    VkResult result = vkCreateInstance(&createInfo, nullptr, &s_Instance);
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkCreateInstance failed with code: {0}", (int)result);
        return false;
    }

    volkLoadInstance(s_Instance);
    return true;
}

bool VulkanContext::CreateSurface()
{
    if (!s_WindowHandle)
        return false;

    VkResult result =
        glfwCreateWindowSurface(s_Instance, static_cast<GLFWwindow *>(s_WindowHandle), nullptr, &s_Surface);
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] glfwCreateWindowSurface failed with code: {0}", (int)result);
        return false;
    }
    return true;
}

VulkanQueueFamilyIndices VulkanContext::FindQueueFamilies(VkPhysicalDevice device)
{
    VulkanQueueFamilyIndices indices;

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

    TEArray<VkQueueFamilyProperties> queueFamilies;
    queueFamilies.Resize(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.GetData());

    for (uint32_t i = 0; i < queueFamilyCount; ++i)
    {
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
        {
            indices.GraphicsFamily = static_cast<int32_t>(i);
        }

        VkBool32 presentSupport = false;
        if (s_Surface != VK_NULL_HANDLE)
        {
            vkGetPhysicalDeviceSurfaceSupportKHR(device, i, s_Surface, &presentSupport);
            if (presentSupport)
            {
                indices.PresentFamily = static_cast<int32_t>(i);
            }
        }

        if (indices.IsComplete())
            break;
    }

    return indices;
}

VulkanSwapChainSupportDetails VulkanContext::QuerySwapChainSupport(VkPhysicalDevice device)
{
    VulkanSwapChainSupportDetails details;

    if (s_Surface == VK_NULL_HANDLE)
        return details;

    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, s_Surface, &details.Capabilities);

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, s_Surface, &formatCount, nullptr);
    if (formatCount > 0)
    {
        details.Formats.Resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, s_Surface, &formatCount, details.Formats.GetData());
    }

    uint32_t presentModeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, s_Surface, &presentModeCount, nullptr);
    if (presentModeCount > 0)
    {
        details.PresentModes.Resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, s_Surface, &presentModeCount, details.PresentModes.GetData());
    }

    return details;
}

bool VulkanContext::SelectPhysicalDevice()
{
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(s_Instance, &deviceCount, nullptr);
    if (deviceCount == 0)
    {
        TE_CORE_ERROR("[Vulkan] No GPUs with Vulkan support found.");
        return false;
    }

    TEArray<VkPhysicalDevice> devices;
    devices.Resize(deviceCount);
    vkEnumeratePhysicalDevices(s_Instance, &deviceCount, devices.GetData());

    VkPhysicalDevice fallbackDevice = VK_NULL_HANDLE;

    for (uint32_t i = 0; i < deviceCount; ++i)
    {
        VkPhysicalDevice device = devices[i];
        VulkanQueueFamilyIndices indices = FindQueueFamilies(device);

        uint32_t extensionCount = 0;
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);
        TEArray<VkExtensionProperties> availableExtensions;
        availableExtensions.Resize(extensionCount);
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.GetData());

        bool swapChainSupportAdequate = false;
        VulkanSwapChainSupportDetails swapChainSupport = QuerySwapChainSupport(device);
        swapChainSupportAdequate = !swapChainSupport.Formats.IsEmpty() && !swapChainSupport.PresentModes.IsEmpty();

        if (indices.IsComplete() && swapChainSupportAdequate)
        {
            VkPhysicalDeviceProperties properties;
            vkGetPhysicalDeviceProperties(device, &properties);

            if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
            {
                s_PhysicalDevice = device;
                TE_CORE_INFO("[Vulkan] Selected Discrete GPU: {0}", properties.deviceName);
                return true;
            }
            else if (fallbackDevice == VK_NULL_HANDLE)
            {
                fallbackDevice = device;
            }
        }
    }

    if (fallbackDevice != VK_NULL_HANDLE)
    {
        s_PhysicalDevice = fallbackDevice;
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(s_PhysicalDevice, &properties);
        TE_CORE_INFO("[Vulkan] Selected Fallback GPU: {0}", properties.deviceName);
        return true;
    }

    return false;
}

bool VulkanContext::CreateLogicalDevice()
{
    VulkanQueueFamilyIndices indices = FindQueueFamilies(s_PhysicalDevice);

    TEArray<VkDeviceQueueCreateInfo> queueCreateInfos;
    TESet<int32_t> uniqueQueueFamilies = {indices.GraphicsFamily, indices.PresentFamily};

    float queuePriority = 1.0f;
    for (int32_t queueFamily : uniqueQueueFamilies)
    {
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = static_cast<uint32_t>(queueFamily);
        queueCreateInfo.queueCount = 1;
        queueCreateInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos.Add(queueCreateInfo);
    }

    VkPhysicalDeviceFeatures deviceFeatures{};
    deviceFeatures.samplerAnisotropy = VK_TRUE;

    TEArray<const char *> deviceExtensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.Num());
    createInfo.pQueueCreateInfos = queueCreateInfos.GetData();
    createInfo.pEnabledFeatures = &deviceFeatures;
    createInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.Num());
    createInfo.ppEnabledExtensionNames = deviceExtensions.GetData();

    VkResult result = vkCreateDevice(s_PhysicalDevice, &createInfo, nullptr, &s_Device);
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkCreateDevice failed with code: {0}", (int)result);
        return false;
    }

    volkLoadDevice(s_Device);

    vkGetDeviceQueue(s_Device, static_cast<uint32_t>(indices.GraphicsFamily), 0, &s_GraphicsQueue);
    vkGetDeviceQueue(s_Device, static_cast<uint32_t>(indices.PresentFamily), 0, &s_PresentQueue);

    return true;
}

bool VulkanContext::CreateSwapChain(uint32_t width, uint32_t height)
{
    VulkanSwapChainSupportDetails swapChainSupport = QuerySwapChainSupport(s_PhysicalDevice);

    VkSurfaceFormatKHR surfaceFormat = swapChainSupport.Formats[0];
    for (const auto &availableFormat : swapChainSupport.Formats)
    {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_UNORM &&
            availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            surfaceFormat = availableFormat;
            break;
        }
    }

    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    const EVSyncMode vsyncMode = GeneralEngineSettings::Get().GetVSyncMode();
    if (vsyncMode == EVSyncMode::Off)
    {
        for (const auto &availablePresentMode : swapChainSupport.PresentModes)
        {
            if (availablePresentMode == VK_PRESENT_MODE_IMMEDIATE_KHR)
            {
                presentMode = availablePresentMode;
                break;
            }
            if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR)
            {
                presentMode = availablePresentMode;
            }
        }
    }
    s_ActiveSwapChainVSyncMode = vsyncMode;

    VkExtent2D extent = {width, height};
    if (swapChainSupport.Capabilities.currentExtent.width != 0xFFFFFFFF)
    {
        extent = swapChainSupport.Capabilities.currentExtent;
    }
    else
    {
        extent.width = Clamp(extent.width, swapChainSupport.Capabilities.minImageExtent.width,
                             swapChainSupport.Capabilities.maxImageExtent.width);
        extent.height = Clamp(extent.height, swapChainSupport.Capabilities.minImageExtent.height,
                              swapChainSupport.Capabilities.maxImageExtent.height);
    }

    uint32_t imageCount = swapChainSupport.Capabilities.minImageCount + 1;
    if (swapChainSupport.Capabilities.maxImageCount > 0 && imageCount > swapChainSupport.Capabilities.maxImageCount)
    {
        imageCount = swapChainSupport.Capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = s_Surface;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (swapChainSupport.Capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)
        createInfo.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

    VulkanQueueFamilyIndices indices = FindQueueFamilies(s_PhysicalDevice);
    uint32_t queueFamilyIndices[] = {static_cast<uint32_t>(indices.GraphicsFamily),
                                     static_cast<uint32_t>(indices.PresentFamily)};

    if (indices.GraphicsFamily != indices.PresentFamily)
    {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    }
    else
    {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }

    createInfo.preTransform = swapChainSupport.Capabilities.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;
    createInfo.oldSwapchain = VK_NULL_HANDLE;

    VkResult result = vkCreateSwapchainKHR(s_Device, &createInfo, nullptr, &s_SwapChain);
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkCreateSwapchainKHR failed with code: {0}", (int)result);
        return false;
    }

    s_SwapChainImageFormat = surfaceFormat.format;
    s_SwapChainExtent = extent;

    vkGetSwapchainImagesKHR(s_Device, s_SwapChain, &imageCount, nullptr);
    s_SwapChainImages.Resize(imageCount);
    vkGetSwapchainImagesKHR(s_Device, s_SwapChain, &imageCount, s_SwapChainImages.GetData());

    return true;
}

bool VulkanContext::CreateImageViews()
{
    s_SwapChainImageViews.Resize(s_SwapChainImages.Num());

    for (uint32_t i = 0; i < s_SwapChainImages.Num(); ++i)
    {
        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = s_SwapChainImages[i];
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = s_SwapChainImageFormat;
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        createInfo.subresourceRange.baseMipLevel = 0;
        createInfo.subresourceRange.levelCount = 1;
        createInfo.subresourceRange.baseArrayLayer = 0;
        createInfo.subresourceRange.layerCount = 1;

        VkResult result = vkCreateImageView(s_Device, &createInfo, nullptr, &s_SwapChainImageViews[i]);
        if (result != VK_SUCCESS)
        {
            TE_CORE_ERROR("[Vulkan] vkCreateImageView [{0}] failed with code: {1}", i, (int)result);
            return false;
        }
    }
    return true;
}

bool VulkanContext::CreateCommandPool()
{
    VulkanQueueFamilyIndices queueFamilyIndices = FindQueueFamilies(s_PhysicalDevice);

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = StaticCast<uint32_t>(queueFamilyIndices.GraphicsFamily);

    VkResult result = vkCreateCommandPool(s_Device, &poolInfo, nullptr, &s_CommandPool);
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkCreateCommandPool failed with code: {0}", (int)result);
        return false;
    }

    // Dedicated pool for asset uploads and staging buffers
    VkCommandPoolCreateInfo uploadPoolInfo{};
    uploadPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    uploadPoolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT | VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    uploadPoolInfo.queueFamilyIndex = StaticCast<uint32_t>(queueFamilyIndices.GraphicsFamily);

    result = vkCreateCommandPool(s_Device, &uploadPoolInfo, nullptr, &s_UploadCommandPool);
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Failed to create upload command pool!");
        return false;
    }

    return true;
}

bool VulkanContext::CreateCommandBuffers()
{
    s_CommandBuffers.Resize(MAX_FRAMES_IN_FLIGHT);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = s_CommandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = MAX_FRAMES_IN_FLIGHT;

    VkResult result = vkAllocateCommandBuffers(s_Device, &allocInfo, s_CommandBuffers.GetData());
    if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkAllocateCommandBuffers failed with code: {0}", (int)result);
        return false;
    }
    return true;
}

bool VulkanContext::CreateSyncObjects()
{
    s_ImageAvailableSemaphores.Resize(MAX_FRAMES_IN_FLIGHT);
    s_RenderFinishedSemaphores.Resize(MAX_FRAMES_IN_FLIGHT);
    s_InFlightFences.Resize(MAX_FRAMES_IN_FLIGHT);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
    {
        if (vkCreateSemaphore(s_Device, &semaphoreInfo, nullptr, &s_ImageAvailableSemaphores[i]) != VK_SUCCESS ||
            vkCreateSemaphore(s_Device, &semaphoreInfo, nullptr, &s_RenderFinishedSemaphores[i]) != VK_SUCCESS ||
            vkCreateFence(s_Device, &fenceInfo, nullptr, &s_InFlightFences[i]) != VK_SUCCESS)
        {
            TE_CORE_ERROR("[Vulkan] Failed to create sync objects for frame [{0}].", i);
            return false;
        }
    }
    return true;
}

void VulkanContext::CleanupSwapChain()
{
    for (size_t i = 0; i < s_SwapChainImageViews.Num(); ++i)
    {
        if (s_SwapChainImageViews[i] != VK_NULL_HANDLE)
            vkDestroyImageView(s_Device, s_SwapChainImageViews[i], nullptr);
    }
    s_SwapChainImageViews.Clear();

    if (s_SwapChain != VK_NULL_HANDLE)
    {
        vkDestroySwapchainKHR(s_Device, s_SwapChain, nullptr);
        s_SwapChain = VK_NULL_HANDLE;
    }
}

void VulkanContext::RecreateSwapChain(uint32_t width, uint32_t height)
{
    if (s_Device == VK_NULL_HANDLE || width == 0 || height == 0)
        return;

    vkDeviceWaitIdle(s_Device);

    CleanupSwapChain();
    CreateSwapChain(width, height);
    CreateImageViews();
}

VkCommandBuffer VulkanContext::GetCurrentCommandBuffer()
{
    if (s_CommandBuffers.IsEmpty())
        return VK_NULL_HANDLE;
    return s_CommandBuffers[s_CurrentFrame];
}

bool VulkanContext::AcquireNextImage(uint32_t *outImageIndex)
{
    if (s_Device == VK_NULL_HANDLE || s_SwapChain == VK_NULL_HANDLE)
        return false;

    // Wait indefinitely for GPU to complete previous frame in this slot
    VkResult fenceRes = vkWaitForFences(s_Device, 1, &s_InFlightFences[s_CurrentFrame], VK_TRUE, UINT64_MAX);
    if (fenceRes != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkWaitForFences failed with code: {0}", (int)fenceRes);
        return false;
    }

    VkResult result = vkAcquireNextImageKHR(s_Device, s_SwapChain, UINT64_MAX,
                                            s_ImageAvailableSemaphores[s_CurrentFrame], VK_NULL_HANDLE, outImageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        int fbWidth = 0, fbHeight = 0;
        if (s_WindowHandle)
            glfwGetFramebufferSize(StaticCast<GLFWwindow *>(s_WindowHandle), &fbWidth, &fbHeight);
        if (fbWidth > 0 && fbHeight > 0)
            RecreateSwapChain(StaticCast<uint32_t>(fbWidth), StaticCast<uint32_t>(fbHeight));
        return false;
    }
    else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
    {
        TE_CORE_ERROR("[Vulkan] vkAcquireNextImageKHR failed with error code: {0}", (int)result);
        return false;
    }

    // Only reset fence after we successfully acquire an image for this frame
    vkResetFences(s_Device, 1, &s_InFlightFences[s_CurrentFrame]);
    return true;
}

bool VulkanContext::Present(uint32_t imageIndex)
{
    if (s_Device == VK_NULL_HANDLE || s_SwapChain == VK_NULL_HANDLE)
        return false;

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = &s_RenderFinishedSemaphores[s_CurrentFrame];

    VkSwapchainKHR swapChains[] = {s_SwapChain};
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapChains;
    presentInfo.pImageIndices = &imageIndex;

    VkResult result = vkQueuePresentKHR(s_PresentQueue, &presentInfo);

    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
    {
        int fbWidth = 0, fbHeight = 0;
        if (s_WindowHandle)
            glfwGetFramebufferSize(StaticCast<GLFWwindow *>(s_WindowHandle), &fbWidth, &fbHeight);
        if (fbWidth > 0 && fbHeight > 0)
            RecreateSwapChain(StaticCast<uint32_t>(fbWidth), StaticCast<uint32_t>(fbHeight));
    }
    else if (result != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] vkQueuePresentKHR failed with code: {0}", (int)result);
        return false;
    }

    s_CurrentFrame = (s_CurrentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
    return true;
}

bool VulkanContext::BeginFrame()
{
    if (s_FrameInProgress)
        return true;

    if (s_Device == VK_NULL_HANDLE || s_SwapChain == VK_NULL_HANDLE)
        return false;

    const EVSyncMode desiredVSync = GeneralEngineSettings::Get().GetVSyncMode();
    if (desiredVSync != s_ActiveSwapChainVSyncMode)
    {
        const bool presentModeChanged =
            (desiredVSync == EVSyncMode::Off) != (s_ActiveSwapChainVSyncMode == EVSyncMode::Off);
        if (presentModeChanged && s_SwapChainExtent.width > 0u && s_SwapChainExtent.height > 0u)
            RecreateSwapChain(s_SwapChainExtent.width, s_SwapChainExtent.height);
        else
            s_ActiveSwapChainVSyncMode = desiredVSync;
    }

    if (!AcquireNextImage(&s_CurrentImageIndex))
        return false;

    VkCommandBuffer cmd = GetCurrentCommandBuffer();
    if (cmd == VK_NULL_HANDLE)
        return false;

    vkResetCommandBuffer(cmd, 0);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    if (vkBeginCommandBuffer(cmd, &beginInfo) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Failed to begin recording command buffer!");
        return false;
    }

    s_FrameInProgress = true;
    return true;
}

bool VulkanContext::EndFrameAndPresent()
{
    if (!s_FrameInProgress)
        return false;

    VkCommandBuffer cmd = GetCurrentCommandBuffer();
    if (cmd != VK_NULL_HANDLE)
    {
        if (vkEndCommandBuffer(cmd) != VK_SUCCESS)
        {
            TE_CORE_ERROR("[Vulkan] Failed to end recording command buffer!");
            s_FrameInProgress = false;
            return false;
        }

        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

        VkSemaphore waitSemaphores[] = {s_ImageAvailableSemaphores[s_CurrentFrame]};
        VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = waitSemaphores;
        submitInfo.pWaitDstStageMask = waitStages;

        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &cmd;

        VkSemaphore signalSemaphores[] = {s_RenderFinishedSemaphores[s_CurrentFrame]};
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = signalSemaphores;

        {
            TELockGuard<TEMutex> lock(s_QueueMutex);
            VkResult submitRes = vkQueueSubmit(s_GraphicsQueue, 1, &submitInfo, s_InFlightFences[s_CurrentFrame]);
            if (submitRes != VK_SUCCESS)
            {
                TE_CORE_ERROR("[Vulkan] Failed to submit draw command buffer! Error code: {0}", (int)submitRes);
                s_FrameInProgress = false;
                return false;
            }

            Present(s_CurrentImageIndex);
        }
    }

    s_FrameInProgress = false;
    return true;
}

VkFramebuffer VulkanContext::GetSwapChainFramebuffer(uint32_t index)
{
    if (index < s_SwapChainFramebuffers.Num())
        return s_SwapChainFramebuffers[index];
    return VK_NULL_HANDLE;
}

float VulkanContext::GetRefreshIntervalMs() { return IWindow::GetMonitorRefreshIntervalMs(s_WindowHandle); }

uint32_t VulkanContext::FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties)
{
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(s_PhysicalDevice, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
    {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
        {
            return i;
        }
    }

    TE_CORE_ERROR("[Vulkan] Failed to find suitable memory type!");
    return 0;
}

VkCommandBuffer VulkanContext::BeginSingleTimeCommands()
{
    if (s_Device == VK_NULL_HANDLE || s_UploadCommandPool == VK_NULL_HANDLE)
        return VK_NULL_HANDLE;

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = s_UploadCommandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(s_Device, &allocInfo, &commandBuffer) != VK_SUCCESS)
        return VK_NULL_HANDLE;

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(commandBuffer, &beginInfo);
    return commandBuffer;
}

void VulkanContext::EndSingleTimeCommands(VkCommandBuffer commandBuffer)
{
    if (commandBuffer == VK_NULL_HANDLE || s_Device == VK_NULL_HANDLE || s_GraphicsQueue == VK_NULL_HANDLE)
        return;

    vkEndCommandBuffer(commandBuffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    {
        TELockGuard<TEMutex> lock(s_QueueMutex);
        vkQueueSubmit(s_GraphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(s_GraphicsQueue);
    }

    if (s_UploadCommandPool != VK_NULL_HANDLE)
    {
        vkFreeCommandBuffers(s_Device, s_UploadCommandPool, 1, &commandBuffer);
    }
}
