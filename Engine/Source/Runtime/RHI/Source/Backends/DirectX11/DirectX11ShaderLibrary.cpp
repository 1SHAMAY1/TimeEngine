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

TERef<DirectX11Shader> DirectX11ShaderLibrary::CreateDirectX11Material2DUberShader()
{
    return CreateRef<DirectX11Shader>(GetHLSLLight2DVertexShader(), GetHLSLMaterial2DUberPixelShader());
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

TEString DirectX11ShaderLibrary::GetHLSLMaterial2DUberPixelShader()
{
    return R"(
cbuffer MaterialUberParams : register(b0)
{
    float4x4 _vs_Transform;
    float4x4 _vs_ViewProj;
    float4   u_Color;
    float4   u_EdgeColor;
    float    u_Time;
    float    u_Roughness;
    float    u_Metallic;
    float    u_EmissiveStrength;
    float    u_DissolveAmount;
    float    u_EdgeWidth;
    float    u_WaveSpeed;
    float    u_LightAngle;
    float    u_LightIntensity;
    int      u_ShapeType;
    int      u_HasAlbedo;
    int      u_ProceduralMode;
};

Texture2D    u_AlbedoMap : register(t0);
SamplerState g_Sampler   : register(s0);

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 LocalPos : TEXCOORD0;
};

float hash21(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

float noise2D(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float a = hash21(i);
    float b = hash21(i + float2(1.0f, 0.0f));
    float c = hash21(i + float2(0.0f, 1.0f));
    float d = hash21(i + float2(1.0f, 1.0f));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float4 PSMain(PS_INPUT input) : SV_TARGET
{
    if (u_ShapeType == 1 && length(input.LocalPos) > 0.96f)
        discard;
    if (u_ShapeType == 2)
    {
        float2 q = abs(input.LocalPos) - float2(0.76f, 0.76f);
        if (length(max(q, 0.0f)) > 0.20f)
            discard;
    }

    float2 uv = input.LocalPos * 0.5f + 0.5f;
    uv.y = 1.0f - uv.y;
    if (u_ProceduralMode == 2)
        uv = floor(uv * 32.0f) / 32.0f;

    if (u_WaveSpeed > 0.001f)
    {
        uv.x += sin(uv.y * 12.0f + u_Time * u_WaveSpeed * 2.5f) * 0.018f;
        uv.y += cos(uv.x * 10.0f + u_Time * u_WaveSpeed * 2.0f) * 0.014f;
    }

    float4 baseTex = (u_HasAlbedo != 0) ? u_AlbedoMap.Sample(g_Sampler, uv) : float4(1.0f, 1.0f, 1.0f, 1.0f);
    float3 col = baseTex.rgb * u_Color.rgb;
    float alpha = baseTex.a * u_Color.a;

    if (u_ProceduralMode == 1)
    {
        float n1 = noise2D(uv * 6.0f + float2(u_Time * 0.6f, -u_Time * 0.4f));
        float n2 = noise2D(uv * 12.0f - float2(u_Time * 0.9f, u_Time * 0.5f));
        float pattern = saturate(n1 * 0.65f + n2 * 0.35f);
        col = lerp(col * 0.45f, col * 1.45f + u_EdgeColor.rgb * 0.35f, pattern);
    }

    float2 lightDir2D = normalize(float2(cos(u_LightAngle), sin(u_LightAngle)));
    float3 N = normalize(float3(input.LocalPos.x * 0.65f, input.LocalPos.y * 0.65f, 1.0f));
    float3 L = normalize(float3(lightDir2D * 0.85f, 0.75f));
    float3 V = float3(0.0f, 0.0f, 1.0f);
    float3 H = normalize(L + V);
    float ndotl = max(dot(N, L), 0.18f);
    float shininess = lerp(48.0f, 6.0f, saturate(u_Roughness));
    float spec = pow(max(dot(N, H), 0.0f), shininess) * lerp(0.25f, 1.15f, saturate(u_Metallic));
    float3 lit = col * (0.35f + 0.65f * ndotl * u_LightIntensity) + lerp(float3(1.0f, 1.0f, 1.0f), col, u_Metallic) * spec * u_LightIntensity;

    lit += col * max(u_EmissiveStrength - 1.0f, 0.0f) * 0.55f;

    if (u_DissolveAmount > 0.001f)
    {
        float dNoise = noise2D(uv * 7.5f + float2(u_Time * 0.15f, 0.0f));
        float cutoff = saturate(u_DissolveAmount + sin(u_Time * 1.2f) * 0.08f);
        if (dNoise < cutoff)
            discard;
        float edge = 1.0f - smoothstep(cutoff, cutoff + max(u_EdgeWidth, 0.02f), dNoise);
        lit = lerp(lit, u_EdgeColor.rgb * 2.2f, edge);
    }

    return float4(lit, alpha);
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
