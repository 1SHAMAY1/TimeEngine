#include "SoundAssetEditor.hpp"
#include "Audio/AudioEngine.hpp"
#include "Log.h"
#include "AssetEditorRegistry.hpp"
#include "EditorUtils.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "Reflection/TEReflection.hpp"
#include "TimeGUI.hpp"
#include "MathUtils.hpp"

// Expose AudioDSP TScript Function Library primitives via TE_FUNCTION reflection
static float AudioDSP_Oscillator(TEString type, float freq) { (void)type; return freq; }
static float AudioDSP_ADSR(float attack, float decay, float sustain, float release) { (void)attack; (void)decay; (void)release; return sustain; }
static float AudioDSP_LowPass(float cutoff, float resonance) { (void)resonance; return cutoff; }
static float AudioDSP_HighPass(float cutoff, float resonance) { (void)resonance; return cutoff; }
static void AudioDSP_SetMasterGain(float gain) { AudioEngine::SetMasterVolume(gain); }

TE_FUNCTION("AudioDSP.Oscillator", &AudioDSP_Oscillator);
TE_FUNCTION("AudioDSP.ADSR", &AudioDSP_ADSR);
TE_FUNCTION("AudioDSP.LowPass", &AudioDSP_LowPass);
TE_FUNCTION("AudioDSP.HighPass", &AudioDSP_HighPass);
TE_FUNCTION("AudioDSP.SetMasterGain", &AudioDSP_SetMasterGain);

SoundAssetEditor::SoundAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    PopulateDefaultVariables();
    m_ActiveGraph = CreateRef<SoundGraph>();
    m_Evaluator = CreateScope<SoundGraphEvaluator>(m_ActiveGraph);

    // Populate default Oscillator -> AudioOutput DSP graph so Play works immediately
    auto osc = CreateRef<OscillatorNode>();
    auto out = CreateRef<AudioOutputNode>();
    m_ActiveGraph->AddNode(osc);
    m_ActiveGraph->AddNode(out);
    if (!osc->GetOutputs().IsEmpty() && out->GetInputs().Num() >= 2)
    {
        m_ActiveGraph->ConnectPins(osc->GetOutputs()[0].ID, out->GetInputs()[0].ID);
        m_ActiveGraph->ConnectPins(osc->GetOutputs()[0].ID, out->GetInputs()[1].ID);
    }
    m_Evaluator->SetGraph(m_ActiveGraph);

    auto &palette = m_Canvas.GetPalette();

    palette.RegisterNode("WaveTable Oscillator", "Generators", "OscillatorNode", "Sine, Saw, Square, or Triangle oscillator",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Oscillator (Sine)";
            node->NodeType = "OscillatorNode";
            node->Category = "Generators";
            node->HeaderColor = TEColor(0.15f, 0.65f, 0.75f, 1.0f);
            GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
            GraphPinType audioType(GraphPinKind::Custom, "Audio", TEColor(0.2f, 0.9f, 0.85f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "Freq", floatType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Audio Out", audioType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("ADSR Envelope", "Modulators", "EnvelopeNode", "Four-stage envelope generator",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "ADSR Envelope";
            node->NodeType = "EnvelopeNode";
            node->Category = "Modulators";
            node->HeaderColor = TEColor(0.85f, 0.5f, 0.2f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "Gate", flowType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Env Out", floatType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Biquad Filter", "Filters", "FilterNode", "Frequency filter (LowPass, HighPass)",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "LowPass Filter";
            node->NodeType = "FilterNode";
            node->Category = "Filters";
            node->HeaderColor = TEColor(0.55f, 0.35f, 0.85f, 1.0f);
            GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
            GraphPinType audioType(GraphPinKind::Custom, "Audio", TEColor(0.2f, 0.9f, 0.85f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "Audio In", audioType, PinDirection::Input));
            node->InputPins.Add(GraphPin(0, 0, "Cutoff Mod", floatType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Audio Out", audioType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Audio Output (Master)", "Output", "AudioOutputNode", "Master Stereo Output",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Audio Output";
            node->NodeType = "AudioOutputNode";
            node->Category = "Output";
            node->HeaderColor = TEColor(0.9f, 0.2f, 0.35f, 1.0f);
            GraphPinType audioType(GraphPinKind::Custom, "Audio", TEColor(0.2f, 0.9f, 0.85f, 1.0f));
            node->InputPins.Add(GraphPin(0, 0, "Left In", audioType, PinDirection::Input));
            node->InputPins.Add(GraphPin(0, 0, "Right In", audioType, PinDirection::Input));
            return node;
        });
}

TEString SoundAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "---BeginTScript---\n"
           "// TimeEngine TScript Audio Synthesizer (Variables bound from Inspector)\n"
           "sound_cue " + name + " {\n"
           "    volume: 0.8;\n"
           "    pitch: 1.0;\n"
           "    loop: true;\n"
           "\n"
           "    dsp_chain {\n"
           "        oscillator(type: waveform, freq: freq);\n"
           "        adsr(attack: attack, decay: decay, sustain: sustain, release: release);\n"
           "        filter(type: \"LowPass\", cutoff: cutoff, res: resonance);\n"
           "    }\n"
           "}\n"
           "---EndTScript---\n";
}

void SoundAssetEditor::PopulateDefaultVariables()
{
    m_Variables.Clear();
    auto addF = [&](const TEString &n, float v) {
        SoundSynthVariable sv; sv.Name = n; sv.Type = ESoundVarType::Float; sv.FloatValue = v; m_Variables.Add(sv);
    };
    auto addS = [&](const TEString &n, const TEString &v) {
        SoundSynthVariable sv; sv.Name = n; sv.Type = ESoundVarType::String; sv.StringValue = v; m_Variables.Add(sv);
    };
    addS("waveform", "Sine");
    addF("freq", 440.0f);
    addF("cutoff", 1800.0f);
    addF("resonance", 0.7f);
    addF("attack", 0.02f);
    addF("decay", 0.15f);
    addF("sustain", 0.75f);
    addF("release", 0.3f);
}

float SoundAssetEditor::ResolveFloatParam(const TEString &expr, float fallback) const
{
    TEString clean = expr.Trim();
    if (clean.IsEmpty()) return fallback;
    for (const auto &v : m_Variables)
    {
        if (v.Name == clean && v.Type == ESoundVarType::Float)
            return v.FloatValue;
    }
    char *endPtr = nullptr;
    float parsed = strtof(clean.c_str(), &endPtr);
    if (endPtr && endPtr != clean.c_str())
        return parsed;
    return fallback;
}

TEString SoundAssetEditor::ResolveStringParam(const TEString &expr, const TEString &fallback) const
{
    TEString clean = expr.Trim();
    if (clean.IsEmpty()) return fallback;
    if (clean.StartsWith("\"") && clean.EndsWith("\"") && clean.Length() >= 2)
        return clean.Mid(1, clean.Length() - 2);
    for (const auto &v : m_Variables)
    {
        if (v.Name == clean && v.Type == ESoundVarType::String)
            return v.StringValue;
    }
    return clean;
}

void SoundAssetEditor::ParseTScriptDSP(const TEString &inScript)
{
    auto extractVal = [&](const TEString &key, const TEString &defVal) -> TEString
    {
        int idx = inScript.Find(key);
        if (idx == -1) return defVal;
        int start = idx + (int)key.Length();
        int end = start;
        while (end < (int)inScript.Length())
        {
            char c = inScript[(size_t)end];
            if (c == ',' || c == ')' || c == ';' || c == '\n' || c == '\r')
                break;
            ++end;
        }
        return inScript.Mid((size_t)start, (size_t)(end - start)).Trim();
    };

    m_DSPConfig.Volume = ResolveFloatParam(extractVal("volume:", "0.8"), 0.8f);
    m_DSPConfig.Pitch = ResolveFloatParam(extractVal("pitch:", "1.0"), 1.0f);
    TEString loopStr = extractVal("loop:", "true");
    m_DSPConfig.Loop = (loopStr == "true" || loopStr == "1");
    m_DSPConfig.Waveform = extractVal("type:", "waveform");
    m_DSPConfig.FreqExpr = extractVal("freq:", "freq");
    m_DSPConfig.AttackExpr = extractVal("attack:", "attack");
    m_DSPConfig.DecayExpr = extractVal("decay:", "decay");
    m_DSPConfig.SustainExpr = extractVal("sustain:", "sustain");
    m_DSPConfig.ReleaseExpr = extractVal("release:", "release");
    m_DSPConfig.CutoffExpr = extractVal("cutoff:", "cutoff");
    m_DSPConfig.ResExpr = extractVal("res:", "resonance");
}

void SoundAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "SoundSynthesizerPlugin/PluginIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Background in Neon Teal / Dark Cyan
    dl.AddRectFilled(min, max, TIMEGUI_COL32(18, 90, 95, 230), 4.0f);

    TEVector2 cMin(min.x + pad, min.y + pad);
    TEVector2 cMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(cMin, cMax, TIMEGUI_COL32(12, 25, 28, 255), 2.0f);

    // Oscilloscope sine wave line
    float cy = (cMin.y + cMax.y) * 0.5f;
    float step = (cMax.x - cMin.x) / 16.0f;
    for (int i = 0; i < 16; ++i)
    {
        float x1 = cMin.x + i * step;
        float x2 = cMin.x + (i + 1) * step;
        float y1 = cy + Sin(i * 0.8f) * 6.0f;
        float y2 = cy + Sin((i + 1) * 0.8f) * 6.0f;
        dl.AddLine(TEVector2(x1, y1), TEVector2(x2, y2), TIMEGUI_COL32(0, 240, 210, 255), 2.0f);
    }
    */
}

void SoundAssetEditor::OnDrawViewport(const TEVector2 &size)
{
    // Tick live TScript-driven DSP synthesis if active
    if (m_IsPlaying)
    {
        TEString wf = ResolveStringParam(m_DSPConfig.Waveform, "Sine");
        if (wf.Equals("Saw", ESearchCase::IgnoreCase) || wf.Equals("Sawtooth", ESearchCase::IgnoreCase))
            m_SynthOsc.SetWaveform(EWaveformType::Sawtooth);
        else if (wf.Equals("Square", ESearchCase::IgnoreCase))
            m_SynthOsc.SetWaveform(EWaveformType::Square);
        else if (wf.Equals("Triangle", ESearchCase::IgnoreCase))
            m_SynthOsc.SetWaveform(EWaveformType::Triangle);
        else if (wf.Equals("Noise", ESearchCase::IgnoreCase) || wf.Equals("WhiteNoise", ESearchCase::IgnoreCase))
            m_SynthOsc.SetWaveform(EWaveformType::WhiteNoise);
        else
            m_SynthOsc.SetWaveform(EWaveformType::Sine);

        float freq = ResolveFloatParam(m_DSPConfig.FreqExpr, 440.0f) * Max(0.05f, m_DSPConfig.Pitch);
        m_SynthOsc.SetFrequency(freq);

        m_SynthEnv.SetAttackTime(ResolveFloatParam(m_DSPConfig.AttackExpr, 0.02f));
        m_SynthEnv.SetDecayTime(ResolveFloatParam(m_DSPConfig.DecayExpr, 0.15f));
        m_SynthEnv.SetSustainLevel(ResolveFloatParam(m_DSPConfig.SustainExpr, 0.75f));
        m_SynthEnv.SetReleaseTime(ResolveFloatParam(m_DSPConfig.ReleaseExpr, 0.3f));

        float cutoff = Max(40.0f, ResolveFloatParam(m_DSPConfig.CutoffExpr, 1800.0f));
        float res = Max(0.1f, ResolveFloatParam(m_DSPConfig.ResExpr, 0.7f));
        m_SynthFilter.SetParameters(EFilterType::LowPass12, cutoff, res, (float)DEFAULT_SAMPLE_RATE);

        float dt = 1.0f / (float)DEFAULT_SAMPLE_RATE;
        float gain = m_DSPConfig.Volume * m_MasterGain;

        constexpr int kBlocksPerFrame = 3;
        for (int b = 0; b < kBlocksPerFrame; ++b)
        {
            AudioBufferBlock oscBlock;
            m_SynthOsc.ProcessBlock((float)DEFAULT_SAMPLE_RATE, oscBlock);

            AudioBufferBlock envBlock;
            m_SynthEnv.ProcessBlock(dt, envBlock);

            for (uint32_t i = 0; i < AUDIO_BLOCK_SIZE; ++i)
            {
                oscBlock.Samples[i] *= envBlock.Samples[i];
            }

            AudioBufferBlock outBlock;
            m_SynthFilter.ProcessBlock(oscBlock, outBlock);
            for (uint32_t i = 0; i < AUDIO_BLOCK_SIZE; ++i)
            {
                outBlock.Samples[i] *= gain;
            }

            if (b == 0)
            {
                m_Oscilloscope.PushBlock(outBlock);
            }
            AudioEngine::SubmitPCMFrames(outBlock.Samples, AUDIO_BLOCK_SIZE, DEFAULT_SAMPLE_RATE, 1);
        }
    }

    TimeGUI::TextColored(TEColor(0.2f, 0.9f, 0.8f, 1.0f), "Live Audio Oscilloscope");
    TimeGUI::Separator();

    float scopeHeight = Max(80.0f, size.y - 40.0f);
    m_Oscilloscope.Draw(size.x, scopeHeight);
}

void SoundAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    EditorUtils::DrawSectionHeader("Sound DSP Transport");

    bool playClicked = m_IsPlaying
                           ? EditorUtils::DangerIconButton("Stop (Space)##SynthPlay", "Playback/StopIcon", TEVector2(-1.0f, 28.0f))
                           : EditorUtils::SuccessIconButton("Play (Space)##SynthPlay", "Playback/PlayButtonIcon", TEVector2(-1.0f, 28.0f));
    if (playClicked)
    {
        if (!AudioEngine::IsInitialized())
            AudioEngine::Initialize();
        m_IsPlaying = !m_IsPlaying;
        if (m_IsPlaying)
        {
            m_SynthOsc.Reset();
            m_SynthFilter.Reset();
            m_SynthEnv.TriggerAttack();
        }
        else
        {
            m_SynthEnv.Reset();
            AudioEngine::StopAll();
        }
    }

    TimeGUI::Spacing();
    TimeGUI::SliderFloat("Master Gain##SynthGain", &m_MasterGain, 0.0f, 2.0f, "%.2f");

    TimeGUI::Spacing();
    if (EditorUtils::PrimaryIconButton("Bake Audio to WAV##SynthBake", "Assets/Core/AudioIcon", TEVector2(-1.0f, 26.0f)))
    {
        m_BakingModal.Open(m_ActiveGraph);
    }
    m_BakingModal.Draw();

    TimeGUI::Spacing();
    EditorUtils::DrawSectionHeader("Variables & Parameters");
    TimeGUI::SameLine();
    EditorUtils::DrawHelpMarker("Reference these variable names in TScript (e.g. freq: freq, cutoff: cutoff). Edit values live while playing!");

    // Add new variable row
    TimeGUI::SetNextItemWidth(110.0f);
    TimeGUI::InputText("##NewSoundVarName", m_NewVarName);
    TimeGUI::SameLine();
    static TEString s_NewSoundVarType = "Float";
    TimeGUI::SetNextItemWidth(110.0f);
    EditorUtils::DrawTypePicker("##NewSoundVarType", s_NewSoundVarType, nullptr, TETypeFilter_All);
    TimeGUI::SameLine();
    if (TimeGUI::InvisibleButton("##AddSoundVarBtn", TEVector2(22.0f, 22.0f)))
    {
        if (!m_NewVarName.IsEmpty())
        {
            SoundSynthVariable nv;
            nv.Name = m_NewVarName;
            if (s_NewSoundVarType.Equals("Bool", ESearchCase::IgnoreCase))
                nv.Type = ESoundVarType::Bool;
            else if (s_NewSoundVarType.Equals("Float", ESearchCase::IgnoreCase) || s_NewSoundVarType.Equals("Double", ESearchCase::IgnoreCase) || s_NewSoundVarType.Equals("Int", ESearchCase::IgnoreCase))
                nv.Type = ESoundVarType::Float;
            else
                nv.Type = ESoundVarType::String;
            if (nv.Type == ESoundVarType::Float) nv.FloatValue = 1.0f;
            else if (nv.Type == ESoundVarType::String) nv.StringValue = "Sine";
            m_Variables.Add(nv);
        }
    }
    {
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 rMin = TimeGUI::GetItemRectMin();
        TEVector2 rMax = TimeGUI::GetItemRectMax();
        TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
        UIIconAtlas::Get().DrawIcon(dl, "UI/AddIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                    TEVector2(center.x + 6.0f, center.y + 6.0f), TIMEGUI_COL32(90, 220, 140, 255));
    }

    TimeGUI::Separator();

    int removeIdx = -1;
    for (size_t i = 0; i < m_Variables.Num(); ++i)
    {
        auto &v = m_Variables[i];
        TimeGUI::PushID((int)i + 900);

        TimeGUI::SetNextItemWidth(95.0f);
        TimeGUI::InputText("##VName", v.Name);
        TimeGUI::SameLine();

        TimeGUI::SetNextItemWidth(-32.0f);
        if (v.Type == ESoundVarType::Float)
        {
            TimeGUI::DragFloat("##VFloat", &v.FloatValue, 1.0f, 0.0f, 20000.0f, "%.2f");
        }
        else if (v.Type == ESoundVarType::Bool)
        {
            TimeGUI::Checkbox("##VBool", &v.BoolValue);
        }
        else
        {
            TimeGUI::InputText("##VStr", v.StringValue);
        }

        TimeGUI::SameLine();
        if (TimeGUI::InvisibleButton("##VDel", TEVector2(20.0f, 20.0f)))
        {
            removeIdx = (int)i;
        }
        {
            TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.0f, center.y - 6.0f),
                                        TEVector2(center.x + 6.0f, center.y + 6.0f), TIMEGUI_COL32(235, 95, 95, 255));
        }

        TimeGUI::PopID();
    }
    if (removeIdx >= 0)
    {
        m_Variables.RemoveAt((size_t)removeIdx);
    }
}

void SoundAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    if (outScript.IsEmpty())
    {
        outScript = "// TimeEngine DSP Sound Cue Script\n"
                    "sound_cue GeneratedSound {\n"
                    "    volume: 1.0;\n"
                    "    pitch: 1.0;\n"
                    "    loop: false;\n"
                    "\n"
                    "    dsp_chain {\n"
                    "        oscillator(type: \"Sine\", freq: 440.0);\n"
                    "        adsr(attack: 0.05, decay: 0.1, sustain: 0.7, release: 0.3);\n"
                    "        filter(type: \"LowPass\", cutoff: 1200.0, res: 0.5);\n"
                    "    }\n"
                    "}\n";
    }
}

bool SoundAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    ParseTScriptDSP(inScript);

    // Sync DSP SoundGraph from script
    if (m_ActiveGraph && m_Evaluator)
    {
        m_ActiveGraph->Clear();
        auto osc = CreateRef<OscillatorNode>();
        if (inScript.Contains("Saw")) osc->SetWaveform(EWaveformType::Sawtooth);
        else if (inScript.Contains("Square")) osc->SetWaveform(EWaveformType::Square);
        else if (inScript.Contains("Triangle")) osc->SetWaveform(EWaveformType::Triangle);
        else osc->SetWaveform(EWaveformType::Sine);

        auto out = CreateRef<AudioOutputNode>();
        m_ActiveGraph->AddNode(osc);
        m_ActiveGraph->AddNode(out);
        if (!osc->GetOutputs().IsEmpty() && out->GetInputs().Num() >= 2)
        {
            m_ActiveGraph->ConnectPins(osc->GetOutputs()[0].ID, out->GetInputs()[0].ID);
            m_ActiveGraph->ConnectPins(osc->GetOutputs()[0].ID, out->GetInputs()[1].ID);
        }
        m_Evaluator->SetGraph(m_ActiveGraph);
    }

    if (outGraph.GetNodes().IsEmpty())
    {
        GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor(1.0f, 1.0f, 1.0f, 1.0f));
        GraphPinType floatType(GraphPinKind::Float, "Float", TEColor(0.4f, 0.8f, 0.3f, 1.0f));
        GraphPinType audioType(GraphPinKind::Custom, "Audio", TEColor(0.2f, 0.9f, 0.85f, 1.0f));

        auto oscNode = CreateRef<GraphNode>();
        oscNode->ID = 1;
        oscNode->Title = "Oscillator (Sine)";
        oscNode->NodeType = "OscillatorNode";
        oscNode->Position = TEVector2(80.0f, 120.0f);
        oscNode->InputPins.Add(GraphPin(101, 1, "Freq", floatType, PinDirection::Input));
        oscNode->OutputPins.Add(GraphPin(102, 1, "Audio Out", audioType, PinDirection::Output));

        auto envNode = CreateRef<GraphNode>();
        envNode->ID = 2;
        envNode->Title = "ADSR Envelope";
        envNode->NodeType = "EnvelopeNode";
        envNode->Position = TEVector2(80.0f, 280.0f);
        envNode->InputPins.Add(GraphPin(201, 2, "Gate", flowType, PinDirection::Input));
        envNode->OutputPins.Add(GraphPin(202, 2, "Env Out", floatType, PinDirection::Output));

        auto filterNode = CreateRef<GraphNode>();
        filterNode->ID = 3;
        filterNode->Title = "LowPass Filter";
        filterNode->NodeType = "FilterNode";
        filterNode->Position = TEVector2(320.0f, 120.0f);
        filterNode->InputPins.Add(GraphPin(301, 3, "Audio In", audioType, PinDirection::Input));
        filterNode->InputPins.Add(GraphPin(302, 3, "Cutoff Mod", floatType, PinDirection::Input));
        filterNode->OutputPins.Add(GraphPin(303, 3, "Audio Out", audioType, PinDirection::Output));

        auto outNode = CreateRef<GraphNode>();
        outNode->ID = 4;
        outNode->Title = "Audio Output";
        outNode->NodeType = "AudioOutputNode";
        outNode->Position = TEVector2(560.0f, 120.0f);
        outNode->InputPins.Add(GraphPin(401, 4, "Left In", audioType, PinDirection::Input));
        outNode->InputPins.Add(GraphPin(402, 4, "Right In", audioType, PinDirection::Input));

        outGraph.GetNodes().Add(oscNode);
        outGraph.GetNodes().Add(envNode);
        outGraph.GetNodes().Add(filterNode);
        outGraph.GetNodes().Add(outNode);

        outGraph.GetConnections().Add(GraphConnection(1, 1, 102, 3, 301));
        outGraph.GetConnections().Add(GraphConnection(2, 3, 303, 4, 401));
    }
    return true;
}

TE_REGISTER_ASSET_EDITOR(SoundAssetEditor);
