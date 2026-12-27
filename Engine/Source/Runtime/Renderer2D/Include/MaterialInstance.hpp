#pragma once
#include "Material.hpp"

TE_CLASS()
class TE_API MaterialInstance
{
public:
    GENERATED_BODY(MaterialInstance)

    MaterialInstance();
    MaterialInstance(const TERef<Material> &baseMaterial);
    virtual ~MaterialInstance() = default;

    void SetBaseMaterial(const TERef<Material> &baseMaterial) { m_BaseMaterial = baseMaterial; }
    TERef<Material> GetBaseMaterial() const { return m_BaseMaterial; }

    // Nested MaterialInstance parent (supports MI -> MI -> MAT chains)
    void SetParentInstance(const TERef<MaterialInstance> &parentInstance) { m_ParentInstance = parentInstance; }
    TERef<MaterialInstance> GetParentInstance() const { return m_ParentInstance; }
    TERef<Material> ResolveRootMaterial(int32 maxDepth = 8) const;

    void SetParentPath(const TEString &path) { m_ParentPath = path; }
    const TEString &GetParentPath() const { return m_ParentPath; }

    void SetColor(const TEColor &color);
    const TEColor &GetColor() const;

    // Flat Parameter Overrides
    void SetFloat(const TEString &name, float32 value);
    void SetInt(const TEString &name, int32 value);
    void SetBool(const TEString &name, bool value);
    void SetVec2(const TEString &name, const TEVector2 &value);
    void SetVec3(const TEString &name, const TEVector &value);
    void SetVec4(const TEString &name, const TEVector4 &value);
    void SetColorParam(const TEString &name, const TEColor &value);
    void SetTexture(const TEString &name, const TEString &texturePath, int32 slot = 0);

    float32 GetFloat(const TEString &name, float32 fallback = 0.0f) const;
    TEColor GetColorParam(const TEString &name, const TEColor &fallback = TEColor::White()) const;
    bool HasOverride(const TEString &name) const;
    void ResetParam(const TEString &name);
    void ResetAll();

    const TEArray<MaterialParamEntry> &GetOverrides() const { return m_Overrides; }
    TEArray<MaterialParamEntry> &GetOverrides() { return m_Overrides; }

    void ApplyUniforms(float32 timeSeconds = 0.0f);

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    bool LoadFromFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

private:
    MaterialParamEntry &FindOrAddOverride(const TEString &name, EMaterialParamType type);
    const MaterialParamEntry *FindOverride(const TEString &name) const;

    TERef<Material> m_BaseMaterial;
    TERef<MaterialInstance> m_ParentInstance;
    TEString m_ParentPath;
    TEColor m_OverrideColor = TEColor::White();
    bool m_HasOverrideColor = false;
    TEArray<MaterialParamEntry> m_Overrides;

    TEString m_Name = "MI_NewInstance";
};
