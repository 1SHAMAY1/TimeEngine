#pragma once
#include "Asset.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MaterialTypes.hpp"
#include "PreRequisites.h"
#include "Shader.hpp"

class Material;

class TE_API IMaterialModule
{
public:
    virtual ~IMaterialModule() = default;
    virtual TEString GetModuleName() const = 0;
    virtual TEString GetCategory() const { return "Core"; }
    virtual EMaterialQualityLevel GetMinQuality() const { return EMaterialQualityLevel::Low; }
    virtual void DeclareDefaultParams(TEArray<MaterialParamEntry> &outParams) const {}
    virtual void Apply(const Material &material, const TERef<Shader> &shader, float32 timeSeconds) const {}
};

// Standalone user-editable MaterialModule .teasset with Variable Registry + TScript hook
TE_CLASS()
class TE_API MaterialModuleAsset : public Asset, public IMaterialModule
{
public:
    GENERATED_BODY(MaterialModuleAsset)

    MaterialModuleAsset();
    virtual ~MaterialModuleAsset() override = default;

    virtual TEString GetModuleName() const override { return m_Name; }
    virtual TEString GetCategory() const override { return m_Category; }
    virtual EMaterialQualityLevel GetMinQuality() const override { return m_MinQuality; }
    virtual void DeclareDefaultParams(TEArray<MaterialParamEntry> &outParams) const override;
    virtual void Apply(const Material &material, const TERef<Shader> &shader, float32 timeSeconds) const override;

    void SetCategory(const TEString &cat) { m_Category = cat; }
    void SetMinQuality(EMaterialQualityLevel q) { m_MinQuality = q; }
    void SetTScriptSource(const TEString &src) { m_TScriptSource = src; }
    const TEString &GetTScriptSource() const { return m_TScriptSource; }

    TEArray<MaterialParamEntry> &GetVariables() { return m_Variables; }
    const TEArray<MaterialParamEntry> &GetVariables() const { return m_Variables; }

    // Asset Interface
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "MaterialModule";
        return s_Type;
    }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "Reusable Material Module (.teasset)";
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
    TEString m_Name = "NewMaterialModule";
    TEString m_Category = "Custom";
    EMaterialQualityLevel m_MinQuality = EMaterialQualityLevel::Low;
    TEArray<MaterialParamEntry> m_Variables;
    TEString m_TScriptSource;
    AssetHandle m_Handle = 0;
};

class TE_API MaterialModuleRegistry
{
public:
    static void RegisterBuiltinModules();
    static void RegisterModule(const TEString &name, const TERef<IMaterialModule> &module);
    static TERef<IMaterialModule> GetModule(const TEString &nameOrPath);
    static TEArray<TEString> GetRegisteredModuleNames();
    static uint32 GetModuleCount();

private:
    static TEMap<TEString, TERef<IMaterialModule>> s_Modules;
    static bool s_BuiltinsRegistered;
};
