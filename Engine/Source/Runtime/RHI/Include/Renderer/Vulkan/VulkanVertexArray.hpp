#pragma once
#include "VertexArray.hpp"
#include <volk.h>

class VulkanVertexArray : public VertexArray
{
public:
    VulkanVertexArray();
    virtual ~VulkanVertexArray() override;

    virtual void Bind() const override;
    virtual void Unbind() const override;

    virtual void AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer) override;
    virtual void SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer) override;

    virtual const TEArray<TERef<VertexBuffer>> &GetVertexBuffers() const override { return m_VertexBuffers; }
    virtual const TERef<IndexBuffer> &GetIndexBuffer() const override { return m_IndexBuffer; }

    virtual uint32_t GetRendererID() const override { return 0; } // Vulkan uses custom pipelines and bindings

private:
    TEArray<TERef<VertexBuffer>> m_VertexBuffers;
    TERef<IndexBuffer> m_IndexBuffer = nullptr;
};
