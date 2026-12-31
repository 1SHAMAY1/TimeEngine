#include "PreRequisites.h"
#include "Renderer/OpenGLES/OpenGLESShaderLibrary.hpp"
#include "Renderer/OpenGLES/OpenGLESProcs.hpp"
#include "Log.h"

// ---------------------------------------------------------------------------
// Shader Creation
// ---------------------------------------------------------------------------

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESBasicShader()
{
    // Minimal GLSL ES 3.0 vertex + fragment shaders
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec3 a_Position;
uniform mat4 u_ViewProjection;
uniform mat4 u_Transform;
void main() {
    gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
out vec4 o_Color;
uniform vec4 u_Color;
void main() {
    o_Color = u_Color;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESTextureShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_TexCoord;
out vec2 v_TexCoord;
uniform mat4 u_ViewProjection;
uniform mat4 u_Transform;
void main() {
    v_TexCoord  = a_TexCoord;
    gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec2 v_TexCoord;
out vec4 o_Color;
uniform sampler2D u_Texture;
uniform vec4      u_Color;
void main() {
    o_Color = texture(u_Texture, v_TexCoord) * u_Color;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESColorShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
out vec4 v_Color;
uniform mat4 u_ViewProjection;
void main() {
    v_Color     = a_Color;
    gl_Position = u_ViewProjection * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec4 v_Color;
out vec4 o_Color;
void main() {
    o_Color = v_Color;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESStandardShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_TexCoord;
out vec3 v_Normal;
out vec3 v_FragPos;
out vec2 v_TexCoord;
uniform mat4 u_Model;
uniform mat4 u_ViewProjection;
void main() {
    vec4 worldPos = u_Model * vec4(a_Position, 1.0);
    v_FragPos     = vec3(worldPos);
    v_Normal      = mat3(transpose(inverse(u_Model))) * a_Normal;
    v_TexCoord    = a_TexCoord;
    gl_Position   = u_ViewProjection * worldPos;
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec3 v_Normal;
in  vec3 v_FragPos;
in  vec2 v_TexCoord;
out vec4 o_Color;
uniform sampler2D u_Texture;
uniform vec3  u_LightPos;
uniform vec3  u_LightColor;
uniform float u_AmbientStrength;
void main() {
    // Ambient
    vec3 ambient = u_AmbientStrength * u_LightColor;
    // Diffuse
    vec3 norm     = normalize(v_Normal);
    vec3 lightDir = normalize(u_LightPos - v_FragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 diffuse  = diff * u_LightColor;
    vec4 texColor = texture(u_Texture, v_TexCoord);
    o_Color = vec4((ambient + diffuse) * texColor.rgb, texColor.a);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESLightingShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
out vec3 v_Normal;
out vec3 v_FragPos;
uniform mat4 u_Model;
uniform mat4 u_ViewProjection;
void main() {
    vec4 worldPos = u_Model * vec4(a_Position, 1.0);
    v_FragPos     = vec3(worldPos);
    v_Normal      = mat3(transpose(inverse(u_Model))) * a_Normal;
    gl_Position   = u_ViewProjection * worldPos;
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec3 v_Normal;
in  vec3 v_FragPos;
out vec4 o_Color;
uniform vec3  u_LightPos;
uniform vec3  u_LightColor;
uniform vec3  u_ObjectColor;
uniform float u_AmbientStrength;
uniform float u_SpecularStrength;
uniform float u_Shininess;
uniform vec3  u_ViewPos;
void main() {
    vec3 ambient  = u_AmbientStrength * u_LightColor;
    vec3 norm     = normalize(v_Normal);
    vec3 lightDir = normalize(u_LightPos - v_FragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 diffuse  = diff * u_LightColor;
    vec3 viewDir  = normalize(u_ViewPos - v_FragPos);
    vec3 reflectD = reflect(-lightDir, norm);
    float spec    = pow(max(dot(viewDir, reflectD), 0.0), u_Shininess);
    vec3 specular = u_SpecularStrength * spec * u_LightColor;
    o_Color = vec4((ambient + diffuse + specular) * u_ObjectColor, 1.0);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESParticleShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in float a_Size;
out vec4 v_Color;
uniform mat4 u_ViewProjection;
void main() {
    v_Color     = a_Color;
    gl_Position = u_ViewProjection * vec4(a_Position, 1.0);
    gl_PointSize = a_Size;
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec4 v_Color;
out vec4 o_Color;
void main() {
    // Circular point sprite
    vec2  coord = gl_PointCoord - 0.5;
    if (dot(coord, coord) > 0.25)
        discard;
    o_Color = v_Color;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESPostProcessShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec2 a_TexCoord;
out vec2 v_TexCoord;
void main() {
    v_TexCoord  = a_TexCoord;
    gl_Position = vec4(a_Position, 0.0, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec2 v_TexCoord;
out vec4 o_Color;
uniform sampler2D u_ScreenTexture;
uniform float     u_Gamma;
void main() {
    vec4 color = texture(u_ScreenTexture, v_TexCoord);
    // Simple gamma correction pass
    o_Color = vec4(pow(color.rgb, vec3(1.0 / u_Gamma)), color.a);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESUIShader()
{
    const TEString vert = R"(#version 300 es
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec2 a_TexCoord;
layout(location = 2) in vec4 a_Color;
out vec2 v_TexCoord;
out vec4 v_Color;
uniform mat4 u_Projection;
void main() {
    v_TexCoord  = a_TexCoord;
    v_Color     = a_Color;
    gl_Position = u_Projection * vec4(a_Position, 0.0, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec2 v_TexCoord;
in  vec4 v_Color;
out vec4 o_Color;
uniform sampler2D u_Texture;
void main() {
    o_Color = v_Color * texture(u_Texture, v_TexCoord);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESLight2DShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_Position;

uniform mat4 u_Transform;
uniform mat4 u_ViewProjection;

out vec2 v_LocalPos;

void main() {
    v_LocalPos = a_Position.xy * 2.0;
    gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision highp float;
precision highp int;
in vec2 v_LocalPos;

uniform vec4 u_Color;
uniform float u_Intensity;
uniform int u_LightType;

uniform vec2 u_Direction;
uniform float u_InnerAngle;
uniform float u_OuterAngle;
uniform float u_LineLength;
uniform float u_Radius;
uniform float u_FalloffExponent;

out vec4 FragColor;

void main() {
    float falloff = 0.0;

    if (u_LightType == 0 || u_LightType == 1) {
        float dist = length(v_LocalPos);
        if (dist > 1.0) discard;

        float baseFalloff = pow(max(1.0 - dist, 0.0), max(u_FalloffExponent, 0.001));
        float core = exp(-dist * 10.0) * 2.0;
        falloff = (baseFalloff + core) * u_Intensity;

        if (u_LightType == 1) {
            float radInner = radians(u_InnerAngle);
            float radOuter = radians(u_OuterAngle);
            float cosTheta = dot(normalize(v_LocalPos), normalize(u_Direction));
            float cosInner = cos(radInner);
            float cosOuter = cos(radOuter);
            float spotEffect = smoothstep(cosOuter, cosInner, cosTheta);
            falloff *= spotEffect;
        }
    } else if (u_LightType == 2) {
        float halfLen = (u_LineLength * 0.5);
        float r = max(u_Radius, 0.0001);

        float quadX = u_LineLength + r * 2.0;
        float quadY = r * 2.0;
        vec2 p = v_LocalPos * vec2(quadX * 0.5, quadY * 0.5);

        float d = length(p - vec2(clamp(p.x, -halfLen, halfLen), 0.0));
        float dist = d / r;
        if (dist > 1.0) discard;

        float baseFalloff = pow(max(1.0 - dist, 0.0), max(u_FalloffExponent, 0.001));
        float core = exp(-dist * 12.0) * 1.5;
        falloff = (baseFalloff + core) * u_Intensity;
    }

    FragColor = vec4(u_Color.rgb * falloff, falloff);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESAmbientGradientShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_Position;

uniform mat4 u_Transform;
uniform mat4 u_ViewProjection;

out vec2 v_LocalPos;

void main() {
    v_LocalPos = a_Position.xy * 2.0;
    gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision highp float;
in vec2 v_LocalPos;

uniform vec4 u_SkyColor;
uniform vec4 u_HorizonColor;
uniform vec4 u_GroundColor;
uniform float u_Intensity;
uniform float u_HorizonHeight;
uniform float u_HorizonSpread;

out vec4 FragColor;

void main() {
    float y = v_LocalPos.y * 0.5 + 0.5;
    float spread = max(u_HorizonSpread, 0.0001);

    vec3 color;
    if (y > u_HorizonHeight) {
        float t = clamp((y - u_HorizonHeight) / spread, 0.0, 1.0);
        color = mix(u_HorizonColor.rgb, u_SkyColor.rgb, t);
    } else {
        float t = clamp((u_HorizonHeight - y) / spread, 0.0, 1.0);
        color = mix(u_HorizonColor.rgb, u_GroundColor.rgb, t);
    }

    FragColor = vec4(color * u_Intensity, 1.0);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESLightBlendShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_Position;

uniform mat4 u_Transform;
uniform mat4 u_ViewProjection;

out vec2 v_TexCoord;

void main() {
    v_TexCoord = a_Position.xy + 0.5;
    gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision highp float;
in vec2 v_TexCoord;
uniform sampler2D u_Texture;

out vec4 FragColor;

void main() {
    FragColor = texture(u_Texture, v_TexCoord);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESMaterial2DUberShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_Position;
uniform mat4 u_Transform;
uniform mat4 u_ViewProjection;
out vec2 v_LocalPos;
void main()
{
    v_LocalPos = a_Position.xy * 2.0;
    gl_Position = u_ViewProjection * u_Transform * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision highp float;
precision highp int;
in vec2 v_LocalPos;
out vec4 FragColor;

uniform sampler2D u_AlbedoMap;
uniform vec4  u_Color;
uniform vec4  u_EdgeColor;
uniform float u_Time;
uniform float u_Roughness;
uniform float u_Metallic;
uniform float u_EmissiveStrength;
uniform float u_DissolveAmount;
uniform float u_EdgeWidth;
uniform float u_WaveSpeed;
uniform float u_LightAngle;
uniform float u_LightIntensity;
uniform int   u_ShapeType;
uniform int   u_HasAlbedo;
uniform int   u_ProceduralMode;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2D(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

void main()
{
    if (u_ShapeType == 1 && length(v_LocalPos) > 0.96)
        discard;
    if (u_ShapeType == 2)
    {
        vec2 q = abs(v_LocalPos) - vec2(0.76);
        if (length(max(q, 0.0)) > 0.20)
            discard;
    }

    vec2 uv = v_LocalPos * 0.5 + 0.5;
    if (u_ProceduralMode == 2)
        uv = floor(uv * 32.0) / 32.0;

    if (u_WaveSpeed > 0.001)
    {
        uv.x += sin(uv.y * 12.0 + u_Time * u_WaveSpeed * 2.5) * 0.018;
        uv.y += cos(uv.x * 10.0 + u_Time * u_WaveSpeed * 2.0) * 0.014;
    }

    vec4 baseTex = (u_HasAlbedo != 0) ? texture(u_AlbedoMap, uv) : vec4(1.0);
    vec3 col = baseTex.rgb * u_Color.rgb;
    float alpha = baseTex.a * u_Color.a;

    if (u_ProceduralMode == 1)
    {
        float n1 = noise2D(uv * 6.0 + vec2(u_Time * 0.6, -u_Time * 0.4));
        float n2 = noise2D(uv * 12.0 - vec2(u_Time * 0.9, u_Time * 0.5));
        float pattern = clamp(n1 * 0.65 + n2 * 0.35, 0.0, 1.0);
        col = mix(col * 0.45, col * 1.45 + u_EdgeColor.rgb * 0.35, pattern);
    }

    vec2 lightDir2D = normalize(vec2(cos(u_LightAngle), sin(u_LightAngle)));
    vec3 N = normalize(vec3(v_LocalPos.x * 0.65, v_LocalPos.y * 0.65, 1.0));
    vec3 L = normalize(vec3(lightDir2D * 0.85, 0.75));
    vec3 V = vec3(0.0, 0.0, 1.0);
    vec3 H = normalize(L + V);
    float ndotl = max(dot(N, L), 0.18);
    float shininess = mix(48.0, 6.0, clamp(u_Roughness, 0.0, 1.0));
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.25, 1.15, clamp(u_Metallic, 0.0, 1.0));
    vec3 lit = col * (0.35 + 0.65 * ndotl * u_LightIntensity) + mix(vec3(1.0), col, u_Metallic) * spec * u_LightIntensity;

    lit += col * max(u_EmissiveStrength - 1.0, 0.0) * 0.55;

    if (u_DissolveAmount > 0.001)
    {
        float dNoise = noise2D(uv * 7.5 + vec2(u_Time * 0.15, 0.0));
        float cutoff = clamp(u_DissolveAmount + sin(u_Time * 1.2) * 0.08, 0.0, 0.98);
        if (dNoise < cutoff)
            discard;
        float edge = 1.0 - smoothstep(cutoff, cutoff + max(u_EdgeWidth, 0.02), dNoise);
        lit = mix(lit, u_EdgeColor.rgb * 2.2, edge);
    }

    FragColor = vec4(lit, alpha);
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESBatch2DShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_TexCoord;
layout(location = 3) in float a_TexIndex;
layout(location = 4) in float a_TilingFactor;
layout(location = 5) in int a_EntityID;

uniform mat4 u_ViewProjection;

out vec4 v_Color;
out vec2 v_TexCoord;
out float v_TexIndex;
out float v_TilingFactor;
flat out int v_EntityID;

void main() {
    v_Color = a_Color;
    v_TexCoord = a_TexCoord;
    v_TexIndex = a_TexIndex;
    v_TilingFactor = a_TilingFactor;
    v_EntityID = a_EntityID;
    gl_Position = u_ViewProjection * vec4(a_Position, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
precision mediump int;
in vec4 v_Color;
in vec2 v_TexCoord;
in float v_TexIndex;
in float v_TilingFactor;
flat in int v_EntityID;

uniform sampler2D u_Textures[16];

out vec4 FragColor;

void main() {
    vec4 texColor = v_Color;
    int index = int(v_TexIndex + 0.5);
    switch (index) {
        case 0: texColor *= texture(u_Textures[0], v_TexCoord * v_TilingFactor); break;
        case 1: texColor *= texture(u_Textures[1], v_TexCoord * v_TilingFactor); break;
        case 2: texColor *= texture(u_Textures[2], v_TexCoord * v_TilingFactor); break;
        case 3: texColor *= texture(u_Textures[3], v_TexCoord * v_TilingFactor); break;
        case 4: texColor *= texture(u_Textures[4], v_TexCoord * v_TilingFactor); break;
        case 5: texColor *= texture(u_Textures[5], v_TexCoord * v_TilingFactor); break;
        case 6: texColor *= texture(u_Textures[6], v_TexCoord * v_TilingFactor); break;
        case 7: texColor *= texture(u_Textures[7], v_TexCoord * v_TilingFactor); break;
        case 8: texColor *= texture(u_Textures[8], v_TexCoord * v_TilingFactor); break;
        case 9: texColor *= texture(u_Textures[9], v_TexCoord * v_TilingFactor); break;
        case 10: texColor *= texture(u_Textures[10], v_TexCoord * v_TilingFactor); break;
        case 11: texColor *= texture(u_Textures[11], v_TexCoord * v_TilingFactor); break;
        case 12: texColor *= texture(u_Textures[12], v_TexCoord * v_TilingFactor); break;
        case 13: texColor *= texture(u_Textures[13], v_TexCoord * v_TilingFactor); break;
        case 14: texColor *= texture(u_Textures[14], v_TexCoord * v_TilingFactor); break;
        case 15: texColor *= texture(u_Textures[15], v_TexCoord * v_TilingFactor); break;
        default: break;
    }
    if (texColor.a < 0.001)
        discard;
    FragColor = texColor;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESInstanced2DShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_TexCoord;

layout(location = 2) in vec3 i_Position;
layout(location = 3) in float i_Rotation;
layout(location = 4) in vec2 i_Scale;
layout(location = 5) in vec4 i_Color;
layout(location = 6) in vec4 i_UVRect;
layout(location = 7) in float i_TexIndex;
layout(location = 8) in float i_TilingFactor;
layout(location = 9) in int i_EntityID;

uniform mat4 u_ViewProjection;

out vec4 v_Color;
out vec2 v_TexCoord;
out float v_TexIndex;
out float v_TilingFactor;
flat out int v_EntityID;

void main() {
    vec2 scaled = a_Position.xy * i_Scale;
    float c = cos(i_Rotation);
    float s = sin(i_Rotation);
    vec2 rotated = vec2(scaled.x * c - scaled.y * s, scaled.x * s + scaled.y * c);
    vec3 worldPos = vec3(rotated + i_Position.xy, i_Position.z + a_Position.z);

    v_Color = i_Color;
    v_TexCoord = mix(i_UVRect.xy, i_UVRect.zw, a_TexCoord);
    v_TexIndex = i_TexIndex;
    v_TilingFactor = i_TilingFactor;
    v_EntityID = i_EntityID;
    gl_Position = u_ViewProjection * vec4(worldPos, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
precision mediump int;
in vec4 v_Color;
in vec2 v_TexCoord;
in float v_TexIndex;
in float v_TilingFactor;
flat in int v_EntityID;

uniform sampler2D u_Textures[16];

out vec4 FragColor;

void main() {
    vec4 texColor = v_Color;
    int index = int(v_TexIndex + 0.5);
    switch (index) {
        case 0: texColor *= texture(u_Textures[0], v_TexCoord * v_TilingFactor); break;
        case 1: texColor *= texture(u_Textures[1], v_TexCoord * v_TilingFactor); break;
        case 2: texColor *= texture(u_Textures[2], v_TexCoord * v_TilingFactor); break;
        case 3: texColor *= texture(u_Textures[3], v_TexCoord * v_TilingFactor); break;
        case 4: texColor *= texture(u_Textures[4], v_TexCoord * v_TilingFactor); break;
        case 5: texColor *= texture(u_Textures[5], v_TexCoord * v_TilingFactor); break;
        case 6: texColor *= texture(u_Textures[6], v_TexCoord * v_TilingFactor); break;
        case 7: texColor *= texture(u_Textures[7], v_TexCoord * v_TilingFactor); break;
        case 8: texColor *= texture(u_Textures[8], v_TexCoord * v_TilingFactor); break;
        case 9: texColor *= texture(u_Textures[9], v_TexCoord * v_TilingFactor); break;
        case 10: texColor *= texture(u_Textures[10], v_TexCoord * v_TilingFactor); break;
        case 11: texColor *= texture(u_Textures[11], v_TexCoord * v_TilingFactor); break;
        case 12: texColor *= texture(u_Textures[12], v_TexCoord * v_TilingFactor); break;
        case 13: texColor *= texture(u_Textures[13], v_TexCoord * v_TilingFactor); break;
        case 14: texColor *= texture(u_Textures[14], v_TexCoord * v_TilingFactor); break;
        case 15: texColor *= texture(u_Textures[15], v_TexCoord * v_TilingFactor); break;
        default: break;
    }
    if (texColor.a < 0.001)
        discard;
    FragColor = texColor;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

TERef<OpenGLESShader> OpenGLESShaderLibrary::CreateOpenGLESInstancedCircle2DShader()
{
    const TEString vert = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_TexCoord;

layout(location = 2) in vec3 i_Position;
layout(location = 3) in float i_Radius;
layout(location = 4) in vec4 i_Color;
layout(location = 5) in int i_EntityID;

uniform mat4 u_ViewProjection;

out vec2 v_LocalPos;
out vec4 v_Color;
flat out int v_EntityID;

void main() {
    vec3 worldPos = vec3(a_Position.xy * (i_Radius * 2.0) + i_Position.xy, i_Position.z + a_Position.z);
    v_LocalPos = a_Position.xy * 2.0;
    v_Color = i_Color;
    v_EntityID = i_EntityID;
    gl_Position = u_ViewProjection * vec4(worldPos, 1.0);
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
precision mediump int;
in vec2 v_LocalPos;
in vec4 v_Color;
flat in int v_EntityID;

out vec4 FragColor;

void main() {
    float dist = length(v_LocalPos);
    if (dist > 1.0)
        discard;
    float aa = fwidth(dist);
    float alpha = 1.0 - smoothstep(1.0 - aa, 1.0, dist);
    vec4 outCol = v_Color;
    outCol.a *= alpha;
    if (outCol.a < 0.001)
        discard;
    FragColor = outCol;
})";

    return CreateRef<OpenGLESShader>(vert, frag);
}

// ---------------------------------------------------------------------------
// Uniform Setters
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::SetUniform1i(OpenGLESShader *shader, const TEString &name, int value)
{
    shader->Bind();
    shader->SetUniform1i(name, value);
}
void OpenGLESShaderLibrary::SetUniform1f(OpenGLESShader *shader, const TEString &name, float value)
{
    shader->Bind();
    shader->SetUniform1f(name, value);
}
void OpenGLESShaderLibrary::SetUniform2f(OpenGLESShader *shader, const TEString &name, const TEVector2 &value)
{
    shader->Bind();
    shader->SetUniform2f(name, value);
}
void OpenGLESShaderLibrary::SetUniform3f(OpenGLESShader *shader, const TEString &name, const TEVector &value)
{
    shader->Bind();
    shader->SetUniform3f(name, value);
}
void OpenGLESShaderLibrary::SetUniform4f(OpenGLESShader *shader, const TEString &name, const TEVector4 &value)
{
    shader->Bind();
    shader->SetUniform4f(name, value);
}
void OpenGLESShaderLibrary::SetUniformMat4(OpenGLESShader *shader, const TEString &name, const TEMatrix4 &value)
{
    shader->Bind();
    shader->SetUniformMat4(name, value);
}
void OpenGLESShaderLibrary::SetUniformMat4Array(OpenGLESShader *shader, const TEString &name,
                                                const TEArray<TEMatrix4> &values)
{
    shader->Bind();
    if (!values.IsEmpty())
    {
        glUniformMatrix4fv(shader->GetUniformLocation(name), static_cast<GLsizei>(values.Num()), GL_FALSE,
                           &values[0].m[0][0]);
    }
}

// ---------------------------------------------------------------------------
// State Management
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::EnableBlending()
{
    if (GetOpenGLESCoreProcs().Enable)
        GetOpenGLESCoreProcs().Enable(GL_BLEND);
}
void OpenGLESShaderLibrary::DisableBlending()
{
    if (GetOpenGLESCoreProcs().Disable)
        GetOpenGLESCoreProcs().Disable(GL_BLEND);
}
void OpenGLESShaderLibrary::SetBlendFunc(GLenum src, GLenum dst)
{
    if (GetOpenGLESCoreProcs().BlendFunc)
        GetOpenGLESCoreProcs().BlendFunc(src, dst);
}
void OpenGLESShaderLibrary::EnableDepthTest()
{
    if (GetOpenGLESCoreProcs().Enable)
        GetOpenGLESCoreProcs().Enable(GL_DEPTH_TEST);
}
void OpenGLESShaderLibrary::DisableDepthTest()
{
    if (GetOpenGLESCoreProcs().Disable)
        GetOpenGLESCoreProcs().Disable(GL_DEPTH_TEST);
}
void OpenGLESShaderLibrary::SetDepthFunc(GLenum func)
{
    if (GetOpenGLESCoreProcs().DepthFunc)
        GetOpenGLESCoreProcs().DepthFunc(func);
}
void OpenGLESShaderLibrary::EnableStencilTest()
{
    if (GetOpenGLESCoreProcs().Enable)
        GetOpenGLESCoreProcs().Enable(GL_STENCIL_TEST);
}
void OpenGLESShaderLibrary::DisableStencilTest()
{
    if (GetOpenGLESCoreProcs().Disable)
        GetOpenGLESCoreProcs().Disable(GL_STENCIL_TEST);
}
void OpenGLESShaderLibrary::SetStencilFunc(GLenum func, int ref, unsigned int mask)
{
    if (GetOpenGLESCoreProcs().StencilFunc)
        GetOpenGLESCoreProcs().StencilFunc(func, ref, mask);
}
void OpenGLESShaderLibrary::SetStencilOp(GLenum sfail, GLenum dpfail, GLenum dppass)
{
    if (GetOpenGLESCoreProcs().StencilOp)
        GetOpenGLESCoreProcs().StencilOp(sfail, dpfail, dppass);
}
void OpenGLESShaderLibrary::EnableCullFace()
{
    if (GetOpenGLESCoreProcs().Enable)
        GetOpenGLESCoreProcs().Enable(GL_CULL_FACE);
}
void OpenGLESShaderLibrary::DisableCullFace()
{
    if (GetOpenGLESCoreProcs().Disable)
        GetOpenGLESCoreProcs().Disable(GL_CULL_FACE);
}
void OpenGLESShaderLibrary::SetCullFace(GLenum face)
{
    if (GetOpenGLESCoreProcs().CullFace)
        GetOpenGLESCoreProcs().CullFace(face);
}
void OpenGLESShaderLibrary::SetFrontFace(GLenum mode)
{
    if (GetOpenGLESCoreProcs().FrontFace)
        GetOpenGLESCoreProcs().FrontFace(mode);
}

// ---------------------------------------------------------------------------
// Texture Helpers
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::BindTexture2D(unsigned int textureID, int slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    if (GetOpenGLESCoreProcs().BindTexture)
        GetOpenGLESCoreProcs().BindTexture(GL_TEXTURE_2D, textureID);
}
void OpenGLESShaderLibrary::BindTextureCube(unsigned int textureID, int slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    if (GetOpenGLESCoreProcs().BindTexture)
        GetOpenGLESCoreProcs().BindTexture(GL_TEXTURE_CUBE_MAP, textureID);
}
void OpenGLESShaderLibrary::SetTextureFiltering(unsigned int textureID, GLenum minFilter, GLenum magFilter)
{
    const auto &gles = GetOpenGLESCoreProcs();
    if (gles.BindTexture)
        gles.BindTexture(GL_TEXTURE_2D, textureID);
    if (gles.TexParameteri)
    {
        gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
        gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
    }
}
void OpenGLESShaderLibrary::SetTextureWrapping(unsigned int textureID, GLenum wrapS, GLenum wrapT)
{
    const auto &gles = GetOpenGLESCoreProcs();
    if (gles.BindTexture)
        gles.BindTexture(GL_TEXTURE_2D, textureID);
    if (gles.TexParameteri)
    {
        gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
        gles.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
    }
}
void OpenGLESShaderLibrary::GenerateMipmaps(unsigned int textureID)
{
    if (GetOpenGLESCoreProcs().BindTexture)
        GetOpenGLESCoreProcs().BindTexture(GL_TEXTURE_2D, textureID);
    glGenerateMipmap(GL_TEXTURE_2D);
}

// ---------------------------------------------------------------------------
// Framebuffer Helpers
// ---------------------------------------------------------------------------

unsigned int OpenGLESShaderLibrary::CreateFramebuffer()
{
    unsigned int fbo;
    glGenFramebuffers(1, &fbo);
    return fbo;
}
void OpenGLESShaderLibrary::BindFramebuffer(unsigned int fbo) { glBindFramebuffer(GL_FRAMEBUFFER, fbo); }
void OpenGLESShaderLibrary::AttachTexture2D(unsigned int fbo, unsigned int textureID, GLenum attachment)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, textureID, 0);
}
void OpenGLESShaderLibrary::AttachRenderbuffer(unsigned int fbo, unsigned int rbo, GLenum attachment)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, rbo);
}
bool OpenGLESShaderLibrary::CheckFramebufferStatus(unsigned int fbo)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}
void OpenGLESShaderLibrary::DeleteFramebuffer(unsigned int fbo) { glDeleteFramebuffers(1, &fbo); }

// ---------------------------------------------------------------------------
// Uniform Buffer Objects (ES 3.0+)
// ---------------------------------------------------------------------------

unsigned int OpenGLESShaderLibrary::CreateUniformBuffer(const void *data, size_t size)
{
    unsigned int ubo;
    glGenBuffers(1, &ubo);
    glBindBuffer(GL_UNIFORM_BUFFER, ubo);
    glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(size), data, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
    return ubo;
}
void OpenGLESShaderLibrary::BindUniformBuffer(unsigned int ubo, unsigned int bindingPoint)
{
    glBindBufferBase(GL_UNIFORM_BUFFER, bindingPoint, ubo);
}
void OpenGLESShaderLibrary::UpdateUniformBuffer(unsigned int ubo, const void *data, size_t offset, size_t size)
{
    glBindBuffer(GL_UNIFORM_BUFFER, ubo);
    glBufferSubData(GL_UNIFORM_BUFFER, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(size), data);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}
void OpenGLESShaderLibrary::BindUniformBlock(OpenGLESShader *shader, const TEString &blockName,
                                             unsigned int bindingPoint)
{
    unsigned int blockIndex = glGetUniformBlockIndex(shader->GetRendererID(), blockName.c_str());
    if (blockIndex != GL_INVALID_INDEX)
        glUniformBlockBinding(shader->GetRendererID(), blockIndex, bindingPoint);
}

// ---------------------------------------------------------------------------
// Vertex Attribute Helpers
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::SetVertexAttribPointer(unsigned int index, int size, GLenum type, bool normalized,
                                                   int stride, const void *pointer)
{
    glVertexAttribPointer(index, size, type, normalized ? GL_TRUE : GL_FALSE, stride, pointer);
}
void OpenGLESShaderLibrary::EnableVertexAttribArray(unsigned int index) { glEnableVertexAttribArray(index); }
void OpenGLESShaderLibrary::DisableVertexAttribArray(unsigned int index) { glDisableVertexAttribArray(index); }
void OpenGLESShaderLibrary::VertexAttribDivisor(unsigned int index, unsigned int divisor)
{
    glVertexAttribDivisor(index, divisor);
}

// ---------------------------------------------------------------------------
// Debug (KHR_debug extension on ES 3.2 / KHR_debug on ES 3.1-)
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::EnableDebugOutput()
{
    // Requires GL_KHR_debug or ES 3.2
    TE_CORE_INFO("[OpenGL ES] Debug output enable (requires KHR_debug extension)");
}
void OpenGLESShaderLibrary::SetDebugCallback()
{
    // glDebugMessageCallback(DebugCallback, nullptr);
    TE_CORE_INFO("[OpenGL ES] Debug callback set (requires KHR_debug extension)");
}
void OpenGLESShaderLibrary::PushDebugGroup(const TEString &message)
{
    // glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0,
    //                  static_cast<GLsizei>(message.size()), message.c_str());
    (void)message;
}
void OpenGLESShaderLibrary::PopDebugGroup()
{
    // glPopDebugGroup();
}
void OpenGLESShaderLibrary::ObjectLabel(GLenum identifier, unsigned int name, const TEString &label)
{
    // glObjectLabel(identifier, name, static_cast<GLsizei>(label.size()), label.c_str());
    (void)identifier;
    (void)name;
    (void)label;
}
void GL_APIENTRY OpenGLESShaderLibrary::DebugCallback(GLenum source, GLenum type, unsigned int id, GLenum severity,
                                                      GLsizei /*length*/, const TEString &message,
                                                      const void * /*userParam*/)
{
    TE_CORE_ERROR("[OpenGL ES Debug] source=0x{0} type=0x{1} id={2} severity=0x{3}\n  Message: {4}",
                  TEString::ToHex(static_cast<uint32_t>(source)), TEString::ToHex(static_cast<uint32_t>(type)),
                  TEString::FromUInt64(id), TEString::ToHex(static_cast<uint32_t>(severity)), message);
}

// ---------------------------------------------------------------------------
// Query Objects
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::BeginQuery(GLenum target, unsigned int id) { glBeginQuery(target, id); }
void OpenGLESShaderLibrary::EndQuery(GLenum target) { glEndQuery(target); }
int OpenGLESShaderLibrary::GetQueryObjecti(unsigned int id, GLenum pname)
{
    GLuint result = 0;
    glGetQueryObjectuiv(id, pname, &result);
    return static_cast<int>(result);
}
void OpenGLESShaderLibrary::GetQueryObjectiv(unsigned int id, GLenum pname, int *params)
{
    if (params)
    {
        GLuint result = 0;
        glGetQueryObjectuiv(id, pname, &result);
        *params = static_cast<int>(result);
    }
}
void OpenGLESShaderLibrary::GetQueryObjectuiv(unsigned int id, GLenum pname, unsigned int *params)
{
    glGetQueryObjectuiv(id, pname, params);
}

// ---------------------------------------------------------------------------
// Sync / Fence (ES 3.0+)
// ---------------------------------------------------------------------------

GLsync OpenGLESShaderLibrary::FenceSync(GLenum condition, GLbitfield flags) { return glFenceSync(condition, flags); }
GLenum OpenGLESShaderLibrary::ClientWaitSync(GLsync sync, GLbitfield flags, GLuint64 timeout)
{
    return glClientWaitSync(sync, flags, timeout);
}
void OpenGLESShaderLibrary::DeleteSync(GLsync sync) { glDeleteSync(sync); }
