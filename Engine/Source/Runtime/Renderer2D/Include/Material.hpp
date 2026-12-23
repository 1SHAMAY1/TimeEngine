#pragma once
#include "Asset.hpp"
#include "AssetManager.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "MaterialModule.hpp"
#include "MaterialParamCollection.hpp"
#include "MaterialTypes.hpp"
#include "MathUtils.hpp"
#include "PreRequisites.h"
#include "Shader.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"

TE_CLASS()
class TE_API Material : public Asset
{
public:
    GENERATED_BODY(Material)

    Material(const TERef<Shader> &shader);
    Material();
    virtual ~Material();

    // Base Color & Shader
    void SetColor(const TEColor &color);
    const TEColor &GetColor() const { return m_BaseColor; }

    void SetShader(const TERef<Shader> &shader);
    TERef<Shader> GetShader() const { return m_Shader; }
    void SetShaderPath(const TEString &path) { m_ShaderPath = path; }
    const TEString &GetShaderPath() const { return m_ShaderPath; }

    // Domain, EvalMode & RenderState
    void SetDomain(EMaterialDomain domain);
    EMaterialDomain GetDomain() const { return m_Domain; }

    void SetEvalMode(EMaterialEvalMode mode) { m_EvalMode = mode; }
    EMaterialEvalMode GetEvalMode() const { return m_EvalMode; }

    MaterialRenderState &GetRenderState() { return m_RenderState; }
    const MaterialRenderState &GetRenderState() const { return m_RenderState; }
    void SetRenderState(const MaterialRenderState &state);

    // Flat Zero-Alloc Parameter API
    void SetFloat(const TEString &name, float32 value);
    void SetInt(const TEString &name, int32 value);
    void SetBool(const TEString &name, bool value);
    void SetVec2(const TEString &name, const TEVector2 &value);
    void SetVec3(const TEString &name, const TEVector &value);
    void SetVec4(const TEString &name, const TEVector4 &value);
    void SetColorParam(const TEString &name, const TEColor &value);
    void SetMat4(const TEString &name, const TEMatrix4 &value);
    void SetTexture(const TEString &name, const TEString &texturePath, int32 slot = 0);

    // Backwards-compatible SetUniform aliases
    void SetUniform(const TEString &name, float32 value) { SetFloat(name, value); }
    void SetUniform(const TEString &name, int32 value) { SetInt(name, value); }
    void SetUniform(const TEString &name, const TEVector2 &value) { SetVec2(name, value); }
    void SetUniform(const TEString &name, const TEVector &value) { SetVec3(name, value); }
    void SetUniform(const TEString &name, const TEVector4 &value) { SetVec4(name, value); }
    void SetUniform(const TEString &name, const TEMatrix4 &value) { SetMat4(name, value); }

    float32 GetFloat(const TEString &name, float32 fallback = 0.0f) const;
    int32 GetInt(const TEString &name, int32 fallback = 0) const;
    bool GetBool(const TEString &name, bool fallback = false) const;
    TEVector2 GetVec2(const TEString &name, const TEVector2 &fallback = TEVector2(0.0f, 0.0f)) const;
    TEColor GetColorParam(const TEString &name, const TEColor &fallback = TEColor::White()) const;
    TEString GetTexturePath(const TEString &name) const;
    bool HasParam(const TEString &name) const;
    void ClearParams();

    const TEArray<MaterialParamEntry> &GetParams() const { return m_Params; }
    TEArray<MaterialParamEntry> &GetParams() { return m_Params; }

    // Modules & Parameter Collections
    void AddModule(const TEString &moduleNameOrPath);
    void RemoveModule(size_t index);
    const TEArray<TEString> &GetModulePaths() const { return m_ModulePaths; }

    void BindCollection(const TEString &collectionPath);
    const TEArray<TEString> &GetCollectionPaths() const { return m_CollectionPaths; }

    // Optional TScript Hook (Zero cost when empty)
    void SetTScriptSource(const TEString &src) { m_TScriptSource = src; }
    const TEString &GetTScriptSource() const { return m_TScriptSource; }
    bool HasActiveScript() const { return !m_TScriptSource.IsEmpty(); }

    // GPU Uniform Upload & Sorting
    void ApplyUniforms(float32 timeSeconds = 0.0f);
    uint64 GetSortKey() const { return m_SortKey; }
    uint64 GetDirtyMask() const { return m_DirtyMask; }
    void MarkAllDirty() { m_DirtyMask = ~0ull; }

    // Asset Interface
    virtual AssetHandle GetHandle() const override { return m_Handle; }
    virtual const TEString &GetType() const override
    {
        static TEString s_Type = "Material";
        return s_Type;
    }
    virtual const TEString &GetName() const override { return m_Name; }
    virtual const TEString &GetHoverDescription() const override
    {
        static TEString s_Desc = "Core Material Asset (.teasset)";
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
    void SetHandle(AssetHandle handle);

    static TERef<Material> GetDefault();

private:
    MaterialParamEntry &FindOrAddParam(const TEString &name, EMaterialParamType type, size_t *outIndex = nullptr);
    const MaterialParamEntry *FindParam(const TEString &name) const;
    void RebuildSortKey();

    TERef<Shader> m_Shader;
    TEString m_ShaderPath;
    EMaterialDomain m_Domain = EMaterialDomain::Surface2D;
    EMaterialEvalMode m_EvalMode = EMaterialEvalMode::Auto;
    MaterialRenderState m_RenderState;
    TEColor m_BaseColor = TEColor::White();

    TEArray<MaterialParamEntry> m_Params;
    TEArray<TEString> m_ModulePaths;
    TEArray<TEString> m_CollectionPaths;
    TEString m_TScriptSource;

    uint64 m_DirtyMask = ~0ull;
    uint64 m_SortKey = 0;

    AssetHandle m_Handle = 0;
    TEString m_Name = "Unnamed Material";
};
