#pragma once
#include "PreRequisites.h"
#include "Renderer/DirectX11/DirectX11Shader.hpp"
#include "ShaderLibrary.hpp"

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)

class DirectX11ShaderLibrary : public ShaderLibrary
{
public:
    // ===== DirectX11-Specific Shader Creation =====
    static TERef<DirectX11Shader> CreateDirectX11BasicShader();
    static TERef<DirectX11Shader> CreateDirectX11TextureShader();
    static TERef<DirectX11Shader> CreateDirectX11ColorShader();
    static TERef<DirectX11Shader> CreateDirectX11StandardShader();
    static TERef<DirectX11Shader> CreateDirectX11LightingShader();
    static TERef<DirectX11Shader> CreateDirectX11ParticleShader();
    static TERef<DirectX11Shader> CreateDirectX11PostProcessShader();
    static TERef<DirectX11Shader> CreateDirectX11UIShader();
    static TERef<DirectX11Shader> CreateDirectX11Light2DShader();
    static TERef<DirectX11Shader> CreateDirectX11AmbientGradientShader();
    static TERef<DirectX11Shader> CreateDirectX11LightBlendShader();
    static TERef<DirectX11Shader> CreateDirectX11Batch2DShader();
    static TERef<DirectX11Shader> CreateDirectX11Instanced2DShader();
    static TERef<DirectX11Shader> CreateDirectX11InstancedCircle2DShader();
    static TERef<DirectX11Shader> CreateDirectX11Material2DUberShader();

    // ===== HLSL Shader Sources =====
    static TEString GetHLSLBasicVertexShader();
    static TEString GetHLSLBasicPixelShader();

    static TEString GetHLSLTextureVertexShader();
    static TEString GetHLSLTexturePixelShader();

    static TEString GetHLSLColorVertexShader();
    static TEString GetHLSLColorPixelShader();

    static TEString GetHLSLLight2DVertexShader();
    static TEString GetHLSLLight2DPixelShader();

    static TEString GetHLSLAmbientGradientPixelShader();
    static TEString GetHLSLLightBlendVertexShader();
    static TEString GetHLSLLightBlendPixelShader();

    static TEString GetHLSLBatch2DVertexShader();
    static TEString GetHLSLBatch2DPixelShader();
    static TEString GetHLSLInstanced2DVertexShader();
    static TEString GetHLSLInstanced2DPixelShader();
    static TEString GetHLSLInstancedCircle2DVertexShader();
    static TEString GetHLSLInstancedCircle2DPixelShader();
    static TEString GetHLSLMaterial2DUberPixelShader();
};

#endif // TE_SUPPORT_DIRECTX11 && TE_PLATFORM_WINDOWS
