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
#include "RHIDeferredDestroyQueue.hpp"
#include "EngineTypes/TEThreading.hpp"
#include "Threading/TaskSystem.hpp"
#include "Log.h"

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)

// Cached sampler matrix: [filterMode: 0=Linear,1=Nearest][wrapMode: 0=Repeat,1=Clamp,2=Mirror][mipmaps: 0=Off,1=On]
static TEMutex s_SamplerMutex;
static ID3D11SamplerState *s_SamplerCache[2][3][2] = {};
static TEMap<void *, ID3D11SamplerState *> s_SRVSamplers;

static ID3D11SamplerState *GetOrCreateSampler(ID3D11Device *device, int filterMode, int wrapMode, bool generateMipmaps)
{
    TELockGuard<TEMutex> lock(s_SamplerMutex);
    int fIdx = (filterMode == 1) ? 1 : 0;
    int wIdx = (wrapMode == 1) ? 1 : (wrapMode == 2) ? 2 : 0;
    int mIdx = generateMipmaps ? 1 : 0;

    if (s_SamplerCache[fIdx][wIdx][mIdx])
        return s_SamplerCache[fIdx][wIdx][mIdx];

    if (!device)
        return nullptr;

    D3D11_TEXTURE_ADDRESS_MODE addr = D3D11_TEXTURE_ADDRESS_WRAP;
    if (wIdx == 1)
        addr = D3D11_TEXTURE_ADDRESS_CLAMP;
    else if (wIdx == 2)
        addr = D3D11_TEXTURE_ADDRESS_MIRROR;

    D3D11_FILTER filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    if (fIdx == 1)
        filter = mIdx ? D3D11_FILTER_MIN_MAG_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT;
    else
        filter = mIdx ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;

    D3D11_SAMPLER_DESC sampDesc = {};
    sampDesc.Filter = filter;
    sampDesc.AddressU = addr;
    sampDesc.AddressV = addr;
    sampDesc.AddressW = addr;
    sampDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampDesc.MinLOD = 0.0f;
    sampDesc.MaxLOD = mIdx ? D3D11_FLOAT32_MAX : 0.0f;

    ID3D11SamplerState *sampler = nullptr;
    HRESULT hr = device->CreateSamplerState(&sampDesc, &sampler);
    if (SUCCEEDED(hr) && sampler)
    {
        s_SamplerCache[fIdx][wIdx][mIdx] = sampler;
    }
    return s_SamplerCache[fIdx][wIdx][mIdx];
}

bool DirectX11CreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                              bool generateMipmaps, int filterMode, int wrapMode, void **outTexture, void **outSRV,
                              void **outSampler)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || width == 0 || height == 0)
        return false;

    bool useMips = generateMipmaps && (data != nullptr) && (width > 1 || height > 1);

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = useMips ? 0 : 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = useMips ? (D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET) : D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = useMips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;

    ID3D11Texture2D *tex = nullptr;
    HRESULT hr = S_OK;
    if (useMips)
    {
        hr = ctx.Device->CreateTexture2D(&desc, nullptr, &tex);
    }
    else
    {
        D3D11_SUBRESOURCE_DATA subData = {};
        subData.pSysMem = data;
        subData.SysMemPitch = width * 4;
        subData.SysMemSlicePitch = 0;
        hr = ctx.Device->CreateTexture2D(&desc, data ? &subData : nullptr, &tex);
    }

    if (FAILED(hr) || !tex)
    {
        TE_CORE_ERROR("[DirectX11] Failed to create 2D texture ({0}x{1}): 0x{2:x}", width, height,
                      static_cast<uint32_t>(hr));
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = useMips ? static_cast<UINT>(-1) : 1;

    ID3D11ShaderResourceView *srv = nullptr;
    hr = ctx.Device->CreateShaderResourceView(tex, &srvDesc, &srv);
    if (FAILED(hr) || !srv)
    {
        TE_CORE_ERROR("[DirectX11] Failed to create ShaderResourceView: 0x{0:x}", static_cast<uint32_t>(hr));
        tex->Release();
        return false;
    }

    if (useMips && ctx.DeviceContext)
    {
        TaskSystem::ExecuteOnRenderThreadBlocking(
            [&]()
            {
                ctx.DeviceContext->UpdateSubresource(tex, 0, nullptr, data, width * 4, 0);
                ctx.DeviceContext->GenerateMips(srv);
            });
    }

    ID3D11SamplerState *sampler = GetOrCreateSampler(ctx.Device, filterMode, wrapMode, useMips);
    {
        TELockGuard<TEMutex> lock(s_SamplerMutex);
        s_SRVSamplers[reinterpret_cast<void *>(srv)] = sampler;
    }

    *outTexture = reinterpret_cast<void *>(tex);
    *outSRV = reinterpret_cast<void *>(srv);
    if (outSampler)
        *outSampler = reinterpret_cast<void *>(sampler);
    return true;
}

static void ReleaseDX11TextureCOM(uint64_t handle, uint64_t /*aux*/)
{
    IUnknown *unk = reinterpret_cast<IUnknown *>(static_cast<uintptr_t>(handle));
    if (unk)
        unk->Release();
}

void DirectX11DestroyTexture(void *texture, void *srv)
{
    const bool hasDevice = (DX11Context::Get().Device != nullptr);
    if (srv)
    {
        {
            TELockGuard<TEMutex> lock(s_SamplerMutex);
            s_SRVSamplers.Remove(srv);
        }
        IUnknown *pSRV = static_cast<IUnknown *>(static_cast<ID3D11ShaderResourceView *>(srv));
        if (hasDevice)
            RHIDeferredDestroyQueue::Enqueue(ReleaseDX11TextureCOM,
                                             static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pSRV)));
        else
            pSRV->Release();
    }
    if (texture)
    {
        IUnknown *pTex = static_cast<IUnknown *>(static_cast<ID3D11Texture2D *>(texture));
        if (hasDevice)
            RHIDeferredDestroyQueue::Enqueue(ReleaseDX11TextureCOM,
                                             static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pTex)));
        else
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

    ID3D11SamplerState *sampler = nullptr;
    {
        TELockGuard<TEMutex> lock(s_SamplerMutex);
        if (ID3D11SamplerState **found = s_SRVSamplers.Find(srv))
            sampler = *found;
    }
    if (!sampler)
        sampler = GetOrCreateSampler(ctx.Device, 0, 0, false);
    if (sampler)
        ctx.DeviceContext->PSSetSamplers(slot, 1, &sampler);
}

void DirectX11UnbindTexture(uint32_t slot)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.DeviceContext)
        return;

    ID3D11ShaderResourceView *nullSRV = nullptr;
    ctx.DeviceContext->PSSetShaderResources(slot, 1, &nullSRV);
}

void DirectX11UpdateTextureParameters(void *texture, void *srv, void **ioSampler, int filterMode, int wrapMode,
                                      bool generateMipmaps)
{
    DX11Context &ctx = DX11Context::Get();
    if (!ctx.Device || !srv)
        return;

    bool hasMipChain = false;
    if (texture)
    {
        ID3D11Texture2D *pTex = static_cast<ID3D11Texture2D *>(texture);
        D3D11_TEXTURE2D_DESC desc = {};
        pTex->GetDesc(&desc);
        hasMipChain = (desc.MipLevels == 0 || desc.MipLevels > 1);
        if (generateMipmaps && hasMipChain && ctx.DeviceContext)
        {
            TaskSystem::ExecuteOnRenderThreadBlocking(
                [&]() { ctx.DeviceContext->GenerateMips(static_cast<ID3D11ShaderResourceView *>(srv)); });
        }
    }

    ID3D11SamplerState *sampler = GetOrCreateSampler(ctx.Device, filterMode, wrapMode, generateMipmaps && hasMipChain);
    {
        TELockGuard<TEMutex> lock(s_SamplerMutex);
        s_SRVSamplers[srv] = sampler;
    }
    if (ioSampler)
        *ioSampler = reinterpret_cast<void *>(sampler);
}

void DirectX11ShutdownTextureSamplers()
{
    TELockGuard<TEMutex> lock(s_SamplerMutex);
    s_SRVSamplers.Clear();
    for (int f = 0; f < 2; ++f)
    {
        for (int w = 0; w < 3; ++w)
        {
            for (int m = 0; m < 2; ++m)
            {
                if (s_SamplerCache[f][w][m])
                {
                    s_SamplerCache[f][w][m]->Release();
                    s_SamplerCache[f][w][m] = nullptr;
                }
            }
        }
    }
}

#endif
