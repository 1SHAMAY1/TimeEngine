#include "PreRequisites.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "Renderer/DirectX11/DirectX11VertexBuffer.hpp"
#include "Log.h"
#include <Windows.h>
#include <d3d11.h>

DirectX11VertexBuffer::DirectX11VertexBuffer(float *vertices, uint32_t size) : m_Size(size)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device)
    {
        TE_CORE_ERROR("[DirectX11] VertexBuffer: Device is null. Did you call InitWithWindow first?");
        return;
    }

    D3D11_BUFFER_DESC bufDesc = {};
    bufDesc.ByteWidth = size;
    bufDesc.Usage = D3D11_USAGE_DYNAMIC; // allows Map/Unmap updates
    bufDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bufDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = vertices;

    HRESULT hr = ctx.Device->CreateBuffer(&bufDesc, vertices ? &initData : nullptr, &m_Buffer);
    if (FAILED(hr))
        TE_CORE_ERROR("[DirectX11] Failed to create vertex buffer: {0}", (uint32_t)hr);
}

DirectX11VertexBuffer::~DirectX11VertexBuffer()
{
    if (m_Buffer)
    {
        m_Buffer->Release();
        m_Buffer = nullptr;
    }
}

void DirectX11VertexBuffer::Bind() const { BindToSlot(0); }

void DirectX11VertexBuffer::BindToSlot(uint32_t slot) const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext || !m_Buffer)
        return;
    UINT offset = 0;
    ctx.DeviceContext->IASetVertexBuffers(slot, 1, &m_Buffer, &m_Stride, &offset);
}

void DirectX11VertexBuffer::Unbind() const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;
    ID3D11Buffer *nullBuf = nullptr;
    UINT stride = 0, offset = 0;
    ctx.DeviceContext->IASetVertexBuffers(0, 1, &nullBuf, &stride, &offset);
}

void DirectX11VertexBuffer::SetData(const void *data, uint32_t size)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext || !m_Buffer || !data)
        return;

    D3D11_MAPPED_SUBRESOURCE mapped;
    HRESULT hr = ctx.DeviceContext->Map(m_Buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (SUCCEEDED(hr))
    {
        TEMemory::Copy(mapped.pData, data, size);
        ctx.DeviceContext->Unmap(m_Buffer, 0);
    }
    else
    {
        TE_CORE_ERROR("[DirectX11] Failed to map vertex buffer: {0}", (uint32_t)hr);
    }
}

void DirectX11VertexBuffer::SetData(float *vertices, uint32_t size) const
{
    const_cast<DirectX11VertexBuffer *>(this)->SetData((const void *)vertices, size);
}
