#include "PreRequisites.h"
// Windows headers first to prevent macro pollution
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d11.h>
#include <d3dcommon.h>
#include <d3dcompiler.h>

#include <d3d11shader.h>

#pragma comment(lib, "dxguid.lib")

// Engine headers after Windows/D3D11
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "Renderer/DirectX11/DirectX11Shader.hpp"
#include "Log.h"

// ID3DBlob is typedef'd as ID3D10Blob in d3dcommon.h — use ID3D10Blob throughout
typedef ID3D10Blob ID3DBlob;

// -------------------------------------------------------------------------
//  Internal helper: compile HLSL source to bytecode
// -------------------------------------------------------------------------
static ID3D10Blob *CompileHLSL(const TEString &src, const char *entryPoint, const char *target)
{
    ID3D10Blob *codeBlob = nullptr;
    ID3D10Blob *errorBlob = nullptr;

    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined(_DEBUG) || defined(TE_DEBUG)
    flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#else
    flags |= D3DCOMPILE_OPTIMIZATION_LEVEL3;
#endif

    HRESULT hr = D3DCompile(src.c_str(), src.size(),
                            nullptr, // source name (used in error messages)
                            nullptr, // macros
                            nullptr, // includes
                            entryPoint, target, flags, 0, &codeBlob, &errorBlob);

    if (FAILED(hr))
    {
        if (errorBlob)
        {
            TE_CORE_ERROR("[DirectX11] Shader compile error ({0}):\n{1}", entryPoint,
                          static_cast<char *>(errorBlob->GetBufferPointer()));
            errorBlob->Release();
        }
        else
        {
            TE_CORE_ERROR("[DirectX11] Shader compile failed: 0x{0:x}", static_cast<uint32_t>(hr));
        }
        return nullptr;
    }
    if (errorBlob)
        errorBlob->Release();
    return codeBlob;
}

// -------------------------------------------------------------------------
//  Internal helper: Dynamic HLSL Shader Reflection (mirrors glGetUniformLocation)
// -------------------------------------------------------------------------
static void ReflectShaderBytecode(ID3D10Blob *blob, TEMap<TEString, uint32_t> &outOffsets)
{
    if (!blob)
        return;

    ID3D11ShaderReflection *reflector = nullptr;
    HRESULT hr =
        D3DReflect(blob->GetBufferPointer(), blob->GetBufferSize(), IID_ID3D11ShaderReflection, (void **)&reflector);
    if (FAILED(hr) || !reflector)
        return;

    D3D11_SHADER_DESC shaderDesc;
    if (SUCCEEDED(reflector->GetDesc(&shaderDesc)))
    {
        for (UINT i = 0; i < shaderDesc.ConstantBuffers; ++i)
        {
            ID3D11ShaderReflectionConstantBuffer *cb = reflector->GetConstantBufferByIndex(i);
            if (!cb)
                continue;

            D3D11_SHADER_BUFFER_DESC cbDesc;
            if (FAILED(cb->GetDesc(&cbDesc)))
                continue;

            for (UINT j = 0; j < cbDesc.Variables; ++j)
            {
                ID3D11ShaderReflectionVariable *var = cb->GetVariableByIndex(j);
                if (!var)
                    continue;

                D3D11_SHADER_VARIABLE_DESC varDesc;
                if (SUCCEEDED(var->GetDesc(&varDesc)))
                {
                    // varDesc.StartOffset is in bytes -> convert to float index
                    outOffsets[varDesc.Name] = varDesc.StartOffset / 4;
                }
            }
        }
    }

    reflector->Release();
}

// -------------------------------------------------------------------------
//  Constructor
// -------------------------------------------------------------------------
DirectX11Shader::DirectX11Shader(const TEString &vertexSrc, const TEString &fragmentSrc)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device)
    {
        TE_CORE_ERROR("[DirectX11] Shader: Device is null. Call InitWithWindow first.");
        return;
    }

    // --- Vertex shader ---
    m_VSBlob = CompileHLSL(vertexSrc, "VSMain", "vs_5_0");
    if (!m_VSBlob)
        return;

    HRESULT hr = ctx.Device->CreateVertexShader(m_VSBlob->GetBufferPointer(), m_VSBlob->GetBufferSize(), nullptr,
                                                &m_VertexShader);
    if (FAILED(hr))
    {
        TE_CORE_ERROR("[DirectX11] CreateVertexShader failed: 0x{0:x}", static_cast<uint32_t>(hr));
        return;
    }

    // --- Pixel shader ---
    ID3D10Blob *psBlob = CompileHLSL(fragmentSrc, "PSMain", "ps_5_0");
    if (psBlob)
    {
        ctx.Device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_PixelShader);
    }

    // --- Dynamic HLSL Reflection: query uniform offsets from compiled bytecode ---
    ReflectShaderBytecode(m_VSBlob, m_UniformOffsets);
    if (psBlob)
    {
        ReflectShaderBytecode(psBlob, m_UniformOffsets);
        psBlob->Release();
    }

    // Standard uniform aliases
    if (m_UniformOffsets.find("u_Transform") != m_UniformOffsets.end())
        m_UniformOffsets["u_Model"] = m_UniformOffsets["u_Transform"];
    if (m_UniformOffsets.find("u_ViewProjection") != m_UniformOffsets.end())
        m_UniformOffsets["u_View"] = m_UniformOffsets["u_ViewProjection"];

    // Compute dynamic allocation cursor beyond all reflected variables
    uint32_t maxReflectedOffset = 0;
    for (const auto &pair : m_UniformOffsets)
    {
        if (pair.second > maxReflectedOffset)
            maxReflectedOffset = pair.second;
    }
    m_NextOffset = maxReflectedOffset + 16;

    // --- Constant buffer (1024 bytes, must be a multiple of 16) ---
    D3D11_BUFFER_DESC cbDesc = {};
    cbDesc.ByteWidth = sizeof(DX11ConstantBufferData);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    hr = ctx.Device->CreateBuffer(&cbDesc, nullptr, &m_ConstantBuffer);
    if (FAILED(hr))
        TE_CORE_ERROR("[DirectX11] CreateBuffer (constant) failed: 0x{0:x}", static_cast<uint32_t>(hr));

    // Initialize sensible defaults for discovered matrices & parameters
    auto itTransform = m_UniformOffsets.find("u_Transform");
    if (itTransform != m_UniformOffsets.end())
    {
        uint32_t o = itTransform->second;
        m_CBData.Data[o + 0] = 1.0f;
        m_CBData.Data[o + 5] = 1.0f;
        m_CBData.Data[o + 10] = 1.0f;
        m_CBData.Data[o + 15] = 1.0f;
    }
    auto itVP = m_UniformOffsets.find("u_ViewProjection");
    if (itVP != m_UniformOffsets.end())
    {
        uint32_t o = itVP->second;
        m_CBData.Data[o + 0] = 1.0f;
        m_CBData.Data[o + 5] = 1.0f;
        m_CBData.Data[o + 10] = 1.0f;
        m_CBData.Data[o + 15] = 1.0f;
    }
    auto itColor = m_UniformOffsets.find("u_Color");
    if (itColor != m_UniformOffsets.end())
    {
        uint32_t o = itColor->second;
        m_CBData.Data[o + 0] = 1.0f;
        m_CBData.Data[o + 1] = 1.0f;
        m_CBData.Data[o + 2] = 1.0f;
        m_CBData.Data[o + 3] = 1.0f;
    }
    auto itIntensity = m_UniformOffsets.find("u_Intensity");
    if (itIntensity != m_UniformOffsets.end())
    {
        m_CBData.Data[itIntensity->second] = 1.0f;
    }
    auto itFalloff = m_UniformOffsets.find("u_FalloffExponent");
    if (itFalloff != m_UniformOffsets.end())
    {
        m_CBData.Data[itFalloff->second] = 1.0f;
    }

    m_Dirty = true;
}

const DirectX11Shader *DirectX11Shader::s_ActiveShader = nullptr;

void DirectX11Shader::FlushActiveShader()
{
    if (s_ActiveShader && s_ActiveShader->m_Dirty)
    {
        s_ActiveShader->FlushConstantBuffer();
    }
}

DirectX11Shader::~DirectX11Shader()
{
    if (s_ActiveShader == this)
        s_ActiveShader = nullptr;

    if (m_ConstantBuffer)
    {
        m_ConstantBuffer->Release();
        m_ConstantBuffer = nullptr;
    }
    if (m_VSBlob)
    {
        m_VSBlob->Release();
        m_VSBlob = nullptr;
    }
    if (m_PixelShader)
    {
        m_PixelShader->Release();
        m_PixelShader = nullptr;
    }
    if (m_VertexShader)
    {
        m_VertexShader->Release();
        m_VertexShader = nullptr;
    }
}

// -------------------------------------------------------------------------
//  Bind / Unbind
// -------------------------------------------------------------------------
void DirectX11Shader::Bind() const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    s_ActiveShader = this;

    ctx.DeviceContext->VSSetShader(m_VertexShader, nullptr, 0);
    ctx.DeviceContext->PSSetShader(m_PixelShader, nullptr, 0);

    if (m_Dirty)
        FlushConstantBuffer();

    if (m_ConstantBuffer)
    {
        ctx.DeviceContext->VSSetConstantBuffers(0, 1, &m_ConstantBuffer);
        ctx.DeviceContext->PSSetConstantBuffers(0, 1, &m_ConstantBuffer);
    }
}

void DirectX11Shader::Unbind() const
{
    if (s_ActiveShader == this)
        s_ActiveShader = nullptr;

    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;
    ctx.DeviceContext->VSSetShader(nullptr, nullptr, 0);
    ctx.DeviceContext->PSSetShader(nullptr, nullptr, 0);
}

// -------------------------------------------------------------------------
//  Upload CPU-side constant buffer to GPU
// -------------------------------------------------------------------------
void DirectX11Shader::FlushConstantBuffer() const
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext || !m_ConstantBuffer)
        return;

    D3D11_MAPPED_SUBRESOURCE mapped;
    if (SUCCEEDED(ctx.DeviceContext->Map(m_ConstantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
    {
        TEMemory::Copy(mapped.pData, m_CBData.Data.Data(), sizeof(m_CBData));
        ctx.DeviceContext->Unmap(m_ConstantBuffer, 0);
    }
    m_Dirty = false;
}

// -------------------------------------------------------------------------
//  Uniform helpers — pack data into flat float array, respecting HLSL alignment
// -------------------------------------------------------------------------
static uint32_t AlignOffset(uint32_t floatOffset, uint32_t floatsNeeded)
{
    // D3D11 constant buffer packing: a value must not straddle a 16-byte (4-float) boundary.
    uint32_t boundary = (floatOffset / 4) * 4;
    if (floatOffset != boundary && (floatOffset % 4) + floatsNeeded > 4)
        floatOffset = boundary + 4;
    return floatOffset;
}

void DirectX11Shader::SetUniformMat4(const TEString &name, const TEMatrix4 &value)
{
    auto it = m_UniformOffsets.find(name);
    uint32_t offset;
    if (it == m_UniformOffsets.end())
    {
        offset = AlignOffset(m_NextOffset, 16);
        m_UniformOffsets[name] = offset;
        m_NextOffset = offset + 16;
    }
    else
    {
        offset = it->second;
    }
    if (offset + 16 <= 256)
    {
        TEMemory::Copy(&m_CBData.Data[offset], &value.m[0][0], 16 * sizeof(float));
    }
    m_Dirty = true;
}

void DirectX11Shader::SetUniform4f(const TEString &name, const TEVector4 &value)
{
    auto it = m_UniformOffsets.find(name);
    uint32_t offset;
    if (it == m_UniformOffsets.end())
    {
        offset = AlignOffset(m_NextOffset, 4);
        m_UniformOffsets[name] = offset;
        m_NextOffset = offset + 4;
    }
    else
    {
        offset = it->second;
    }
    if (offset + 4 <= 256)
    {
        float data[4] = {value.x, value.y, value.z, value.w};
        TEMemory::Copy(&m_CBData.Data[offset], data, 4 * sizeof(float));
    }
    m_Dirty = true;
}

void DirectX11Shader::SetUniform3f(const TEString &name, const TEVector &value)
{
    auto it = m_UniformOffsets.find(name);
    uint32_t offset;
    if (it == m_UniformOffsets.end())
    {
        offset = AlignOffset(m_NextOffset, 3);
        m_UniformOffsets[name] = offset;
        m_NextOffset = offset + 4; // vec3 occupies a full 4-float slot in HLSL cbuffer
    }
    else
    {
        offset = it->second;
    }
    if (offset + 3 <= 256)
    {
        float data[3] = {value.x, value.y, value.z};
        TEMemory::Copy(&m_CBData.Data[offset], data, 3 * sizeof(float));
    }
    m_Dirty = true;
}

void DirectX11Shader::SetUniform2f(const TEString &name, const TEVector2 &value)
{
    auto it = m_UniformOffsets.find(name);
    uint32_t offset;
    if (it == m_UniformOffsets.end())
    {
        offset = AlignOffset(m_NextOffset, 2);
        m_UniformOffsets[name] = offset;
        m_NextOffset = offset + 2;
    }
    else
    {
        offset = it->second;
    }
    if (offset + 2 <= 256)
    {
        float data[2] = {value.x, value.y};
        TEMemory::Copy(&m_CBData.Data[offset], data, 2 * sizeof(float));
    }
    m_Dirty = true;
}

void DirectX11Shader::SetUniform1f(const TEString &name, float value)
{
    auto it = m_UniformOffsets.find(name);
    uint32_t offset;
    if (it == m_UniformOffsets.end())
    {
        offset = m_NextOffset++;
        m_UniformOffsets[name] = offset;
    }
    else
    {
        offset = it->second;
    }
    if (offset < 256)
        m_CBData.Data[offset] = value;
    m_Dirty = true;
}

void DirectX11Shader::SetUniform1i(const TEString &name, int value)
{
    auto it = m_UniformOffsets.find(name);
    uint32_t offset;
    if (it == m_UniformOffsets.end())
    {
        offset = m_NextOffset++;
        m_UniformOffsets[name] = offset;
    }
    else
    {
        offset = it->second;
    }
    if (offset < 256)
        TEMemory::Copy(&m_CBData.Data[offset], &value, sizeof(int));
    m_Dirty = true;
}
