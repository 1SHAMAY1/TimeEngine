#pragma once
#include "Asset.hpp"
#include "Material.hpp"

TE_CLASS()
class TE_API MaterialInstance : public Asset
{
public:
    GENERATED_BODY(MaterialInstance)

    MaterialInstance();
    MaterialInstance(const TERef<Material> &baseMaterial);
    virtual ~MaterialInstance() override = default;

    void SetBaseMaterial(const TERef<Material> &baseMaterial) { m_BaseMaterial = baseMaterial; }
    TERef<Material> GetBaseMaterial() const { return m_BaseMaterial; }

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

    // Asset Interface
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "MaterialInstance";
        return s_Type;
    }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "Material Instance Asset (.teasset)";
        return s_Desc;
    }
    virtual TEString GetDefaultExtension() const override { return ".teasset"; }
    virtual TEString GetDefaultIconPath() const override
    {
        return "Resources/Editor/Icons/Assets/Core/MaterialIcon.png";
    }
    virtual TERef<class Texture> GetIcon() const override { return nullptr; }
    virtual TERef<class Texture> GetThumbnail() const override { return nullptr; }
    virtual TERef<Asset> Clone() const override;
    virtual bool LoadFromFile(const TEString &path) override;
    virtual void OnContentBrowserCreate(const TEString &path) override;

    void SetName(const TEString &name) { m_Name = name; }
    void SetHandle(AssetHandle handle) { m_Handle = handle; }

private:
    MaterialParamEntry &FindOrAddOverride(const TEString &name, EMaterialParamType type);
    const MaterialParamEntry *FindOverride(const TEString &name) const;

    TERef<Material> m_BaseMaterial;
    TEString m_ParentPath;
    TEColor m_OverrideColor = TEColor::White();
    bool m_HasOverrideColor = false;
    TEArray<MaterialParamEntry> m_Overrides;

    AssetHandle m_Handle = 0;
    TEString m_Name = "MI_NewInstance";
};
