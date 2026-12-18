#pragma once
#include "VertexBuffer.hpp"
#include <volk.h>

class VulkanVertexBuffer : public VertexBuffer
{
public:
    VulkanVertexBuffer(float *vertices, uint32_t size);
    virtual ~VulkanVertexBuffer() override;

    virtual void Bind() const override;
    virtual void Unbind() const override;
    virtual void SetData(const void *data, uint32_t size) override;
    virtual void SetData(float *vertices, uint32_t size) const override;

    virtual const BufferLayout &GetLayout() const override { return m_Layout; }
    virtual void SetLayout(const BufferLayout &layout) override { m_Layout = layout; }

    VkBuffer GetVkBuffer() const { return m_Buffer; }

private:
    VkBuffer m_Buffer = VK_NULL_HANDLE;
    VkDeviceMemory m_Memory = VK_NULL_HANDLE;
    BufferLayout m_Layout;
};
