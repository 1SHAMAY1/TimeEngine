#pragma once
#include "IWindow.hpp"
#include "PreRequisites.h"
#include <volk.h>

struct VulkanQueueFamilyIndices
{
    int32_t GraphicsFamily = -1;
    int32_t PresentFamily = -1;

    bool IsComplete() const { return GraphicsFamily >= 0 && PresentFamily >= 0; }
};

struct VulkanSwapChainSupportDetails
{
    VkSurfaceCapabilitiesKHR Capabilities{};
    TEArray<VkSurfaceFormatKHR> Formats;
    TEArray<VkPresentModeKHR> PresentModes;
};

class VulkanContext
{
public:
    static bool Init(void *windowHandle);
    static void Shutdown();

    static VkInstance GetInstance() { return s_Instance; }
    static VkDevice GetDevice() { return s_Device; }
    static VkPhysicalDevice GetPhysicalDevice() { return s_PhysicalDevice; }
    static VkSurfaceKHR GetSurface() { return s_Surface; }
    static VkQueue GetGraphicsQueue() { return s_GraphicsQueue; }
    static VkQueue GetPresentQueue() { return s_PresentQueue; }
    static VkCommandPool GetCommandPool() { return s_CommandPool; }
    static VkCommandPool GetUploadCommandPool() { return s_UploadCommandPool; }
    static TEMutex &GetQueueMutex() { return s_QueueMutex; }
    static VkSwapchainKHR GetSwapChain() { return s_SwapChain; }
    static VkFormat GetSwapChainImageFormat() { return s_SwapChainImageFormat; }
    static VkExtent2D GetSwapChainExtent() { return s_SwapChainExtent; }
    static const TEArray<VkImageView> &GetSwapChainImageViews() { return s_SwapChainImageViews; }
    static const TEArray<VkImage> &GetSwapChainImages() { return s_SwapChainImages; }
    static uint32_t GetCurrentFrameIndex() { return s_CurrentFrame; }
    static VkCommandBuffer GetCurrentCommandBuffer();

    static void RecreateSwapChain(uint32_t width, uint32_t height);
    static bool AcquireNextImage(uint32_t *outImageIndex);
    static bool Present(uint32_t imageIndex);
    static bool BeginFrame();
    static bool EndFrameAndPresent();
    static bool IsFrameInProgress() { return s_FrameInProgress; }
    static bool IsRenderPassActive() { return s_RenderPassActive; }
    static void SetRenderPassActive(bool active) { s_RenderPassActive = active; }
    static uint32_t GetCurrentImageIndex() { return s_CurrentImageIndex; }
    static VkFramebuffer GetSwapChainFramebuffer(uint32_t index);
    static float GetRefreshIntervalMs();

    static VulkanQueueFamilyIndices FindQueueFamilies(VkPhysicalDevice device);
    static VulkanSwapChainSupportDetails QuerySwapChainSupport(VkPhysicalDevice device);
    static uint32_t FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);
    static VkCommandBuffer BeginSingleTimeCommands();
    static void EndSingleTimeCommands(VkCommandBuffer commandBuffer);

private:
    static bool CreateInstance();
    static bool CreateSurface();
    static bool SelectPhysicalDevice();
    static bool CreateLogicalDevice();
    static bool CreateSwapChain(uint32_t width, uint32_t height);
    static bool CreateImageViews();
    static bool CreateCommandPool();
    static bool CreateCommandBuffers();
    static bool CreateSyncObjects();
    static void CleanupSwapChain();

private:
    inline static VkInstance s_Instance = VK_NULL_HANDLE;
    inline static VkSurfaceKHR s_Surface = VK_NULL_HANDLE;
    inline static VkPhysicalDevice s_PhysicalDevice = VK_NULL_HANDLE;
    inline static VkDevice s_Device = VK_NULL_HANDLE;
    inline static VkQueue s_GraphicsQueue = VK_NULL_HANDLE;
    inline static VkQueue s_PresentQueue = VK_NULL_HANDLE;
    inline static VkCommandPool s_CommandPool = VK_NULL_HANDLE;
    inline static VkCommandPool s_UploadCommandPool = VK_NULL_HANDLE;
    inline static TEMutex s_QueueMutex;

    inline static VkSwapchainKHR s_SwapChain = VK_NULL_HANDLE;
    inline static VkFormat s_SwapChainImageFormat = VK_FORMAT_UNDEFINED;
    inline static VkExtent2D s_SwapChainExtent{};
    inline static TEArray<VkImage> s_SwapChainImages;
    inline static TEArray<VkImageView> s_SwapChainImageViews;

    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
    inline static TEArray<VkCommandBuffer> s_CommandBuffers;
    inline static TEArray<VkSemaphore> s_ImageAvailableSemaphores;
    inline static TEArray<VkSemaphore> s_RenderFinishedSemaphores;
    inline static TEArray<VkFence> s_InFlightFences;
    inline static TEArray<VkFramebuffer> s_SwapChainFramebuffers;
    inline static uint32_t s_CurrentFrame = 0;
    inline static uint32_t s_CurrentImageIndex = 0;
    inline static bool s_FrameInProgress = false;
    inline static bool s_RenderPassActive = false;

    inline static void *s_WindowHandle = nullptr;
    inline static bool s_Initialized = false;
    inline static EVSyncMode s_ActiveSwapChainVSyncMode = EVSyncMode::Off;
};
