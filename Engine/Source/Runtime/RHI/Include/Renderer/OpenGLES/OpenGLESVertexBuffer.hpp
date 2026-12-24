#pragma once
#include "VertexBuffer.hpp"

class OpenGLESVertexBuffer : public VertexBuffer
{
public:
    OpenGLESVertexBuffer(float *vertices, uint32_t size);
    virtual ~OpenGLESVertexBuffer();

    virtual void Bind() const override;
    virtual void Unbind() const override;
    virtual void SetData(float *vertices, uint32_t size) const override;
    virtual void SetData(const void *data, uint32_t size) override;

    virtual const BufferLayout &GetLayout() const override { return m_Layout; }
    virtual void SetLayout(const BufferLayout &layout) override { m_Layout = layout; }

private:
    uint32_t m_RendererID;
    BufferLayout m_Layout;
};
