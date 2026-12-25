#include "PreRequisites.h"
#include "Renderer/OpenGLES/OpenGLESShaderLibrary.hpp"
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
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_TexCoord;
out vec2 v_TexCoord;
out vec2 v_WorldPos;
uniform mat4 u_ViewProjection;
uniform mat4 u_Transform;
void main() {
    vec4 world  = u_Transform * vec4(a_Position, 1.0);
    v_WorldPos  = world.xy;
    v_TexCoord  = a_TexCoord;
    gl_Position = u_ViewProjection * world;
})";

    const TEString frag = R"(#version 300 es
precision mediump float;
in  vec2 v_TexCoord;
in  vec2 v_WorldPos;
out vec4 o_Color;
uniform sampler2D u_Texture;
uniform vec2      u_LightPos;
uniform vec4      u_LightColor;
uniform float     u_LightRadius;
void main() {
    float dist     = length(v_WorldPos - u_LightPos);
    float attenuation = clamp(1.0 - dist / u_LightRadius, 0.0, 1.0);
    attenuation    = attenuation * attenuation;
    vec4 texColor  = texture(u_Texture, v_TexCoord);
    o_Color        = texColor * u_LightColor * attenuation;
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

void OpenGLESShaderLibrary::EnableBlending() { glEnable(GL_BLEND); }
void OpenGLESShaderLibrary::DisableBlending() { glDisable(GL_BLEND); }
void OpenGLESShaderLibrary::SetBlendFunc(GLenum src, GLenum dst) { glBlendFunc(src, dst); }
void OpenGLESShaderLibrary::EnableDepthTest() { glEnable(GL_DEPTH_TEST); }
void OpenGLESShaderLibrary::DisableDepthTest() { glDisable(GL_DEPTH_TEST); }
void OpenGLESShaderLibrary::SetDepthFunc(GLenum func) { glDepthFunc(func); }
void OpenGLESShaderLibrary::EnableStencilTest() { glEnable(GL_STENCIL_TEST); }
void OpenGLESShaderLibrary::DisableStencilTest() { glDisable(GL_STENCIL_TEST); }
void OpenGLESShaderLibrary::SetStencilFunc(GLenum func, int ref, unsigned int mask) { glStencilFunc(func, ref, mask); }
void OpenGLESShaderLibrary::SetStencilOp(GLenum sfail, GLenum dpfail, GLenum dppass)
{
    glStencilOp(sfail, dpfail, dppass);
}
void OpenGLESShaderLibrary::EnableCullFace() { glEnable(GL_CULL_FACE); }
void OpenGLESShaderLibrary::DisableCullFace() { glDisable(GL_CULL_FACE); }
void OpenGLESShaderLibrary::SetCullFace(GLenum face) { glCullFace(face); }
void OpenGLESShaderLibrary::SetFrontFace(GLenum mode) { glFrontFace(mode); }

// ---------------------------------------------------------------------------
// Texture Helpers
// ---------------------------------------------------------------------------

void OpenGLESShaderLibrary::BindTexture2D(unsigned int textureID, int slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, textureID);
}
void OpenGLESShaderLibrary::BindTextureCube(unsigned int textureID, int slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);
}
void OpenGLESShaderLibrary::SetTextureFiltering(unsigned int textureID, GLenum minFilter, GLenum magFilter)
{
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
}
void OpenGLESShaderLibrary::SetTextureWrapping(unsigned int textureID, GLenum wrapS, GLenum wrapT)
{
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
}
void OpenGLESShaderLibrary::GenerateMipmaps(unsigned int textureID)
{
    glBindTexture(GL_TEXTURE_2D, textureID);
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
