#pragma once
#include "DataAssetEditor.hpp"
#include "DualViewAssetEditor.hpp"
#include "ParticleFXAsset.hpp"
#include "ParticleModuleAsset.hpp"
#include "ParticleParamCollectionAsset.hpp"
#include "Threading/Threading.hpp"

class ParticleFXAssetEditor : public DualViewAssetEditor
{
public:
    ParticleFXAssetEditor();
    virtual ~ParticleFXAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ParticleFX"; }
    virtual TEString GetAssetCategory() const override { return "VFX"; }
    virtual TEString GetAssetDescription() const override { return "Pure-data ECS & DOD SoA particle FX asset"; }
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
    struct CachedThumbnail
    {
        bool Valid = false;
        EParticleRenderMode RenderMode = EParticleRenderMode::GlowCircle;
        EParticleBlendMode BlendMode = EParticleBlendMode::Additive;
        TEColor ColorStart = TEColor(1.0f, 0.6f, 0.1f, 1.0f);
        TEColor ColorEnd = TEColor(1.0f, 0.1f, 0.1f, 0.0f);
        float32 VortexStrength = 0.0f;
        float32 FunnelSlope = 0.0f;
        int32 FlipBookCols = 1;
        int32 FlipBookRows = 1;
        TEString TexturePath;
        TEString SourceDir;
    };

    void EnsureLoaded(EditorTab &tab);
    void DrawModulesAndChaining(EditorTab &tab);
    void DrawEventsPanel(EditorTab &tab);
    void DrawFloatCurveEditor(const char *label, const char *id, TECurveFloat &curve, TEString &assetPath, bool &changed);

    ParticleEmitter m_Emitter;
    TEString m_LoadedPath;
    bool m_SimPlaying = true;
    bool m_AutoBurstPreview = true;
    float32 m_AutoBurstTimer = 0.0f;
    int32 m_QualityIdx = 4; // Auto
    int32 m_SimModeIdx = 0; // Auto
    float32 m_PreviewZoom = 1.0f;
    mutable TEMutex m_PreviewMutex;
    TERef<Framebuffer> m_PreviewFB;
    TERef<Framebuffer> m_RetiredPreviewFB;
    TERef<Renderer2D> m_PreviewRenderer;
    uint32 m_PendingPreviewW = 0;
    uint32 m_PendingPreviewH = 0;
    bool m_PreviewActive = false;
    mutable TEMap<TEString, CachedThumbnail> m_ThumbnailCache;
    mutable uint64 m_ThumbnailRegistryGen = 0;
};

class ParticleModuleAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~ParticleModuleAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ParticleModule"; }
    virtual TEString GetAssetCategory() const override { return "VFX"; }
    virtual TEString GetAssetDescription() const override { return "Reusable TScript Particle Module (.teasset)"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    int32 m_StageIdx = 1; // 0=Spawn, 1=Update, 2=Collision, 3=Render
};

class ParticleParamCollectionAssetEditor : public DataAssetEditor
{
public:
    virtual ~ParticleParamCollectionAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ParticleParamCollection"; }
    virtual TEString GetAssetCategory() const override { return "VFX"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Shared Global Particle FX Parameter Collection (.teasset)";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;
    virtual bool SaveTab(EditorTab &tab) override;
};
