#pragma once
#include "VertexArray.hpp"

class OpenGLESVertexArray : public VertexArray
{
public:
    OpenGLESVertexArray();
    virtual ~OpenGLESVertexArray();

    virtual void Bind() const override;
    virtual void Unbind() const override;

    virtual void AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer) override;
    virtual void SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer) override;

    virtual const TEArray<TERef<VertexBuffer>> &GetVertexBuffers() const override { return m_VertexBuffers; }
    virtual const TERef<IndexBuffer> &GetIndexBuffer() const override { return m_IndexBuffer; }

    virtual uint32_t GetRendererID() const override { return m_RendererID; }

private:
    uint32_t m_RendererID = 0;
    uint32_t m_VertexBufferIndexOffset = 0;
    TEArray<TERef<VertexBuffer>> m_VertexBuffers;
    TERef<IndexBuffer> m_IndexBuffer = nullptr;
};
