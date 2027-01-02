#pragma once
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
class TE_API MaterialModuleAsset : public IMaterialModule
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

    const TEString &GetName() const { return m_Name; }
    void SetName(const TEString &name) { m_Name = name; }

    bool LoadFromFile(const TEString &path);
    static void CreateDefaultOnDisk(const TEString &path);

private:
    TEString m_Name = "NewMaterialModule";
    TEString m_Category = "Custom";
    EMaterialQualityLevel m_MinQuality = EMaterialQualityLevel::Low;
    TEArray<MaterialParamEntry> m_Variables;
    TEString m_TScriptSource;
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
