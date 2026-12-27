#pragma once
#include "DataAssetEditor.hpp"
#include "DualViewAssetEditor.hpp"
#include "Material.hpp"
#include "MaterialInstance.hpp"
#include "MaterialModule.hpp"
#include "Framebuffer.hpp"
#include "Shader.hpp"
#include "VertexArray.hpp"

struct TScriptInstance;

class TE_API MaterialAssetEditor : public DualViewAssetEditor
{
public:
    MaterialAssetEditor();
    virtual ~MaterialAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "Material"; }
    virtual TEString GetAssetCategory() const override { return "Rendering"; }
    virtual TEString GetAssetDescription() const override { return "Core TScript & reflection-driven material asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
    virtual bool DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const override;
    virtual void OnRender(EditorTab &tab) override;

protected:
    virtual bool HasPreview() const override { return true; }
    virtual void OnDrawToolbar(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawInspector(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;
    virtual bool SaveSource(EditorTab &tab, const TEString &source) override;

private:
    void EnsureMaterialLoaded(EditorTab &tab);
    void CompilePreviewScript();
    void CompileModuleScripts();

    TERef<Material> m_ActiveMaterial;
    TERef<TScriptInstance> m_PreviewScript;
    TEArray<TERef<TScriptInstance>> m_ModuleScripts;
    TEString m_LoadedPath;

    int32 m_QualityTierIdx = 4; // 0=Low(Potato), 1=Medium, 2=High, 3=Ultra, 4=Auto
    int32 m_ShapeType = 1;      // 0=Quad, 1=Circle, 2=Rounded Box
    bool m_LightTester = true;
    float32 m_LightIntensity = 1.2f;
    float32 m_LightAngle = 0.7f;
    float32 m_PreviewZoom = 1.0f;
    float32 m_PreviewTime = 0.0f;
    float32 m_LiveIntensity = 1.0f;

    TEString m_NewParamName = "NewParam";
    int32 m_NewParamTypeIdx = 0;

    // Render-thread offscreen GPU preview state (mirrors ParticleFXAssetEditor)
    mutable TEMutex m_PreviewMutex;
    TERef<Framebuffer> m_PreviewFB;
    TERef<Framebuffer> m_RetiredPreviewFB;
    TERef<Shader> m_PreviewShader;
    TERef<VertexArray> m_PreviewQuadVAO;
    uint32 m_PendingPreviewW = 256;
    uint32 m_PendingPreviewH = 220;
    bool m_PreviewActive = false;

    TEColor m_CachedBaseColor = TEColor::White();
    TEColor m_CachedEdgeColor = TEColor(1.0f, 0.42f, 0.08f, 1.0f);
    TERef<Texture> m_CachedAlbedoTex;
    float32 m_CachedTime = 0.0f;
    float32 m_CachedRoughness = 0.35f;
    float32 m_CachedMetallic = 0.0f;
    float32 m_CachedEmissive = 1.0f;
    float32 m_CachedDissolve = 0.0f;
    float32 m_CachedEdgeWidth = 0.08f;
    float32 m_CachedWaveSpeed = 0.0f;
    float32 m_CachedLightAngle = 0.7f;
    float32 m_CachedLightIntensity = 1.2f;
    int32 m_CachedShapeType = 1;
    int32 m_CachedProcMode = 0;
    float32 m_CachedZoom = 1.0f;
};

class TE_API MaterialModuleAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~MaterialModuleAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MaterialModule"; }
    virtual TEString GetAssetCategory() const override { return "Rendering"; }
    virtual TEString GetAssetDescription() const override { return "Reusable Material Module (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    int32 m_CategoryIdx = 0;
};

class TE_API MaterialInstanceAssetEditor : public DataAssetEditor
{
public:
    MaterialInstanceAssetEditor();
    virtual ~MaterialInstanceAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MaterialInstance"; }
    virtual TEString GetAssetCategory() const override { return "Rendering"; }
    virtual TEString GetAssetDescription() const override { return "Material Instance override asset (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual bool DrawThumbnail(const TEString &assetPath, const TEVector2 &min, const TEVector2 &max) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    void EnsureInstanceLoaded(EditorTab &tab);
    void ReloadParentMaterial();

    TERef<MaterialInstance> m_ActiveInstance;
    TERef<Material> m_ParentMaterial;
    TEString m_LoadedPath;
    TEString m_LoadedParentPath;

    int32 m_ShapeType = 1;
    bool m_LightTester = true;
    float32 m_LightIntensity = 1.2f;
    float32 m_LightAngle = 0.7f;
};

class TE_API MaterialParamCollectionAssetEditor : public DataAssetEditor
{
public:
    virtual ~MaterialParamCollectionAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "MaterialParamCollection"; }
    virtual TEString GetAssetCategory() const override { return "Rendering"; }
    virtual TEString GetAssetDescription() const override { return "Shared Material Parameter Collection (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
};
