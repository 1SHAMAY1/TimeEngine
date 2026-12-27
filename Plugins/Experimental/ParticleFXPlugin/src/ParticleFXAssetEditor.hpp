#pragma once
#include "DualViewAssetEditor.hpp"
#include "ParticleFXAsset.hpp"
#include "ParticleModuleAsset.hpp"

class ParticleFXAssetEditor : public DualViewAssetEditor
{
public:
    ParticleFXAssetEditor();
    virtual ~ParticleFXAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ParticleFX"; }
    virtual TEString GetAssetCategory() const override { return "VFX"; }
    virtual TEString GetAssetDescription() const override { return "DOD SoA & TScript-driven particle FX asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual bool HasPreview() const override { return true; }
    virtual void OnDrawToolbar(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawInspector(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;
    virtual bool SaveSource(EditorTab &tab, const TEString &source) override;

private:
    void EnsureLoaded(EditorTab &tab);

    ParticleFXAsset m_Asset;
    ParticleEmitter &m_Emitter = m_Asset.GetEmitter();
    TEString m_LoadedPath;
    bool m_SimPlaying = true;
    int32 m_QualityIdx = 4; // Auto
    int32 m_SimModeIdx = 0; // Auto
    float32 m_PreviewZoom = 1.0f;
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
