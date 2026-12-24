#pragma once
// d3dcommon.h is lightweight (no device creation) and correctly defines ID3DBlob/ID3D10Blob.
// Using it here avoids the "redefinition; different basic types" error caused by
// the incorrect 'struct ID3DBlob;' forward declaration.
#include "EngineTypes/TEPlumbing.hpp"
#include "GameplayUtils.hpp"
#include "Shader.hpp"
#include <d3dcommon.h>

struct ID3D11VertexShader;
struct ID3D11PixelShader;
struct ID3D11Buffer;

// Per-draw constant buffer layout that mirrors GLSL uniforms.
// All members must be aligned to 16 bytes as required by D3D11 constant buffers.
struct DX11ConstantBufferData
{
    TEFixedArray<float, 256> Data{}; // 256 floats = 1024 bytes, covers most shader uniforms
};

class DirectX11Shader : public Shader
{
public:
    DirectX11Shader(const TEString &vertexSrc, const TEString &fragmentSrc);
    virtual ~DirectX11Shader();

    virtual void Bind() const override;
    virtual void Unbind() const override;

    virtual void SetUniformMat4(const TEString &name, const TEMatrix4 &value) override;
    virtual void SetUniform4f(const TEString &name, const TEVector4 &value) override;
    virtual void SetUniform3f(const TEString &name, const TEVector &value) override;
    virtual void SetUniform2f(const TEString &name, const TEVector2 &value) override;
    virtual void SetUniform1f(const TEString &name, float value) override;
    virtual void SetUniform1i(const TEString &name, int value) override;

    // Expose the VS bytecode blob so that DirectX11VertexArray can build an InputLayout
    ID3D10Blob *GetVSBlob() const { return m_VSBlob; }

    static void FlushActiveShader();

private:
    void FlushConstantBuffer() const;

    static const DirectX11Shader *s_ActiveShader;

    ID3D11VertexShader *m_VertexShader = nullptr;
    ID3D11PixelShader *m_PixelShader = nullptr;
    ID3D11Buffer *m_ConstantBuffer = nullptr;
    ID3D10Blob *m_VSBlob = nullptr; // ID3DBlob == ID3D10Blob typedef

    mutable DX11ConstantBufferData m_CBData;
    mutable TEMap<TEString, uint32_t> m_UniformOffsets;
    mutable uint32_t m_NextOffset = 0;
    mutable bool m_Dirty = false;
};
