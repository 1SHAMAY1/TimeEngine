#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"

// Pure GPU shader backend interface (decoupled from OOP Asset base).
// Loaded/tracked inside AssetWorld via AssetPayloadRef<Shader>.
TE_CLASS()
class TE_API Shader
{
public:
    GENERATED_BODY(Shader)

    static TERef<Shader> Create(const TEString &filepath);
    static TERef<Shader> Create(const TEString &vertexSrc, const TEString &fragmentSrc);

    virtual ~Shader() = default;
    virtual void Bind() const = 0;
    virtual void Unbind() const = 0;

    virtual void SetUniformMat4(const TEString &name, const TEMatrix4 &value) = 0;
    virtual void SetUniform4f(const TEString &name, const TEVector4 &value) = 0;
    virtual void SetUniform3f(const TEString &name, const TEVector &value) = 0;
    virtual void SetUniform2f(const TEString &name, const TEVector2 &value) = 0;
    virtual void SetUniform1f(const TEString &name, float32 value) = 0;
    virtual void SetUniform1i(const TEString &name, int32 value) = 0;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

protected:
    TEString m_Name = "Unnamed Shader";
};
