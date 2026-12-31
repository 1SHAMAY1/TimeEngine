#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanRendererAPI.hpp"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include "Log.h"
#include "Time/Instrumentor.hpp"
#include <volk.h>

struct VulkanGpuProfilerState
{
    static constexpr uint32 kFrameRing = 2;
    static constexpr uint32 kMaxScopesPerFrame = 64;
    static constexpr uint32 kQueriesPerFrame = 2 + (kMaxScopesPerFrame * 2);

    struct ScopeRec
    {
        const char *Name = "";
        uint32 StartQuery = 0;
        uint32 EndQuery = 0;
        uint16 Depth = 0;
        bool Ended = false;
    };

    struct FrameSlot
    {
        VkQueryPool Pool = VK_NULL_HANDLE;
        TEArray<ScopeRec> ActiveScopes;
        uint32 NextQuery = 2;
        bool Submitted = false;
    };

    bool Initialized = false;
    bool Supported = false;
    bool FrameActive = false;
    float32 TimestampPeriodNs = 0.0f;
    uint32 CurrentSlot = 0;
    uint16 CurrentDepth = 0;
    TEArray<uint32> OpenScopeStack;
    FrameSlot Slots[kFrameRing];
};

VulkanRendererAPI::VulkanRendererAPI() : m_GpuProfiler(CreateScope<VulkanGpuProfilerState>()) {}

VulkanRendererAPI::~VulkanRendererAPI() { ShutdownGpuQueries(); }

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

void VulkanRendererAPI::Init() { TE_CORE_INFO("[Vulkan] Initializing VulkanRendererAPI"); }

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

void VulkanRendererAPI::SetClearColor(const TEVector4 &color) { m_ClearColor = color; }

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

void VulkanRendererAPI::DrawIndexedInstanced(uint32_t /*vao*/, uint32_t indexCount, uint32_t instanceCount,
                                             uint32_t firstIndex, int32_t vertexOffset, uint32_t firstInstance)
{
    VkCommandBuffer cmdBuffer = VulkanContext::GetCurrentCommandBuffer();
    if (cmdBuffer != VK_NULL_HANDLE && indexCount > 0 && instanceCount > 0 && VulkanContext::IsRenderPassActive())
    {
        vkCmdDrawIndexed(cmdBuffer, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }
}

void VulkanRendererAPI::DrawArraysInstanced(uint32_t /*vao*/, uint32_t vertexCount, uint32_t instanceCount,
                                            uint32_t firstVertex, uint32_t firstInstance)
{
    VkCommandBuffer cmdBuffer = VulkanContext::GetCurrentCommandBuffer();
    if (cmdBuffer != VK_NULL_HANDLE && vertexCount > 0 && instanceCount > 0 && VulkanContext::IsRenderPassActive())
    {
        vkCmdDraw(cmdBuffer, vertexCount, instanceCount, firstVertex, firstInstance);
    }
}

void VulkanRendererAPI::SetBlendMode(int blendMode)
{
    m_BlendMode = blendMode;
    if (blendMode == 1) // Additive
    {
        SetBlendFuncSeparate(BlendFactor::One, BlendFactor::One, BlendFactor::One, BlendFactor::OneMinusSrcAlpha);
    }
    else if (blendMode == 2) // Multiplicative
    {
        SetBlendFuncSeparate(BlendFactor::DstColor, BlendFactor::Zero, BlendFactor::One, BlendFactor::OneMinusSrcAlpha);
    }
    else // Normal
    {
        SetBlendFuncSeparate(BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha, BlendFactor::One,
                             BlendFactor::OneMinusSrcAlpha);
    }
}

void VulkanRendererAPI::Present() { VulkanContext::EndFrameAndPresent(); }

float VulkanRendererAPI::GetRefreshIntervalMs() const { return VulkanContext::GetRefreshIntervalMs(); }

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
        return TEString("Vulkan ") + TEString::FromUInt64(major) + "." + TEString::FromUInt64(minor) + "." +
               TEString::FromUInt64(patch);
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
            return TEString("Vendor ID: ") + TEString::FromUInt64(properties.vendorID);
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

    const auto &swapImages = VulkanContext::GetSwapChainImages();
    const uint32_t imgIdx = VulkanContext::GetCurrentImageIndex();
    if (swapImages.IsEmpty() || imgIdx >= swapImages.Num())
        return;

    const VkExtent2D extent = VulkanContext::GetSwapChainExtent();
    if (extent.width == 0 || extent.height == 0)
        return;

    const int srcX = Max(0, x);
    const int srcY = Max(0, y);
    const int dstOffsetX = srcX - x;
    const int dstOffsetY = srcY - y;
    const int maxW = static_cast<int>(extent.width) - srcX;
    const int maxH = static_cast<int>(extent.height) - srcY;
    const int copyW = Min(width - dstOffsetX, maxW);
    const int copyH = Min(height - dstOffsetY, maxH);
    if (copyW <= 0 || copyH <= 0)
        return;

    const VkImage srcImage = swapImages[imgIdx];
    const VkDeviceSize bufferSize = static_cast<VkDeviceSize>(copyW) * static_cast<VkDeviceSize>(copyH) * 4u;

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

    const uint32_t memoryTypeIndex = VulkanContext::FindMemoryType(
        memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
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

    VkCommandBuffer cmd = VulkanContext::BeginSingleTimeCommands();
    if (cmd == VK_NULL_HANDLE)
    {
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingBufferMemory, nullptr);
        return;
    }

    VkImageMemoryBarrier toSrc{};
    toSrc.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    toSrc.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    toSrc.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    toSrc.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toSrc.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toSrc.image = srcImage;
    toSrc.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    toSrc.subresourceRange.baseMipLevel = 0;
    toSrc.subresourceRange.levelCount = 1;
    toSrc.subresourceRange.baseArrayLayer = 0;
    toSrc.subresourceRange.layerCount = 1;
    toSrc.srcAccessMask = VK_ACCESS_MEMORY_READ_BIT;
    toSrc.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0,
                         nullptr, 1, &toSrc);

    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {srcX, srcY, 0};
    region.imageExtent = {static_cast<uint32_t>(copyW), static_cast<uint32_t>(copyH), 1u};
    vkCmdCopyImageToBuffer(cmd, srcImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, stagingBuffer, 1, &region);

    VkImageMemoryBarrier toPresent{};
    toPresent.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toPresent.image = srcImage;
    toPresent.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    toPresent.subresourceRange.baseMipLevel = 0;
    toPresent.subresourceRange.levelCount = 1;
    toPresent.subresourceRange.baseArrayLayer = 0;
    toPresent.subresourceRange.layerCount = 1;
    toPresent.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    toPresent.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0,
                         nullptr, 1, &toPresent);

    VulkanContext::EndSingleTimeCommands(cmd);

    void *data = nullptr;
    if (vkMapMemory(device, stagingBufferMemory, 0, bufferSize, 0, &data) == VK_SUCCESS)
    {
        const VkFormat fmt = VulkanContext::GetSwapChainImageFormat();
        const bool isBGRA = (fmt == VK_FORMAT_B8G8R8A8_UNORM || fmt == VK_FORMAT_B8G8R8A8_SRGB);
        const uint8 *srcBytes = TECast<const uint8 *>(data);
        uint8 *dstBytes = TECast<uint8 *>(outPixels);
        const size_t dstRowBytes = static_cast<size_t>(width) * 4u;
        const size_t copyRowBytes = static_cast<size_t>(copyW) * 4u;

        // Standard top-down RGBA row order (row 0 = top of viewport)
        for (int row = 0; row < copyH; ++row)
        {
            const uint8 *srcRow = srcBytes + static_cast<size_t>(row) * copyRowBytes;
            uint8 *dstRow = dstBytes + static_cast<size_t>(dstOffsetY + row) * dstRowBytes +
                            static_cast<size_t>(dstOffsetX) * 4u;
            if (isBGRA)
            {
                for (int col = 0; col < copyW; ++col)
                {
                    const size_t i = static_cast<size_t>(col) * 4u;
                    dstRow[i + 0] = srcRow[i + 2];
                    dstRow[i + 1] = srcRow[i + 1];
                    dstRow[i + 2] = srcRow[i + 0];
                    dstRow[i + 3] = srcRow[i + 3];
                }
            }
            else
            {
                memcpy(dstRow, srcRow, copyRowBytes);
            }
        }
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

void VulkanRendererAPI::EnsureGpuQueriesInitialized()
{
    if (!m_GpuProfiler || m_GpuProfiler->Initialized)
        return;

    VkDevice device = VulkanContext::GetDevice();
    VkPhysicalDevice phys = VulkanContext::GetPhysicalDevice();
    if (device == VK_NULL_HANDLE || phys == VK_NULL_HANDLE)
        return;

    m_GpuProfiler->Initialized = true;

    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(phys, &props);
    if (props.limits.timestampPeriod <= 0.0f)
    {
        m_GpuProfiler->Supported = false;
        Instrumentor::Get().SetGpuProfilingAvailable(false);
        return;
    }

    m_GpuProfiler->TimestampPeriodNs = props.limits.timestampPeriod;

    VkQueryPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    poolInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
    poolInfo.queryCount = VulkanGpuProfilerState::kQueriesPerFrame;

    bool ok = true;
    for (uint32 f = 0; f < VulkanGpuProfilerState::kFrameRing; ++f)
    {
        if (vkCreateQueryPool(device, &poolInfo, nullptr, &m_GpuProfiler->Slots[f].Pool) != VK_SUCCESS)
        {
            ok = false;
            break;
        }
    }

    if (!ok)
    {
        ShutdownGpuQueries();
        m_GpuProfiler->Initialized = true;
        m_GpuProfiler->Supported = false;
        Instrumentor::Get().SetGpuProfilingAvailable(false);
        return;
    }

    m_GpuProfiler->Supported = true;
    Instrumentor::Get().SetGpuProfilingAvailable(true);
}

void VulkanRendererAPI::ShutdownGpuQueries()
{
    if (!m_GpuProfiler)
        return;

    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE)
    {
        for (uint32 f = 0; f < VulkanGpuProfilerState::kFrameRing; ++f)
        {
            if (m_GpuProfiler->Slots[f].Pool != VK_NULL_HANDLE)
            {
                vkDestroyQueryPool(device, m_GpuProfiler->Slots[f].Pool, nullptr);
                m_GpuProfiler->Slots[f].Pool = VK_NULL_HANDLE;
            }
            m_GpuProfiler->Slots[f].ActiveScopes.Clear();
            m_GpuProfiler->Slots[f].Submitted = false;
        }
    }
    m_GpuProfiler->Initialized = false;
    m_GpuProfiler->Supported = false;
    m_GpuProfiler->FrameActive = false;
    m_GpuProfiler->OpenScopeStack.Clear();
}

bool VulkanRendererAPI::SupportsGpuTimestamps() const
{
    if (!m_GpuProfiler)
        return false;
    if (m_GpuProfiler->Initialized)
        return m_GpuProfiler->Supported;
    return VulkanContext::GetDevice() != VK_NULL_HANDLE && VulkanContext::GetPhysicalDevice() != VK_NULL_HANDLE;
}

void VulkanRendererAPI::BeginGpuProfileFrame()
{
    EnsureGpuQueriesInitialized();
    if (!m_GpuProfiler || !m_GpuProfiler->Supported)
        return;

    VkDevice device = VulkanContext::GetDevice();
    VkCommandBuffer cmd = VulkanContext::GetCurrentCommandBuffer();
    if (device == VK_NULL_HANDLE || cmd == VK_NULL_HANDLE || !VulkanContext::IsFrameInProgress())
        return;

    uint32 slotIdx = VulkanContext::GetCurrentFrameIndex() % VulkanGpuProfilerState::kFrameRing;
    m_GpuProfiler->CurrentSlot = slotIdx;
    VulkanGpuProfilerState::FrameSlot &slot = m_GpuProfiler->Slots[slotIdx];

    // Resolve previous results from this same frame-in-flight slot (fence already waited by BeginFrame)
    if (slot.Submitted && slot.NextQuery >= 2)
    {
        TEArray<uint64> timestamps;
        timestamps.Resize(slot.NextQuery);
        VkResult res = vkGetQueryPoolResults(device, slot.Pool, 0, slot.NextQuery,
                                             slot.NextQuery * sizeof(uint64), timestamps.Data(), sizeof(uint64),
                                             VK_QUERY_RESULT_64_BIT);
        if (res == VK_SUCCESS)
        {
            uint64 fStart = timestamps[0];
            uint64 fEnd = timestamps[1];
            float64 periodNs = TECast<float64>(m_GpuProfiler->TimestampPeriodNs);
            if (fEnd >= fStart)
            {
                float32 frameGpuMs = TECast<float32>(TECast<float64>(fEnd - fStart) * periodNs / 1000000.0);
                Instrumentor::Get().RecordGpuFrameTime(frameGpuMs);
            }
            for (size_t i = 0; i < slot.ActiveScopes.Num(); ++i)
            {
                const VulkanGpuProfilerState::ScopeRec &rec = slot.ActiveScopes[i];
                if (!rec.Ended || rec.StartQuery >= slot.NextQuery || rec.EndQuery >= slot.NextQuery)
                    continue;
                uint64 sTick = timestamps[rec.StartQuery];
                uint64 eTick = timestamps[rec.EndQuery];
                if (eTick >= sTick)
                {
                    float32 durMs = TECast<float32>(TECast<float64>(eTick - sTick) * periodNs / 1000000.0);
                    int64 relStartUs =
                        (sTick >= fStart) ? TECast<int64>(TECast<float64>(sTick - fStart) * periodNs / 1000.0) : 0;
                    Instrumentor::Get().RecordGpuScope(rec.Name, durMs, relStartUs, rec.Depth);
                }
            }
        }
        slot.Submitted = false;
    }

    slot.ActiveScopes.Clear();
    slot.NextQuery = 2;
    m_GpuProfiler->OpenScopeStack.Clear();
    m_GpuProfiler->CurrentDepth = 0;

    if (!VulkanContext::IsRenderPassActive())
    {
        vkCmdResetQueryPool(cmd, slot.Pool, 0, VulkanGpuProfilerState::kQueriesPerFrame);
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, slot.Pool, 0);
        m_GpuProfiler->FrameActive = true;
    }
    else
    {
        m_GpuProfiler->FrameActive = false;
    }
}

void VulkanRendererAPI::EndGpuProfileFrame()
{
    if (!m_GpuProfiler || !m_GpuProfiler->Supported || !m_GpuProfiler->FrameActive)
        return;

    VkCommandBuffer cmd = VulkanContext::GetCurrentCommandBuffer();
    if (cmd == VK_NULL_HANDLE || !VulkanContext::IsFrameInProgress())
    {
        m_GpuProfiler->FrameActive = false;
        return;
    }

    VulkanGpuProfilerState::FrameSlot &slot = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, slot.Pool, 1);
    slot.Submitted = true;
    m_GpuProfiler->FrameActive = false;
    m_GpuProfiler->OpenScopeStack.Clear();
    m_GpuProfiler->CurrentDepth = 0;
}

void VulkanRendererAPI::BeginGpuProfileScope(const char *name)
{
    if (!m_GpuProfiler || !m_GpuProfiler->Supported || !m_GpuProfiler->FrameActive || !name)
        return;

    VkCommandBuffer cmd = VulkanContext::GetCurrentCommandBuffer();
    if (cmd == VK_NULL_HANDLE)
        return;

    VulkanGpuProfilerState::FrameSlot &slot = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    if (slot.NextQuery + 2 > VulkanGpuProfilerState::kQueriesPerFrame)
        return;

    VulkanGpuProfilerState::ScopeRec rec;
    rec.Name = name;
    rec.StartQuery = slot.NextQuery++;
    rec.EndQuery = slot.NextQuery++;
    rec.Depth = m_GpuProfiler->CurrentDepth++;
    rec.Ended = false;
    uint32 idx = TECast<uint32>(slot.ActiveScopes.Num());
    slot.ActiveScopes.Add(rec);
    m_GpuProfiler->OpenScopeStack.Add(idx);

    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, slot.Pool, rec.StartQuery);
}

void VulkanRendererAPI::EndGpuProfileScope()
{
    if (!m_GpuProfiler || !m_GpuProfiler->Supported || !m_GpuProfiler->FrameActive ||
        m_GpuProfiler->OpenScopeStack.IsEmpty())
        return;

    VkCommandBuffer cmd = VulkanContext::GetCurrentCommandBuffer();
    if (cmd == VK_NULL_HANDLE)
        return;

    uint32 idx = m_GpuProfiler->OpenScopeStack[m_GpuProfiler->OpenScopeStack.Num() - 1];
    m_GpuProfiler->OpenScopeStack.RemoveAt(m_GpuProfiler->OpenScopeStack.Num() - 1);
    if (m_GpuProfiler->CurrentDepth > 0)
        m_GpuProfiler->CurrentDepth--;

    VulkanGpuProfilerState::FrameSlot &slot = m_GpuProfiler->Slots[m_GpuProfiler->CurrentSlot];
    if (idx < slot.ActiveScopes.Num())
    {
        slot.ActiveScopes[idx].Ended = true;
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, slot.Pool, slot.ActiveScopes[idx].EndQuery);
    }
}
