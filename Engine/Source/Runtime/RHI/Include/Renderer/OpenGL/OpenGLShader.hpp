#pragma once
#include "Shader.hpp"

class OpenGLShader : public Shader
{
public:
    OpenGLShader(const TEString &filepath);
    OpenGLShader(const TEString &vertexSrc, const TEString &fragmentSrc);
    struct ComputeTag
    {
    };
    OpenGLShader(ComputeTag, const TEString &computeSrc);
    virtual ~OpenGLShader();

    virtual void Bind() const override;
    virtual void Unbind() const override;

    virtual void SetUniformMat4(const TEString &name, const TEMatrix4 &value) override;
    virtual void SetUniform4f(const TEString &name, const TEVector4 &value) override;
    virtual void SetUniform3f(const TEString &name, const TEVector &value) override;
    virtual void SetUniform2f(const TEString &name, const TEVector2 &value) override;
    virtual void SetUniform1f(const TEString &name, float value) override;
    virtual void SetUniform1i(const TEString &name, int value) override;

    // ===== OpenGL-Specific Methods =====
    uint32_t GetRendererID() const { return m_RendererID; }
    int GetUniformLocation(const TEString &name);

private:
    uint32_t m_RendererID;
};
