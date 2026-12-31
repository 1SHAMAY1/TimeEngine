#pragma once
#include "MaterialTypes.hpp"
#include "PreRequisites.h"
#include "Shader.hpp"

TE_CLASS()
class TE_API MaterialParamCollection
{
public:
    GENERATED_BODY(MaterialParamCollection)

    MaterialParamCollection();
    virtual ~MaterialParamCollection() = default;

    void SetFloat(const TEString &name, float32 value);
    void SetInt(const TEString &name, int32 value);
    void SetBool(const TEString &name, bool value);
    void SetVec2(const TEString &name, const TEVector2 &value);
    void SetVec3(const TEString &name, const TEVector &value);
    void SetVec4(const TEString &name, const TEVector4 &value);
    void SetColor(const TEString &name, const TEColor &value);
    void SetMat4(const TEString &name, const TEMatrix4 &value);
    void SetTexture(const TEString &name, const TEString &texturePath, int32 slot = -1);

    float32 GetFloat(const TEString &name, float32 fallback = 0.0f) const;
    int32 GetInt(const TEString &name, int32 fallback = 0) const;
    bool GetBool(const TEString &name, bool fallback = false) const;
    TEVector2 GetVec2(const TEString &name, const TEVector2 &fallback = TEVector2(0.0f, 0.0f)) const;
    TEVector GetVec3(const TEString &name, const TEVector &fallback = TEVector(0.0f, 0.0f, 0.0f)) const;
    TEVector4 GetVec4(const TEString &name, const TEVector4 &fallback = TEVector4(0.0f, 0.0f, 0.0f, 1.0f)) const;
    TEColor GetColor(const TEString &name, const TEColor &fallback = TEColor::White()) const;
    TEMatrix4 GetMat4(const TEString &name, const TEMatrix4 &fallback = TEMatrix4(1.0f)) const;
    TEString GetTexturePath(const TEString &name) const;
    bool HasParam(const TEString &name) const;

    const TEArray<MaterialParamEntry> &GetParams() const { return m_Params; }
    TEArray<MaterialParamEntry> &GetParams() { return m_Params; }
    void ClearParams()
    {
        m_Params.Empty();
        m_Version++;
    }

    uint64 GetVersion() const { return m_Version; }
    void ApplyToShader(const TERef<Shader> &shader) const;

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    bool LoadFromFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

private:
    MaterialParamEntry &FindOrAddParam(const TEString &name, EMaterialParamType type);
    const MaterialParamEntry *FindParam(const TEString &name) const;

    TEArray<MaterialParamEntry> m_Params;
    uint64 m_Version = 1;
    TEString m_Name = "NewParamCollection";
};
