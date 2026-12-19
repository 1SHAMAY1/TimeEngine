#pragma once

#include "PreRequisites.h"
#include "DualViewAssetEditor.hpp"
#include "TEColor.hpp"

struct ParticleSimDot
{
    TEVector2 Pos;
    TEVector2 Vel;
    float Age = 0.0f;
    float MaxAge = 1.5f;
};

class ParticleAssetEditor : public DualViewAssetEditor
{
public:
    ParticleAssetEditor();
    virtual ~ParticleAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "ParticleSystemAsset"; }
    virtual TEString GetAssetExtension() const override { return ".teparticle"; }
    virtual TEString GetAssetCategory() const override { return "VFX"; }
    virtual TEString GetAssetDescription() const override { return "Modular particle emission and simulation asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    void SyncFromScript(const TEString &script);
    void WriteParamsToScript(EditorTab &tab);

    float m_SpawnRate = 60.0f;
    float m_Lifetime = 1.5f;
    TEVector2 m_InitialVelocity = {0.0f, 120.0f};
    TEVector2 m_Gravity = {0.0f, -98.0f};
    TEColor m_ColorStart = {1.0f, 0.6f, 0.1f, 1.0f};
    TEColor m_ColorEnd = {1.0f, 0.1f, 0.1f, 0.0f};
    float m_SizeStart = 12.0f;
    float m_SizeEnd = 2.0f;

    bool m_SimPlaying = true;
    float m_SpawnAccum = 0.0f;
    uint32_t m_RngState = 0x9E3779B9u;
    TEString m_LastSyncedScript;
    TEArray<ParticleSimDot> m_Particles;
};
