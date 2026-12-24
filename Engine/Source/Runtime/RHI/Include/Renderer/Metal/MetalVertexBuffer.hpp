#pragma once

#include "VertexBuffer.hpp"

class MetalVertexBuffer : public VertexBuffer
{
public:
    MetalVertexBuffer(float *vertices, uint32_t size);
    virtual ~MetalVertexBuffer();

    virtual void Bind() const override;
    virtual void Unbind() const override;
    virtual void SetData(const void *data, uint32_t size) override;
    virtual void SetData(float *vertices, uint32_t size) const override;

    virtual const BufferLayout &GetLayout() const override { return m_Layout; }
    virtual void SetLayout(const BufferLayout &layout) override { m_Layout = layout; }

    void *GetBuffer() const { return m_Buffer; }

private:
    void *m_Buffer = nullptr;
    uint32_t m_Size = 0;
    BufferLayout m_Layout;
};
