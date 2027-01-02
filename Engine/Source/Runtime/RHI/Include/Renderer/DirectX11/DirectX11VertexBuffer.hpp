#pragma once
#include "VertexBuffer.hpp"

struct ID3D11Buffer;

class DirectX11VertexBuffer : public VertexBuffer
{
public:
    DirectX11VertexBuffer(float *vertices, uint32_t size);
    virtual ~DirectX11VertexBuffer();

    virtual void Bind() const override;
    void BindToSlot(uint32_t slot) const;
    virtual void Unbind() const override;
    virtual void SetData(const void *data, uint32_t size) override;
    virtual void SetData(float *vertices, uint32_t size) const override;

    virtual const BufferLayout &GetLayout() const override { return m_Layout; }
    virtual void SetLayout(const BufferLayout &layout) override
    {
        m_Layout = layout;
        m_Stride = layout.GetStride();
    }

private:
    ID3D11Buffer *m_Buffer = nullptr;
    uint32_t m_Stride = 0; // stride in bytes (always sizeof(float) * components)
    uint32_t m_Size = 0;
    BufferLayout m_Layout;
};
