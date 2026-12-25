#include "PreRequisites.h"
#include "Renderer/Vulkan/VulkanVertexArray.hpp"

VulkanVertexArray::VulkanVertexArray() {}

VulkanVertexArray::~VulkanVertexArray() {}

void VulkanVertexArray::Bind() const
{
    // Vulkan binds buffers individually to command buffer
}

void VulkanVertexArray::Unbind() const {}

void VulkanVertexArray::AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer)
{
    if (vertexBuffer)
        m_VertexBuffers.Add(vertexBuffer);
}

void VulkanVertexArray::SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer) { m_IndexBuffer = indexBuffer; }
