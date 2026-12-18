#pragma once

#include "DualViewAssetEditor.hpp"
#include "../Asset/SoundGraphAsset.hpp"
#include "../Graph/SoundGraphEvaluator.hpp"
#include "../DSP/WaveTableOscillator.hpp"
#include "../DSP/ADSREnvelope.hpp"
#include "../DSP/BiquadFilter.hpp"
#include "SoundBakingModal.hpp"
#include "SoundOscilloscope.hpp"

enum class ESoundVarType
{
    Float = 0,
    Bool,
    String
};

struct SoundSynthVariable
{
    TEString Name;
    ESoundVarType Type = ESoundVarType::Float;
    float FloatValue = 0.0f;
    bool BoolValue = false;
    TEString StringValue;
};

struct SoundTScriptDSPConfig
{
    float Volume = 0.8f;
    float Pitch = 1.0f;
    bool Loop = true;
    TEString Waveform = "Sine";
    TEString FreqExpr = "freq";
    TEString AttackExpr = "attack";
    TEString DecayExpr = "decay";
    TEString SustainExpr = "sustain";
    TEString ReleaseExpr = "release";
    bool UseFilter = true;
    TEString FilterType = "LowPass";
    TEString CutoffExpr = "cutoff";
    TEString ResExpr = "resonance";
};

class SoundAssetEditor : public DualViewAssetEditor
{
public:
    SoundAssetEditor();
    virtual ~SoundAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "SoundSynth"; }
    virtual TEString GetAssetExtension() const override { return ".tesoundgraph"; }
    virtual TEArray<TEString> GetSupportedExtensions() const override { return {".tesoundgraph", ".tesynth"}; }
    virtual TEString GetAssetCategory() const override { return "Audio"; }
    virtual TEString GetAssetDescription() const override { return "Modular DSP Synthesizer & Procedural Audio Asset"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

    // Public graph and transport controls for MCP tools
    void SetActiveGraph(const TERef<SoundGraph> &graph) { m_ActiveGraph = graph; }
    TERef<SoundGraph> GetActiveGraph() const { return m_ActiveGraph; }
    void Play() { m_IsPlaying = true; m_SynthEnv.TriggerAttack(); if (m_Evaluator) m_Evaluator->TriggerNote(69, 1.0f); }
    void Stop() { m_IsPlaying = false; m_SynthEnv.Reset(); if (m_Evaluator) m_Evaluator->Reset(); }

protected:
    virtual void OnGraphToScript(Graph &graph, TEString &outScript) override;
    virtual bool OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError) override;
    virtual void OnDrawVarEdit(EditorTab &tab) override;
    virtual void OnDrawViewport(const TEVector2 &size) override;

private:
    float ResolveFloatParam(const TEString &expr, float fallback) const;
    TEString ResolveStringParam(const TEString &expr, const TEString &fallback) const;
    void ParseTScriptDSP(const TEString &inScript);
    void PopulateDefaultVariables();

    TERef<SoundGraph> m_ActiveGraph;
    TEScope<SoundGraphEvaluator> m_Evaluator;
    SoundOscilloscope m_Oscilloscope;
    SoundBakingModal m_BakingModal;

    TEArray<SoundSynthVariable> m_Variables;
    TEString m_NewVarName = "newParam";
    int m_NewVarTypeIdx = 0;

    SoundTScriptDSPConfig m_DSPConfig;
    WaveTableOscillator m_SynthOsc;
    ADSREnvelope m_SynthEnv;
    BiquadFilter m_SynthFilter;

    bool m_IsPlaying = false;
    float m_MasterGain = 1.0f;
};
