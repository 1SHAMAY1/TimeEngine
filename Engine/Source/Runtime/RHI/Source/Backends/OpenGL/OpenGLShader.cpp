#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLShader.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"
#include <glad/glad.h>

static uint32_t CompileShader(uint32_t type, const TEString &source)
{
    if (!glad_glCreateShader)
    {
        return 0;
    }

    uint32_t shader = glCreateShader(type);
    const char *src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success)
    {
        TEArray<uint8> infoBuf;
        infoBuf.Resize(512, 0);
        glGetShaderInfoLog(shader, 511, nullptr, reinterpret_cast<GLchar *>(infoBuf.Data()));
        TE_CORE_ERROR("Shader compilation failed: {0}", reinterpret_cast<const char *>(infoBuf.Data()));
    }

    return shader;
}

static GLenum ShaderTypeFromString(const TEString &type)
{
    TEString lowerType = type.ToLower();
    if (lowerType == "vertex")
        return GL_VERTEX_SHADER;
    if (lowerType == "fragment" || lowerType == "pixel")
        return GL_FRAGMENT_SHADER;
    if (lowerType == "compute")
        return GL_COMPUTE_SHADER;
    return 0;
}

OpenGLShader::OpenGLShader(const TEString &filepath) : m_RendererID(0)
{
    if (!glad_glCreateProgram)
        return;

    TEString source = TEFileSystem::ReadAllText(filepath);
    if (source.IsEmpty())
    {
        TE_CORE_ERROR("Failed to load shader file: {0}", filepath.c_str());
        return;
    }

    TEMap<GLenum, TEString> shaderSources;
    const char *typeToken = "#type";
    size_t typeTokenLength = strlen(typeToken);
    size_t pos = source.Find(typeToken, 0);

    while (pos != TEString::npos)
    {
        size_t eol = source.Find("\n", pos);
        if (eol == TEString::npos)
            eol = source.Length();

        size_t begin = pos + typeTokenLength + 1;
        TEString type = source.Mid(begin, eol - begin).Trim();
        GLenum shaderType = ShaderTypeFromString(type);

        size_t nextLinePos = (eol < source.Length()) ? eol + 1 : eol;
        pos = source.Find(typeToken, nextLinePos);

        TEString shaderCode =
            (pos == TEString::npos) ? source.Mid(nextLinePos) : source.Mid(nextLinePos, pos - nextLinePos);
        shaderSources[shaderType] = shaderCode;
    }

    if (shaderSources.GetSize() == 0)
    {
        TE_CORE_ERROR("No shader stages found in file: {0}", filepath.c_str());
        return;
    }

    m_RendererID = glCreateProgram();
    TEArray<uint32_t> shaderIDs;

    for (const auto &[stageType, stageSource] : shaderSources)
    {
        uint32_t shader = CompileShader(stageType, stageSource);
        glAttachShader(m_RendererID, shader);
        shaderIDs.Add(shader);
    }

    glLinkProgram(m_RendererID);

    int success;
    glGetProgramiv(m_RendererID, GL_LINK_STATUS, &success);
    if (!success)
    {
        TEArray<uint8> infoBuf;
        infoBuf.Resize(512, 0);
        glGetProgramInfoLog(m_RendererID, 511, nullptr, reinterpret_cast<GLchar *>(infoBuf.Data()));
        TE_CORE_ERROR("Shader linking failed ({0}): {1}", filepath.c_str(),
                      reinterpret_cast<const char *>(infoBuf.Data()));
    }

    for (uint32_t id : shaderIDs)
    {
        glDetachShader(m_RendererID, id);
        glDeleteShader(id);
    }
}

OpenGLShader::OpenGLShader(const TEString &vertexSrc, const TEString &fragmentSrc)
{
    if (!glad_glCreateProgram)
    {
        m_RendererID = 0;
        return;
    }

    uint32_t vertexShader = CompileShader(GL_VERTEX_SHADER, vertexSrc);
    uint32_t fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSrc);

    m_RendererID = glCreateProgram();
    glAttachShader(m_RendererID, vertexShader);
    glAttachShader(m_RendererID, fragmentShader);
    glLinkProgram(m_RendererID);

    int success;
    glGetProgramiv(m_RendererID, GL_LINK_STATUS, &success);
    if (!success)
    {
        TEArray<uint8> infoBuf;
        infoBuf.Resize(512, 0);
        glGetProgramInfoLog(m_RendererID, 511, nullptr, reinterpret_cast<GLchar *>(infoBuf.Data()));
        TE_CORE_ERROR("Shader linking failed: {0}", reinterpret_cast<const char *>(infoBuf.Data()));
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
}

OpenGLShader::OpenGLShader(ComputeTag, const TEString &computeSrc)
{
    if (!glad_glCreateProgram)
    {
        m_RendererID = 0;
        return;
    }

    uint32_t computeShader = CompileShader(GL_COMPUTE_SHADER, computeSrc);

    m_RendererID = glCreateProgram();
    glAttachShader(m_RendererID, computeShader);
    glLinkProgram(m_RendererID);

    int success;
    glGetProgramiv(m_RendererID, GL_LINK_STATUS, &success);
    if (!success)
    {
        TEArray<uint8> infoBuf;
        infoBuf.Resize(512, 0);
        glGetProgramInfoLog(m_RendererID, 511, nullptr, reinterpret_cast<GLchar *>(infoBuf.Data()));
        TE_CORE_ERROR("Compute shader linking failed: {0}", reinterpret_cast<const char *>(infoBuf.Data()));
    }

    glDeleteShader(computeShader);
}

OpenGLShader::~OpenGLShader()
{
    if (glad_glDeleteProgram && m_RendererID != 0)
    {
        glDeleteProgram(m_RendererID);
    }
}

void OpenGLShader::Bind() const
{
    if (glad_glUseProgram && m_RendererID != 0)
    {
        glUseProgram(m_RendererID);
    }
}

void OpenGLShader::Unbind() const
{
    if (glad_glUseProgram)
    {
        glUseProgram(0);
    }
}

int OpenGLShader::GetUniformLocation(const TEString &name) { return glGetUniformLocation(m_RendererID, name.c_str()); }

void OpenGLShader::SetUniformMat4(const TEString &name, const TEMatrix4 &value)
{
    glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, &value.m[0][0]);
}

void OpenGLShader::SetUniform4f(const TEString &name, const TEVector4 &value)
{
    glUniform4f(GetUniformLocation(name), value.x, value.y, value.z, value.w);
}

void OpenGLShader::SetUniform3f(const TEString &name, const TEVector &value)
{
    glUniform3f(GetUniformLocation(name), value.x, value.y, value.z);
}

void OpenGLShader::SetUniform2f(const TEString &name, const TEVector2 &value)
{
    glUniform2f(GetUniformLocation(name), value.x, value.y);
}

void OpenGLShader::SetUniform1f(const TEString &name, float value) { glUniform1f(GetUniformLocation(name), value); }

void OpenGLShader::SetUniform1i(const TEString &name, int value) { glUniform1i(GetUniformLocation(name), value); }
