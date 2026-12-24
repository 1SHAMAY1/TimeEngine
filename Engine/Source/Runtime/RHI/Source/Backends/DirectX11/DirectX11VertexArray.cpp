#include "PreRequisites.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "Renderer/DirectX11/DirectX11VertexArray.hpp"
#include "Log.h"
#include <Windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>

DirectX11VertexArray::DirectX11VertexArray() {}

DirectX11VertexArray::~DirectX11VertexArray()
{
    if (m_InputLayout)
    {
        m_InputLayout->Release();
        m_InputLayout = nullptr;
    }
}

void DirectX11VertexArray::Bind() const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    // Set input layout (describes per-vertex attribute format to the IA stage)
    if (m_InputLayout)
        ctx.DeviceContext->IASetInputLayout(m_InputLayout);
    ctx.DeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // Bind vertex and index buffers via their own Bind() implementations
    if (m_VertexBuffer)
        m_VertexBuffer->Bind();
    if (m_IndexBuffer)
        m_IndexBuffer->Bind();
}

void DirectX11VertexArray::Unbind() const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    ctx.DeviceContext->IASetInputLayout(nullptr);

    if (m_VertexBuffer)
        m_VertexBuffer->Unbind();
    if (m_IndexBuffer)
        m_IndexBuffer->Unbind();
}

void DirectX11VertexArray::AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer)
{
    m_VertexBuffer = vertexBuffer;
    if (!m_VertexBuffer)
        return;

    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device)
        return;

    if (m_InputLayout)
    {
        m_InputLayout->Release();
        m_InputLayout = nullptr;
    }

    const BufferLayout &layout = m_VertexBuffer->GetLayout();
    const auto &elements = layout.GetElements();
    if (elements.IsEmpty())
    {
        TE_CORE_ERROR("[DirectX11] VertexArray::AddVertexBuffer: VertexBuffer has no layout attached!");
        return;
    }

    TEArray<D3D11_INPUT_ELEMENT_DESC> d3dLayout;
    d3dLayout.Reserve(elements.Num());

    TEString hlslStruct = "struct VS_IN {\n";

    for (int i = 0; i < elements.Num(); i++)
    {
        const auto &element = elements[i];
        D3D11_INPUT_ELEMENT_DESC desc = {};
        desc.InputSlot = 0;
        desc.AlignedByteOffset = static_cast<UINT>(element.Offset);
        desc.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
        desc.InstanceDataStepRate = 0;

        TEString name = element.Name;
        if (name.find("a_") == 0)
            name = name.substr(2);

        if (name.find("Position") != TEString::npos || name.find("pos") != TEString::npos)
        {
            desc.SemanticName = "POSITION";
            desc.SemanticIndex = 0;
        }
        else if (name.find("Color") != TEString::npos || name.find("col") != TEString::npos)
        {
            desc.SemanticName = "COLOR";
            desc.SemanticIndex = 0;
        }
        else if (name.find("TexCoord") != TEString::npos || name.find("uv") != TEString::npos)
        {
            desc.SemanticName = "TEXCOORD";
            desc.SemanticIndex = 0;
        }
        else if (name.find("TexIndex") != TEString::npos)
        {
            desc.SemanticName = "TEXCOORD";
            desc.SemanticIndex = 1;
        }
        else if (name.find("TilingFactor") != TEString::npos)
        {
            desc.SemanticName = "TEXCOORD";
            desc.SemanticIndex = 2;
        }
        else if (name.find("EntityID") != TEString::npos)
        {
            desc.SemanticName = "TEXCOORD";
            desc.SemanticIndex = 3;
        }
        else
        {
            desc.SemanticName = "TEXCOORD";
            desc.SemanticIndex = static_cast<UINT>(i);
        }

        TEString typeStr = "float";
        switch (element.Type)
        {
        case ShaderDataType::Float:
            desc.Format = DXGI_FORMAT_R32_FLOAT;
            typeStr = "float";
            break;
        case ShaderDataType::Float2:
            desc.Format = DXGI_FORMAT_R32G32_FLOAT;
            typeStr = "float2";
            break;
        case ShaderDataType::Float3:
            desc.Format = DXGI_FORMAT_R32G32B32_FLOAT;
            typeStr = "float3";
            break;
        case ShaderDataType::Float4:
            desc.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
            typeStr = "float4";
            break;
        case ShaderDataType::Int:
            desc.Format = DXGI_FORMAT_R32_SINT;
            typeStr = "int";
            break;
        case ShaderDataType::Int2:
            desc.Format = DXGI_FORMAT_R32G32_SINT;
            typeStr = "int2";
            break;
        case ShaderDataType::Int3:
            desc.Format = DXGI_FORMAT_R32G32B32_SINT;
            typeStr = "int3";
            break;
        case ShaderDataType::Int4:
            desc.Format = DXGI_FORMAT_R32G32B32A32_SINT;
            typeStr = "int4";
            break;
        case ShaderDataType::Bool:
            desc.Format = DXGI_FORMAT_R8_UINT;
            typeStr = "uint";
            break;
        default:
            desc.Format = DXGI_FORMAT_R32G32B32_FLOAT;
            typeStr = "float3";
            break;
        }

        d3dLayout.Add(desc);
        hlslStruct += "    " + typeStr + " attr" + TEString::FromInt(i) + " : " + desc.SemanticName +
                      TEString::FromInt(desc.SemanticIndex) + ";\n";
    }

    hlslStruct += "};\nfloat4 VSMain(VS_IN input) : SV_POSITION { return float4(0, 0, 0, 1); }\n";

    ID3D10Blob *vsBlob = nullptr;
    ID3D10Blob *errBlob = nullptr;
    HRESULT hr = D3DCompile(hlslStruct.c_str(), hlslStruct.size(), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0,
                            &vsBlob, &errBlob);
    if (SUCCEEDED(hr) && vsBlob)
    {
        HRESULT layoutHr =
            ctx.Device->CreateInputLayout(d3dLayout.GetData(), static_cast<UINT>(d3dLayout.Num()),
                                          vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_InputLayout);
        if (FAILED(layoutHr))
        {
            TE_CORE_ERROR("[DirectX11] Failed to create InputLayout: 0x{0:x}", static_cast<uint32_t>(layoutHr));
        }
        vsBlob->Release();
    }
    else
    {
        if (errBlob)
        {
            TE_CORE_ERROR("[DirectX11] Failed to compile signature VS for InputLayout:\n{0}",
                          static_cast<char *>(errBlob->GetBufferPointer()));
            errBlob->Release();
        }
    }
}

void DirectX11VertexArray::SetIndexBuffer(const TERef<IndexBuffer> &indexBuffer)
{
    m_IndexBuffer = indexBuffer;
    if (m_IndexBuffer)
        m_IndexBuffer->Bind();
}
