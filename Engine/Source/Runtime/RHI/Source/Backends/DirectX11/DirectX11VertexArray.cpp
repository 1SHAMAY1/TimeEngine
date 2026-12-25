#include "PreRequisites.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "Renderer/DirectX11/DirectX11VertexArray.hpp"
#include "Renderer/DirectX11/DirectX11VertexBuffer.hpp"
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

    // Set input layout (describes per-vertex + per-instance attribute format to the IA stage)
    if (m_InputLayout)
        ctx.DeviceContext->IASetInputLayout(m_InputLayout);
    ctx.DeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // Bind every vertex/instance buffer to its respective input slot
    for (uint32_t slot = 0; slot < TECast<uint32_t>(m_VertexBuffers.Num()); ++slot)
    {
        if (auto *dxVB = TECast<DirectX11VertexBuffer *>(m_VertexBuffers[slot].get()))
            dxVB->BindToSlot(slot);
    }
    if (m_IndexBuffer)
        m_IndexBuffer->Bind();
}

void DirectX11VertexArray::Unbind() const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    ctx.DeviceContext->IASetInputLayout(nullptr);

    for (uint32_t slot = 0; slot < TECast<uint32_t>(m_VertexBuffers.Num()); ++slot)
    {
        ID3D11Buffer *nullBuf = nullptr;
        UINT stride = 0, offset = 0;
        ctx.DeviceContext->IASetVertexBuffers(slot, 1, &nullBuf, &stride, &offset);
    }
    if (m_IndexBuffer)
        m_IndexBuffer->Unbind();
}

void DirectX11VertexArray::AddVertexBuffer(const TERef<VertexBuffer> &vertexBuffer)
{
    if (!vertexBuffer)
        return;

    m_VertexBuffers.Add(vertexBuffer);
    RebuildInputLayout();
}

void DirectX11VertexArray::RebuildInputLayout()
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device)
        return;

    if (m_InputLayout)
    {
        m_InputLayout->Release();
        m_InputLayout = nullptr;
    }

    TEArray<D3D11_INPUT_ELEMENT_DESC> d3dLayout;
    TEString hlslStruct = "struct VS_IN {\n";
    uint32_t attrIndex = 0;
    uint32_t colorIdx = 0;
    uint32_t posIdx = 0;
    uint32_t texCoordIdx = 0;
    uint32_t modelIdx = 0;

    for (uint32_t slot = 0; slot < TECast<uint32_t>(m_VertexBuffers.Num()); ++slot)
    {
        const BufferLayout &layout = m_VertexBuffers[slot]->GetLayout();
        const auto &elements = layout.GetElements();
        if (elements.IsEmpty())
        {
            TE_CORE_ERROR("[DirectX11] VertexArray::AddVertexBuffer: VertexBuffer at slot {0} has no layout!", slot);
            continue;
        }

        for (int i = 0; i < elements.Num(); i++)
        {
            const auto &element = elements[i];
            const bool isInstance = (element.InstanceDivisor > 0);
            const UINT stepRate = isInstance ? element.InstanceDivisor : 0u;
            const D3D11_INPUT_CLASSIFICATION slotClass =
                isInstance ? D3D11_INPUT_PER_INSTANCE_DATA : D3D11_INPUT_PER_VERTEX_DATA;

            TEString name = element.Name;
            if (name.find("a_") == 0 || name.find("i_") == 0)
                name = name.substr(2);

            const char *semanticName = "TEXCOORD";
            UINT semanticIndex = 0;
            if (name.find("Position") != TEString::npos || name.find("pos") != TEString::npos)
            {
                semanticName = "POSITION";
                semanticIndex = posIdx++;
            }
            else if (name.find("Color") != TEString::npos || name.find("col") != TEString::npos)
            {
                semanticName = "COLOR";
                semanticIndex = colorIdx++;
            }
            else if (name.find("Model") != TEString::npos || name.find("Transform") != TEString::npos)
            {
                semanticName = "INSTANCE_MODEL";
                semanticIndex = modelIdx;
            }
            else if (name.find("TexCoord") != TEString::npos || name.find("uv") != TEString::npos ||
                     name.find("UVRect") != TEString::npos)
            {
                semanticName = "TEXCOORD";
                semanticIndex = texCoordIdx++;
            }
            else if (name.find("TexIndex") != TEString::npos)
            {
                semanticName = "TEXCOORD";
                semanticIndex = (texCoordIdx < 1) ? 1 : texCoordIdx;
                texCoordIdx = semanticIndex + 1;
            }
            else if (name.find("TilingFactor") != TEString::npos)
            {
                semanticName = "TEXCOORD";
                semanticIndex = (texCoordIdx < 2) ? 2 : texCoordIdx;
                texCoordIdx = semanticIndex + 1;
            }
            else if (name.find("EntityID") != TEString::npos)
            {
                semanticName = "TEXCOORD";
                semanticIndex = (texCoordIdx < 3) ? 3 : texCoordIdx;
                texCoordIdx = semanticIndex + 1;
            }
            else
            {
                semanticName = "TEXCOORD";
                semanticIndex = texCoordIdx++;
            }

            if (element.Type == ShaderDataType::Mat3 || element.Type == ShaderDataType::Mat4)
            {
                const uint32_t count = element.GetComponentCount();
                const DXGI_FORMAT colFmt =
                    (count == 4) ? DXGI_FORMAT_R32G32B32A32_FLOAT : DXGI_FORMAT_R32G32B32_FLOAT;
                const char *colType = (count == 4) ? "float4" : "float3";
                for (uint32_t c = 0; c < count; ++c)
                {
                    D3D11_INPUT_ELEMENT_DESC desc = {};
                    desc.SemanticName = semanticName;
                    desc.SemanticIndex = semanticIndex + c;
                    desc.Format = colFmt;
                    desc.InputSlot = slot;
                    desc.AlignedByteOffset = static_cast<UINT>(element.Offset + sizeof(float) * count * c);
                    desc.InputSlotClass = slotClass;
                    desc.InstanceDataStepRate = stepRate;
                    d3dLayout.Add(desc);
                    hlslStruct += TEString("    ") + colType + " attr" + TEString::FromInt(attrIndex++) + " : " +
                                  desc.SemanticName + TEString::FromInt(desc.SemanticIndex) + ";\n";
                }
                if (name.find("Model") != TEString::npos || name.find("Transform") != TEString::npos)
                    modelIdx += count;
                continue;
            }

            D3D11_INPUT_ELEMENT_DESC desc = {};
            desc.SemanticName = semanticName;
            desc.SemanticIndex = semanticIndex;
            desc.InputSlot = slot;
            desc.AlignedByteOffset = static_cast<UINT>(element.Offset);
            desc.InputSlotClass = slotClass;
            desc.InstanceDataStepRate = stepRate;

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
            hlslStruct += "    " + typeStr + " attr" + TEString::FromInt(attrIndex++) + " : " + desc.SemanticName +
                          TEString::FromInt(desc.SemanticIndex) + ";\n";
        }
    }

    if (d3dLayout.IsEmpty())
        return;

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
