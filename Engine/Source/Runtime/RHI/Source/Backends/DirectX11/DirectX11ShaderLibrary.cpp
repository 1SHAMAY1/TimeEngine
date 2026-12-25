#include "PreRequisites.h"
#include "Renderer/DirectX11/DirectX11ShaderLibrary.hpp"
#include "RendererContext.hpp"

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)

// ===== Factory Methods =====
TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11BasicShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLBasicVertexShader(), GetHLSLBasicPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11TextureShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLTextureVertexShader(), GetHLSLTexturePixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11ColorShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLColorVertexShader(), GetHLSLColorPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11StandardShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLColorVertexShader(), GetHLSLColorPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11LightingShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLBasicVertexShader(), GetHLSLBasicPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11ParticleShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLBasicVertexShader(), GetHLSLBasicPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11PostProcessShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLTextureVertexShader(), GetHLSLTexturePixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11UIShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLTextureVertexShader(), GetHLSLTexturePixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11Light2DShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLLight2DVertexShader(), GetHLSLLight2DPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11AmbientGradientShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLLight2DVertexShader(), GetHLSLAmbientGradientPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11LightBlendShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLLightBlendVertexShader(), GetHLSLLightBlendPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11Batch2DShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLBatch2DVertexShader(), GetHLSLBatch2DPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11Instanced2DShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLInstanced2DVertexShader(), GetHLSLInstanced2DPixelShader());
}

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11InstancedCircle2DShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLInstancedCircle2DVertexShader(), GetHLSLInstancedCircle2DPixelShader());
}

// ===== HLSL Shader Definitions =====

TEString DirectX11ShaderLibrary::GetHLSLBasicVertexShader()
{
    return R"(
cbuffer PerDraw : register(b0)
{
    float4x4 u_Transform;
    float4x4 u_ViewProjection;
};

struct VS_INPUT
{
    float3 Position : POSITION;
    float4 Color    : COLOR;
    float2 TexCoord : TEXCOORD;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Color    : COLOR;
    float2 TexCoord : TEXCOORD;
};

PS_INPUT VSMain(VS_INPUT input)
{
    PS_INPUT output;
    output.Position = mul(u_ViewProjection, mul(u_Transform, float4(input.Position, 1.0f)));
    output.Color    = input.Color;
    output.TexCoord = input.TexCoord;
    return output;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLBasicPixelShader()
{
    return R"(
cbuffer PerMaterial : register(b0)
{
    float4 u_Color;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Color    : COLOR;
    float2 TexCoord : TEXCOORD;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    return input.Color * u_Color;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLTextureVertexShader()
{
    return R"(
cbuffer PerDraw : register(b0)
{
    float4x4 u_Transform;
    float4x4 u_ViewProjection;
};

struct VS_INPUT
{
    float3 Position : POSITION;
    float4 Color    : COLOR;
    float2 TexCoord : TEXCOORD;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Color    : COLOR;
    float2 TexCoord : TEXCOORD;
};

PS_INPUT VSMain(VS_INPUT input)
{
    PS_INPUT output;
    output.Position = mul(u_ViewProjection, mul(u_Transform, float4(input.Position, 1.0f)));
    output.Color    = input.Color;
    output.TexCoord = input.TexCoord;
    return output;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLTexturePixelShader()
{
    return R"(
Texture2D    g_Texture : register(t0);
SamplerState g_Sampler : register(s0);

cbuffer PerMaterial : register(b0)
{
    float4x4 _vs_Transform;
    float4x4 _vs_ViewProj;
    float4   u_Color;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Color    : COLOR;
    float2 TexCoord : TEXCOORD;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    return g_Texture.Sample(g_Sampler, input.TexCoord) * input.Color * u_Color;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLColorVertexShader() { return GetHLSLBasicVertexShader(); }

TEString DirectX11ShaderLibrary::GetHLSLColorPixelShader() { return GetHLSLBasicPixelShader(); }

TEString DirectX11ShaderLibrary::GetHLSLLight2DVertexShader()
{
    return R"(
cbuffer PerDraw : register(b0)
{
    float4x4 u_Transform;
    float4x4 u_ViewProjection;
};

struct VS_INPUT
{
    float3 Position : POSITION;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
};

PS_INPUT VSMain(VS_INPUT input)
{
    PS_INPUT output;
    output.Position = mul(u_ViewProjection, mul(u_Transform, float4(input.Position, 1.0f)));
    output.LocalPos = input.Position.xy * 2.0f;
    return output;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLLight2DPixelShader()
{
    return R"(
cbuffer LightParams : register(b0)
{
    float4x4 _vs_Transform;
    float4x4 _vs_ViewProj;
    float4   u_Color;
    float    u_Intensity;
    int      u_LightType;
    float2   u_Direction;
    float    u_InnerAngle;
    float    u_OuterAngle;
    float    u_LineLength;
    float    u_Radius;
    float    u_FalloffExponent;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    float falloff = 0.0f;

    if (u_LightType == 0 || u_LightType == 1) // Point & Spot
    {
        float dist = length(input.LocalPos);
        if (dist > 1.0f)
            discard;

        float baseFalloff = pow(saturate(1.0f - dist), max(u_FalloffExponent, 0.001f));
        float core = exp(-dist * 10.0f) * 2.0f;
        falloff = (baseFalloff + core) * max(u_Intensity, 0.0f);

        if (u_LightType == 1) // Spot
        {
            float radInner = radians(u_InnerAngle);
            float radOuter = radians(u_OuterAngle);
            float cosTheta = dot(normalize(input.LocalPos), normalize(u_Direction));
            float cosInner = cos(radInner);
            float cosOuter = cos(radOuter);

            float spotEffect = smoothstep(cosOuter, cosInner, cosTheta);
            falloff *= spotEffect;
        }
    }
    else if (u_LightType == 2) // Line
    {
        float halfLen = u_LineLength * 0.5f;
        float r = max(u_Radius, 0.001f);
        float quadX = u_LineLength + r * 2.0f;
        float quadY = r * 2.0f;
        float2 p = input.LocalPos * float2(quadX * 0.5f, quadY * 0.5f);

        float d = length(p - float2(clamp(p.x, -halfLen, halfLen), 0.0f));
        float dist = d / r;
        if (dist > 1.0f)
            discard;

        float baseFalloff = pow(saturate(1.0f - dist), max(u_FalloffExponent, 0.001f));
        float core = exp(-dist * 12.0f) * 1.5f;
        falloff = (baseFalloff + core) * max(u_Intensity, 0.0f);
    }

    return float4(u_Color.rgb * falloff, falloff);
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLAmbientGradientPixelShader()
{
    return R"(
cbuffer AmbientParams : register(b0)
{
    float4x4 _vs_Transform;
    float4x4 _vs_ViewProj;
    float4   u_SkyColor;
    float4   u_HorizonColor;
    float4   u_GroundColor;
    float    u_Intensity;
    float    u_HorizonHeight;
    float    u_HorizonSpread;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    float y = input.LocalPos.y * 0.5f + 0.5f;
    float3 color;
    if (y > u_HorizonHeight)
    {
        float t = saturate((y - u_HorizonHeight) / max(u_HorizonSpread, 0.0001f));
        color = lerp(u_HorizonColor.rgb, u_SkyColor.rgb, t);
    }
    else
    {
        float t = saturate((u_HorizonHeight - y) / max(u_HorizonSpread, 0.0001f));
        color = lerp(u_HorizonColor.rgb, u_GroundColor.rgb, t);
    }
    return float4(color * u_Intensity, 1.0f);
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLLightBlendVertexShader() { return GetHLSLLight2DVertexShader(); }

TEString DirectX11ShaderLibrary::GetHLSLLightBlendPixelShader()
{
    return R"(
Texture2D    u_LightTexture : register(t0);
SamplerState g_Sampler      : register(s0);

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    float2 uv = input.LocalPos * 0.5f + 0.5f;
    return u_LightTexture.Sample(g_Sampler, uv);
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLBatch2DVertexShader()
{
    return R"(
cbuffer PerFrame : register(b0)
{
    float4x4 u_ViewProjection;
};

struct VS_INPUT
{
    float3 Position     : POSITION0;
    float4 Color        : COLOR0;
    float2 TexCoord     : TEXCOORD0;
    float  TexIndex     : TEXCOORD1;
    float  TilingFactor : TEXCOORD2;
    int    EntityID     : TEXCOORD3;
};

struct PS_INPUT
{
    float4 Position     : SV_POSITION;
    float4 Color        : COLOR0;
    float2 TexCoord     : TEXCOORD0;
    float  TexIndex     : TEXCOORD1;
    float  TilingFactor : TEXCOORD2;
    nointerpolation int EntityID : TEXCOORD3;
};

PS_INPUT VSMain(VS_INPUT input)
{
    PS_INPUT output;
    output.Position     = mul(u_ViewProjection, float4(input.Position, 1.0f));
    output.Color        = input.Color;
    output.TexCoord     = input.TexCoord;
    output.TexIndex     = input.TexIndex;
    output.TilingFactor = input.TilingFactor;
    output.EntityID     = input.EntityID;
    return output;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLBatch2DPixelShader()
{
    return R"(
Texture2D u_Textures[16] : register(t0);
SamplerState g_Sampler   : register(s0);

struct PS_INPUT
{
    float4 Position     : SV_POSITION;
    float4 Color        : COLOR0;
    float2 TexCoord     : TEXCOORD0;
    float  TexIndex     : TEXCOORD1;
    float  TilingFactor : TEXCOORD2;
    nointerpolation int EntityID : TEXCOORD3;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    float4 texColor = input.Color;
    float2 uv = input.TexCoord * input.TilingFactor;
    int index = (int)(input.TexIndex + 0.5f);
    switch (index)
    {
        case 0:  texColor *= u_Textures[0].Sample(g_Sampler, uv);  break;
        case 1:  texColor *= u_Textures[1].Sample(g_Sampler, uv);  break;
        case 2:  texColor *= u_Textures[2].Sample(g_Sampler, uv);  break;
        case 3:  texColor *= u_Textures[3].Sample(g_Sampler, uv);  break;
        case 4:  texColor *= u_Textures[4].Sample(g_Sampler, uv);  break;
        case 5:  texColor *= u_Textures[5].Sample(g_Sampler, uv);  break;
        case 6:  texColor *= u_Textures[6].Sample(g_Sampler, uv);  break;
        case 7:  texColor *= u_Textures[7].Sample(g_Sampler, uv);  break;
        case 8:  texColor *= u_Textures[8].Sample(g_Sampler, uv);  break;
        case 9:  texColor *= u_Textures[9].Sample(g_Sampler, uv);  break;
        case 10: texColor *= u_Textures[10].Sample(g_Sampler, uv); break;
        case 11: texColor *= u_Textures[11].Sample(g_Sampler, uv); break;
        case 12: texColor *= u_Textures[12].Sample(g_Sampler, uv); break;
        case 13: texColor *= u_Textures[13].Sample(g_Sampler, uv); break;
        case 14: texColor *= u_Textures[14].Sample(g_Sampler, uv); break;
        case 15: texColor *= u_Textures[15].Sample(g_Sampler, uv); break;
        default: break;
    }
    if (texColor.a <= 0.001f)
        discard;
    return texColor;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLInstanced2DVertexShader()
{
    return R"(
cbuffer PerFrame : register(b0)
{
    float4x4 u_ViewProjection;
};

struct VS_INPUT
{
    float3 Position     : POSITION0;
    float2 TexCoord     : TEXCOORD0;
    float3 InstPos      : POSITION1;
    float  InstRot      : TEXCOORD1;
    float2 InstScale    : TEXCOORD2;
    float4 InstColor    : COLOR0;
    float4 InstUVRect   : TEXCOORD3;
    float  TexIndex     : TEXCOORD4;
    float  TilingFactor : TEXCOORD5;
    int    EntityID     : TEXCOORD6;
};

struct PS_INPUT
{
    float4 Position     : SV_POSITION;
    float4 Color        : COLOR0;
    float2 TexCoord     : TEXCOORD0;
    float  TexIndex     : TEXCOORD1;
    float  TilingFactor : TEXCOORD2;
    nointerpolation int EntityID : TEXCOORD3;
};

PS_INPUT VSMain(VS_INPUT input)
{
    float2 scaled = input.Position.xy * input.InstScale;
    float c = cos(input.InstRot);
    float s = sin(input.InstRot);
    float2 rotated = float2(scaled.x * c - scaled.y * s, scaled.x * s + scaled.y * c);
    float3 worldPos = float3(rotated + input.InstPos.xy, input.InstPos.z + input.Position.z);

    PS_INPUT output;
    output.Position     = mul(u_ViewProjection, float4(worldPos, 1.0f));
    output.Color        = input.InstColor;
    output.TexCoord     = lerp(input.InstUVRect.xy, input.InstUVRect.zw, input.TexCoord);
    output.TexIndex     = input.TexIndex;
    output.TilingFactor = input.TilingFactor;
    output.EntityID     = input.EntityID;
    return output;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLInstanced2DPixelShader()
{
    return GetHLSLBatch2DPixelShader();
}

TEString DirectX11ShaderLibrary::GetHLSLInstancedCircle2DVertexShader()
{
    return R"(
cbuffer PerFrame : register(b0)
{
    float4x4 u_ViewProjection;
};

struct VS_INPUT
{
    float3 Position  : POSITION0;
    float2 TexCoord  : TEXCOORD0;
    float3 InstPos   : POSITION1;
    float  Radius    : TEXCOORD1;
    float4 InstColor : COLOR0;
    int    EntityID  : TEXCOORD2;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
    float4 Color    : COLOR0;
    nointerpolation int EntityID : TEXCOORD1;
};

PS_INPUT VSMain(VS_INPUT input)
{
    float3 worldPos = float3(input.Position.xy * (input.Radius * 2.0f) + input.InstPos.xy,
                             input.InstPos.z + input.Position.z);
    PS_INPUT output;
    output.Position = mul(u_ViewProjection, float4(worldPos, 1.0f));
    output.LocalPos = input.Position.xy * 2.0f;
    output.Color    = input.InstColor;
    output.EntityID = input.EntityID;
    return output;
}
)";
}

TEString DirectX11ShaderLibrary::GetHLSLInstancedCircle2DPixelShader()
{
    return R"(
struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
    float4 Color    : COLOR0;
    nointerpolation int EntityID : TEXCOORD1;
};

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    float dist = length(input.LocalPos);
    if (dist > 1.0f)
        discard;
    float aa = fwidth(dist);
    float alpha = 1.0f - smoothstep(1.0f - aa, 1.0f, dist);
    float4 outCol = input.Color;
    outCol.a *= alpha;
    if (outCol.a <= 0.001f)
        discard;
    return outCol;
}
)";
}

#endif // TE_SUPPORT_DIRECTX11 && TE_PLATFORM_WINDOWS
