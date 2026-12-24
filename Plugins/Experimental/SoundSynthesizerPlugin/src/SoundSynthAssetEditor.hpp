#pragma once

#include "DataAssetEditor.hpp"
#include "DualViewAssetEditor.hpp"
#include "SoundModuleAsset.hpp"
#include "SoundParamCollectionAsset.hpp"
#include "SoundScoreAsset.hpp"
#include "SoundSynthAsset.hpp"

class SoundSynthAssetEditor : public DualViewAssetEditor
{
public:
    SoundSynthAssetEditor();
    virtual ~SoundSynthAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SoundSynth"; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Cinematic multi-engine stereo synthesizer patch (.teasset)";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

protected:
    virtual bool HasPreview() const override { return true; }
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawInspector(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    void EnsureLoaded(EditorTab &tab);
    void RenderPreviewWaveform();

    SoundSynthEngine m_Engine;
    TEString m_LoadedPath;
    TEArray<float32> m_ScopeBuffer;
    int32 m_Octave = 3;
    int32 m_LastMidiNote = 48;
    bool m_IsAuditioning = false;
};

class SoundScoreAssetEditor : public DualViewAssetEditor
{
public:
    SoundScoreAssetEditor();
    virtual ~SoundScoreAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SoundScore"; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Multi-track TScript cinematic music score (.teasset)";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

protected:
    virtual bool HasPreview() const override { return true; }
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawInspector(EditorTab &tab, DualViewTabState &state) override;
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    void EnsureLoaded(EditorTab &tab);

    SoundScoreEngine m_Score;
    TEString m_LoadedPath;
    float32 m_PlayheadBeat = 0.0f;
    bool m_IsPlaying = false;
};

class SoundModuleAssetEditor : public DualViewAssetEditor
{
public:
    virtual ~SoundModuleAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SoundModule"; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Reusable TScript audio DSP / music modulation module (.teasset)";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

protected:
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) override;

private:
    int32 m_ModuleCategoryIndex = 0;
};

class SoundParamCollectionAssetEditor : public DataAssetEditor
{
public:
    virtual ~SoundParamCollectionAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SoundParamCollection"; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override
    {
        return "Shared runtime audio parameters, bindings & triggers (.teasset)";
    }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;
};
