#include "Renderer/Metal/MetalVertexArray.hpp"

MetalVertexArray::MetalVertexArray()
{
}

MetalVertexArray::~MetalVertexArray()
{
}

void MetalVertexArray::Bind() const
{
}

void MetalVertexArray::Unbind() const
{
}

void MetalVertexArray::AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer)
{
    if (vertexBuffer)
        m_VertexBuffers.Add(vertexBuffer);
}

void MetalVertexArray::SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer)
{
    m_IndexBuffer = indexBuffer;
}
