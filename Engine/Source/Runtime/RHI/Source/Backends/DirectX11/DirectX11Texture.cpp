#include "PreRequisites.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d11.h>

#include "Renderer/DirectX11/DirectX11Texture.hpp"
#include "Renderer/DirectX11/DirectX11RendererAPI.hpp"
#include "Log.h"

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)

static ID3D11SamplerState *s_LinearSampler = nullptr;

static void EnsureSampler(ID3D11Device *device)
{
    if (!s_LinearSampler && device)
    {
        D3D11_SAMPLER_DESC sampDesc = {};
        sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sampDesc.MinLOD = 0;
        sampDesc.MaxLOD = D3D11_FLOAT32_MAX;
        device->CreateSamplerState(&sampDesc, &s_LinearSampler);
    }
}

bool DirectX11CreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                             void **outTexture, void **outSRV)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || width == 0 || height == 0)
        return false;

    EnsureSampler(ctx.Device);

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    D3D11_SUBRESOURCE_DATA subData = {};
    subData.pSysMem = data;
    subData.SysMemPitch = width * 4;
    subData.SysMemSlicePitch = 0;

    ID3D11Texture2D *tex = nullptr;
    HRESULT hr = ctx.Device->CreateTexture2D(&desc, data ? &subData : nullptr, &tex);
    if (FAILED(hr) || !tex)
    {
        TE_CORE_ERROR("[DirectX11] Failed to create 2D texture ({0}x{1}): 0x{2:x}", width, height, static_cast<uint32_t>(hr));
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = 1;

    ID3D11ShaderResourceView *srv = nullptr;
    hr = ctx.Device->CreateShaderResourceView(tex, &srvDesc, &srv);
    if (FAILED(hr) || !srv)
    {
        TE_CORE_ERROR("[DirectX11] Failed to create ShaderResourceView: 0x{0:x}", static_cast<uint32_t>(hr));
        tex->Release();
        return false;
    }

    *outTexture = reinterpret_cast<void *>(tex);
    *outSRV = reinterpret_cast<void *>(srv);
    return true;
}

void DirectX11DestroyTexture(void *texture, void *srv)
{
    if (srv)
    {
        ID3D11ShaderResourceView *pSRV = static_cast<ID3D11ShaderResourceView *>(srv);
        pSRV->Release();
    }
    if (texture)
    {
        ID3D11Texture2D *pTex = static_cast<ID3D11Texture2D *>(texture);
        pTex->Release();
    }
}

void DirectX11BindTexture(void *srv, uint32_t slot)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    ID3D11ShaderResourceView *pSRV = static_cast<ID3D11ShaderResourceView *>(srv);
    ctx.DeviceContext->PSSetShaderResources(slot, 1, &pSRV);
    if (s_LinearSampler)
    {
        ctx.DeviceContext->PSSetSamplers(slot, 1, &s_LinearSampler);
    }
}

void DirectX11UnbindTexture(uint32_t slot)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    ID3D11ShaderResourceView *nullSRV = nullptr;
    ctx.DeviceContext->PSSetShaderResources(slot, 1, &nullSRV);
}

#endif
