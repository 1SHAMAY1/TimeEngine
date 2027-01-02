#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanTexture.hpp"

#ifdef TE_SUPPORT_VULKAN

#include "Renderer/Vulkan/VulkanContext.hpp"
#include "RHIDeferredDestroyQueue.hpp"
#include "EngineTypes/TEThreading.hpp"
#include "Threading/TaskSystem.hpp"
#include "Log.h"
#include <volk.h>

static TEMutex s_TextureMemoryMutex;
static TEMap<VkImage, VkDeviceMemory> s_TextureMemories;

bool VulkanCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data, bool generateMipmaps,
                           int filterMode, int wrapMode, void **outImage, void **outImageView, void **outSampler)
{
    if (!outImage || !outImageView || !outSampler)
        return false;

    bool ok = false;
    TaskSystem::ExecuteOnRenderThreadBlocking(
        [&]()
        {
            VkDevice device = VulkanContext::GetDevice();
            if (device == VK_NULL_HANDLE)
            {
                TE_CORE_ERROR("[Vulkan] Error: Device is null, skipping Texture creation");
                return;
            }

            if (width == 0 || height == 0)
            {
                TE_CORE_ERROR("[Vulkan] Error: Invalid texture dimensions {0}x{1}", width, height);
                return;
            }

            // 1. Create VkImage
            VkImageCreateInfo imageInfo{};
            imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            imageInfo.imageType = VK_IMAGE_TYPE_2D;
            imageInfo.extent.width = width;
            imageInfo.extent.height = height;
            imageInfo.extent.depth = 1;
            imageInfo.mipLevels = 1;
            imageInfo.arrayLayers = 1;
            imageInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
            imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
            imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
            imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
            imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            VkImage image = VK_NULL_HANDLE;
            if (vkCreateImage(device, &imageInfo, nullptr, &image) != VK_SUCCESS)
            {
                TE_CORE_ERROR("[Vulkan] Failed to create VkImage");
                return;
            }

            // 2. Allocate & Bind Device Memory for Image
            VkMemoryRequirements memRequirements{};
            vkGetImageMemoryRequirements(device, image, &memRequirements);

            VkMemoryAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocInfo.allocationSize = memRequirements.size;
            allocInfo.memoryTypeIndex =
                VulkanContext::FindMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

            VkDeviceMemory imageMemory = VK_NULL_HANDLE;
            if (vkAllocateMemory(device, &allocInfo, nullptr, &imageMemory) != VK_SUCCESS)
            {
                TE_CORE_ERROR("[Vulkan] Failed to allocate device memory for texture image");
                vkDestroyImage(device, image, nullptr);
                return;
            }

            vkBindImageMemory(device, image, imageMemory, 0);
            {
                TELockGuard<TEMutex> lock(s_TextureMemoryMutex);
                s_TextureMemories.Add(image, imageMemory);
            }

            // 3. If pixel data provided, upload via Staging Buffer and transition layout
            VkDeviceSize imageSize = StaticCast<VkDeviceSize>(width) * StaticCast<VkDeviceSize>(height) * 4;
            if (data != nullptr)
            {
                VkBuffer stagingBuffer = VK_NULL_HANDLE;
                VkDeviceMemory stagingBufferMemory = VK_NULL_HANDLE;

                VkBufferCreateInfo bufferInfo{};
                bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
                bufferInfo.size = imageSize;
                bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
                bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

                if (vkCreateBuffer(device, &bufferInfo, nullptr, &stagingBuffer) == VK_SUCCESS)
                {
                    VkMemoryRequirements bufMemReqs{};
                    vkGetBufferMemoryRequirements(device, stagingBuffer, &bufMemReqs);

                    VkMemoryAllocateInfo bufAllocInfo{};
                    bufAllocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                    bufAllocInfo.allocationSize = bufMemReqs.size;
                    bufAllocInfo.memoryTypeIndex = VulkanContext::FindMemoryType(
                        bufMemReqs.memoryTypeBits,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

                    if (vkAllocateMemory(device, &bufAllocInfo, nullptr, &stagingBufferMemory) == VK_SUCCESS)
                    {
                        vkBindBufferMemory(device, stagingBuffer, stagingBufferMemory, 0);

                        void *mapped = nullptr;
                        vkMapMemory(device, stagingBufferMemory, 0, imageSize, 0, &mapped);
                        if (mapped)
                        {
                            memcpy(mapped, data, StaticCast<size_t>(imageSize));
                            vkUnmapMemory(device, stagingBufferMemory);
                        }

                        // Execute transfer and layout transition
                        VkCommandBuffer cmd = VulkanContext::BeginSingleTimeCommands();
                        if (cmd != VK_NULL_HANDLE)
                        {
                            // Barrier 1: UNDEFINED -> TRANSFER_DST_OPTIMAL
                            VkImageMemoryBarrier barrier1{};
                            barrier1.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                            barrier1.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                            barrier1.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                            barrier1.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                            barrier1.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                            barrier1.image = image;
                            barrier1.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                            barrier1.subresourceRange.baseMipLevel = 0;
                            barrier1.subresourceRange.levelCount = 1;
                            barrier1.subresourceRange.baseArrayLayer = 0;
                            barrier1.subresourceRange.layerCount = 1;
                            barrier1.srcAccessMask = 0;
                            barrier1.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

                            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                 0, 0, nullptr, 0, nullptr, 1, &barrier1);

                            // Copy Buffer to Image
                            VkBufferImageCopy region{};
                            region.bufferOffset = 0;
                            region.bufferRowLength = 0;
                            region.bufferImageHeight = 0;
                            region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                            region.imageSubresource.mipLevel = 0;
                            region.imageSubresource.baseArrayLayer = 0;
                            region.imageSubresource.layerCount = 1;
                            region.imageOffset = {0, 0, 0};
                            region.imageExtent = {width, height, 1};

                            vkCmdCopyBufferToImage(cmd, stagingBuffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                                                   &region);

                            // Barrier 2: TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL
                            VkImageMemoryBarrier barrier2{};
                            barrier2.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                            barrier2.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
                            barrier2.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                            barrier2.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                            barrier2.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                            barrier2.image = image;
                            barrier2.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                            barrier2.subresourceRange.baseMipLevel = 0;
                            barrier2.subresourceRange.levelCount = 1;
                            barrier2.subresourceRange.baseArrayLayer = 0;
                            barrier2.subresourceRange.layerCount = 1;
                            barrier2.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                            barrier2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

                            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                                                 &barrier2);

                            VulkanContext::EndSingleTimeCommands(cmd);
                        }

                        vkFreeMemory(device, stagingBufferMemory, nullptr);
                    }
                    vkDestroyBuffer(device, stagingBuffer, nullptr);
                }
            }
            else
            {
                // Transition empty texture directly to SHADER_READ_ONLY_OPTIMAL
                VkCommandBuffer cmd = VulkanContext::BeginSingleTimeCommands();
                if (cmd != VK_NULL_HANDLE)
                {
                    VkImageMemoryBarrier barrier{};
                    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                    barrier.image = image;
                    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                    barrier.subresourceRange.baseMipLevel = 0;
                    barrier.subresourceRange.levelCount = 1;
                    barrier.subresourceRange.baseArrayLayer = 0;
                    barrier.subresourceRange.layerCount = 1;
                    barrier.srcAccessMask = 0;
                    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

                    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                         0, 0, nullptr, 0, nullptr, 1, &barrier);

                    VulkanContext::EndSingleTimeCommands(cmd);
                }
            }

            // 4. Create VkImageView
            VkImageViewCreateInfo viewInfo{};
            viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewInfo.image = image;
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
            viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            viewInfo.subresourceRange.baseMipLevel = 0;
            viewInfo.subresourceRange.levelCount = 1;
            viewInfo.subresourceRange.baseArrayLayer = 0;
            viewInfo.subresourceRange.layerCount = 1;

            VkImageView imageView = VK_NULL_HANDLE;
            if (vkCreateImageView(device, &viewInfo, nullptr, &imageView) != VK_SUCCESS)
            {
                TE_CORE_ERROR("[Vulkan] Failed to create VkImageView");
                {
                    TELockGuard<TEMutex> lock(s_TextureMemoryMutex);
                    if (VkDeviceMemory *mem = s_TextureMemories.Find(image))
                    {
                        vkFreeMemory(device, *mem, nullptr);
                        s_TextureMemories.Remove(image);
                    }
                }
                vkDestroyImage(device, image, nullptr);
                return;
            }

            // 5. Create VkSampler
            VkSamplerCreateInfo samplerInfo{};
            samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
            samplerInfo.magFilter = (filterMode == 1) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
            samplerInfo.minFilter = (filterMode == 1) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
            samplerInfo.addressModeU = (wrapMode == 1)   ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
                                       : (wrapMode == 2) ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT
                                                         : VK_SAMPLER_ADDRESS_MODE_REPEAT;
            samplerInfo.addressModeV = samplerInfo.addressModeU;
            samplerInfo.addressModeW = samplerInfo.addressModeU;
            samplerInfo.anisotropyEnable = VK_FALSE;
            samplerInfo.maxAnisotropy = 1.0f;
            samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
            samplerInfo.unnormalizedCoordinates = VK_FALSE;
            samplerInfo.compareEnable = VK_FALSE;
            samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
            samplerInfo.mipmapMode = (filterMode == 1) ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
            samplerInfo.minLod = 0.0f;
            samplerInfo.maxLod = generateMipmaps ? VK_LOD_CLAMP_NONE : 0.0f;

            VkSampler sampler = VK_NULL_HANDLE;
            if (vkCreateSampler(device, &samplerInfo, nullptr, &sampler) != VK_SUCCESS)
            {
                TE_CORE_ERROR("[Vulkan] Failed to create VkSampler");
                vkDestroyImageView(device, imageView, nullptr);
                {
                    TELockGuard<TEMutex> lock(s_TextureMemoryMutex);
                    if (VkDeviceMemory *mem = s_TextureMemories.Find(image))
                    {
                        vkFreeMemory(device, *mem, nullptr);
                        s_TextureMemories.Remove(image);
                    }
                }
                vkDestroyImage(device, image, nullptr);
                return;
            }

            *outImage = StaticCast<void *>(image);
            *outImageView = StaticCast<void *>(imageView);
            *outSampler = StaticCast<void *>(sampler);

            TE_CORE_INFO("[Vulkan] Allocated texture ({0}x{1}, {2} channels)", width, height, channels);
            ok = true;
        });
    return ok;
}

static void DestroyVkTexSamplerDeferred(uint64_t handle, uint64_t /*aux*/)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && handle != 0u)
        vkDestroySampler(device, ReinterpretCast<VkSampler>(handle), nullptr);
}

static void DestroyVkTexImageViewDeferred(uint64_t handle, uint64_t /*aux*/)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && handle != 0u)
        vkDestroyImageView(device, ReinterpretCast<VkImageView>(handle), nullptr);
}

static void DestroyVkTexImageAndMemoryDeferred(uint64_t imageHandle, uint64_t memoryHandle)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device == VK_NULL_HANDLE)
        return;
    if (imageHandle != 0u)
        vkDestroyImage(device, ReinterpretCast<VkImage>(imageHandle), nullptr);
    if (memoryHandle != 0u)
        vkFreeMemory(device, ReinterpretCast<VkDeviceMemory>(memoryHandle), nullptr);
}

void VulkanDestroyTexture(void *image, void *imageView, void *sampler)
{
    if (sampler != nullptr)
        RHIDeferredDestroyQueue::Enqueue(DestroyVkTexSamplerDeferred, ReinterpretCast<uint64_t>(sampler));
    if (imageView != nullptr)
        RHIDeferredDestroyQueue::Enqueue(DestroyVkTexImageViewDeferred, ReinterpretCast<uint64_t>(imageView));
    if (image != nullptr)
    {
        VkImage vkImg = StaticCast<VkImage>(image);
        VkDeviceMemory mem = VK_NULL_HANDLE;
        {
            TELockGuard<TEMutex> lock(s_TextureMemoryMutex);
            if (VkDeviceMemory *found = s_TextureMemories.Find(vkImg))
            {
                mem = *found;
                s_TextureMemories.Remove(vkImg);
            }
        }
        RHIDeferredDestroyQueue::Enqueue(DestroyVkTexImageAndMemoryDeferred, ReinterpretCast<uint64_t>(vkImg),
                                         ReinterpretCast<uint64_t>(mem));
    }
}

void VulkanBindTexture(void *imageView, void *sampler, uint32_t slot)
{
    // Vulkan texture binding is recorded inside command buffers via descriptor sets
}

void VulkanUnbindTexture(uint32_t slot)
{
    // No-op for Vulkan
}

void VulkanUpdateTextureParameters(void **ioSampler, int filterMode, int wrapMode, bool generateMipmaps)
{
    if (!ioSampler)
        return;

    VkDevice device = VulkanContext::GetDevice();
    if (device == VK_NULL_HANDLE)
        return;

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = (filterMode == 1) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    samplerInfo.minFilter = (filterMode == 1) ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    samplerInfo.addressModeU = (wrapMode == 1)   ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
                               : (wrapMode == 2) ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT
                                                 : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = samplerInfo.addressModeU;
    samplerInfo.addressModeW = samplerInfo.addressModeU;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode = (filterMode == 1) ? VK_SAMPLER_MIPMAP_MODE_NEAREST : VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = generateMipmaps ? VK_LOD_CLAMP_NONE : 0.0f;

    VkSampler newSampler = VK_NULL_HANDLE;
    if (vkCreateSampler(device, &samplerInfo, nullptr, &newSampler) == VK_SUCCESS)
    {
        if (*ioSampler != nullptr)
        {
            RHIDeferredDestroyQueue::Enqueue(DestroyVkTexSamplerDeferred, ReinterpretCast<uint64_t>(*ioSampler));
        }
        *ioSampler = StaticCast<void *>(newSampler);
    }
}

#endif
