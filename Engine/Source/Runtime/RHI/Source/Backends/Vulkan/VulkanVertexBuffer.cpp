#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanVertexBuffer.hpp"
#include "Renderer/Vulkan/VulkanContext.hpp"
#include "Log.h"

VulkanVertexBuffer::VulkanVertexBuffer(float *vertices, uint32_t size)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device == VK_NULL_HANDLE)
    {
        TE_CORE_ERROR("[Vulkan] Error: Device is null, skipping Vertex Buffer creation");
        return;
    }

    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &m_Buffer) != VK_SUCCESS)
    {
        TE_CORE_ERROR("[Vulkan] Error: Failed to create VkBuffer");
    }
}

VulkanVertexBuffer::~VulkanVertexBuffer()
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && m_Buffer != VK_NULL_HANDLE)
    {
        vkDestroyBuffer(device, m_Buffer, nullptr);
    }
    if (device != VK_NULL_HANDLE && m_Memory != VK_NULL_HANDLE)
    {
        vkFreeMemory(device, m_Memory, nullptr);
    }
}

void VulkanVertexBuffer::Bind() const
{
    // In Vulkan, binding is performed during command recording:
    // vkCmdBindVertexBuffers(commandBuffer, 0, 1, &m_Buffer, offsets);
}

void VulkanVertexBuffer::Unbind() const {}

void VulkanVertexBuffer::SetData(const void *data, uint32_t size)
{
    VkDevice device = VulkanContext::GetDevice();
    if (device != VK_NULL_HANDLE && m_Memory != VK_NULL_HANDLE && data)
    {
        void *mapped = nullptr;
        vkMapMemory(device, m_Memory, 0, size, 0, &mapped);
        TEMemory::Copy(mapped, data, size);
        vkUnmapMemory(device, m_Memory);
    }
}

void VulkanVertexBuffer::SetData(float *vertices, uint32_t size) const
{
    const_cast<VulkanVertexBuffer *>(this)->SetData((const void *)vertices, size);
}
