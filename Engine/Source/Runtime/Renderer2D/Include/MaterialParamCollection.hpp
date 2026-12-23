#pragma once
#include "Asset.hpp"
#include "MaterialTypes.hpp"
#include "PreRequisites.h"
#include "Shader.hpp"

TE_CLASS()
class TE_API MaterialParamCollection : public Asset
{
public:
    GENERATED_BODY(MaterialParamCollection)

    MaterialParamCollection();
    virtual ~MaterialParamCollection() override = default;

    void SetFloat(const TEString &name, float32 value);
    void SetInt(const TEString &name, int32 value);
    void SetBool(const TEString &name, bool value);
    void SetVec2(const TEString &name, const TEVector2 &value);
    void SetVec3(const TEString &name, const TEVector &value);
    void SetVec4(const TEString &name, const TEVector4 &value);
    void SetColor(const TEString &name, const TEColor &value);

    float32 GetFloat(const TEString &name, float32 fallback = 0.0f) const;
    TEColor GetColor(const TEString &name, const TEColor &fallback = TEColor::White()) const;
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

    // Asset Interface
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "MaterialParamCollection";
        return s_Type;
    }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "Shared Material Parameter Collection (.teasset)";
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
    MaterialParamEntry &FindOrAddParam(const TEString &name, EMaterialParamType type);
    const MaterialParamEntry *FindParam(const TEString &name) const;

    TEArray<MaterialParamEntry> m_Params;
    uint64 m_Version = 1;
    AssetHandle m_Handle = 0;
    TEString m_Name = "NewParamCollection";
};
