#include "PreRequisites.h"
#include "SoundSynthAssetEditor.hpp"
#include "TimeGUI.hpp"
#include <math.h>

// =========================================================================
// SoundSynthAssetEditor
// =========================================================================
SoundSynthAssetEditor::SoundSynthAssetEditor()
{
    m_ScopeBuffer.Resize(512 * 2);
    m_Engine.Prepare(ESynthQualityTier::High);
}

TEString SoundSynthAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "SoundSynth: " + name +
           "\n"
           "EngineMode: Unison\n"
           "Waveform: Sawtooth\n"
           "UnisonVoices: 5\n"
           "UnisonDetuneCents: 14.0\n"
           "StereoSpread: 0.8\n"
           "Attack: 0.15\n"
           "Decay: 0.30\n"
           "Sustain: 0.85\n"
           "Release: 0.65\n"
           "FilterType: LowPass\n"
           "FilterCutoff: 2400.0\n"
           "FilterResonance: 0.8\n"
           "ReverbRoomSize: 0.85\n"
           "ReverbMix: 0.40\n"
           "MasterGain: 0.80\n"
           "---TSCRIPT---\n"
           "on_ready() {\n"
           "    // Dynamic filter swell on note trigger\n"
           "}\n";
}

void SoundSynthAssetEditor::EnsureLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        m_LoadedPath = tab.AssetPath;
        m_Engine.LoadFromFile(tab.AssetPath);
        m_Engine.Prepare(m_Engine.Config.QualityTier);
    }
}

void SoundSynthAssetEditor::RenderPreviewWaveform() { m_Engine.RenderStereoInterleaved(m_ScopeBuffer, 512); }

void SoundSynthAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    // Transport Bar
    if (TimeGUI::Button("Play Note"))
    {
        m_Engine.NoteOn(m_LastMidiNote, 0.9f);
        m_IsAuditioning = true;
        RenderPreviewWaveform();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Stop"))
    {
        m_Engine.AllNotesOff();
        m_IsAuditioning = false;
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Bake .WAV"))
    {
        if (!tab.AssetPath.IsEmpty())
            m_Engine.BakeNoteToWav(tab.AssetPath + ".wav", m_LastMidiNote, 2.5f);
    }
    TimeGUI::SameLine();
    const char *tiers[] = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    int32 tierIdx = static_cast<int32>(m_Engine.Config.QualityTier);
    if (TimeGUI::Combo("Quality", &tierIdx, tiers, 5))
    {
        m_Engine.Prepare(static_cast<ESynthQualityTier>(tierIdx));
    }

    if (m_IsAuditioning)
        RenderPreviewWaveform();

    // Live Stereo Oscilloscope
    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 scopeH = 110.0f;
    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TEVector2 maxPos(pos.x + (avail.x > 100.0f ? avail.x : 300.0f), pos.y + scopeH);
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    {
        uint32 bgCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.06f, 0.07f, 0.10f, 1.0f));
        uint32 gridCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.18f, 0.22f, 0.30f, 0.6f));
        uint32 waveLCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.25f, 0.85f, 1.0f, 1.0f));
        uint32 waveRCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.95f, 0.55f, 0.20f, 0.85f));
        dl.AddRectFilled(pos, maxPos, bgCol, 4.0f);
        float32 midY = (pos.y + maxPos.y) * 0.5f;
        dl.AddLine(TEVector2(pos.x, midY), TEVector2(maxPos.x, midY), gridCol, 1.0f);

        float32 w = maxPos.x - pos.x;
        uint32 frames = static_cast<uint32>(m_ScopeBuffer.Size() / 2);
        if (frames > 2)
        {
            for (uint32 i = 1; i < frames; i += 2)
            {
                float32 x0 = pos.x + (static_cast<float32>(i - 1) / static_cast<float32>(frames)) * w;
                float32 x1 = pos.x + (static_cast<float32>(i) / static_cast<float32>(frames)) * w;
                float32 y0L = midY - m_ScopeBuffer[(i - 1) * 2 + 0] * (scopeH * 0.42f);
                float32 y1L = midY - m_ScopeBuffer[i * 2 + 0] * (scopeH * 0.42f);
                float32 y0R = midY - m_ScopeBuffer[(i - 1) * 2 + 1] * (scopeH * 0.42f);
                float32 y1R = midY - m_ScopeBuffer[i * 2 + 1] * (scopeH * 0.42f);
                dl.AddLine(TEVector2(x0, y0L), TEVector2(x1, y1L), waveLCol, 1.5f);
                dl.AddLine(TEVector2(x0, y0R), TEVector2(x1, y1R), waveRCol, 1.2f);
            }
        }
    }
    TimeGUI::Dummy(TEVector2(avail.x, scopeH + 6.0f));

    // Interactive Virtual Piano Keyboard (Octave C1-C6)
    TimeGUI::Text("Virtual Piano (Octave %d)", m_Octave);
    TimeGUI::SameLine();
    if (TimeGUI::Button("-Oct") && m_Octave > 1)
        m_Octave--;
    TimeGUI::SameLine();
    if (TimeGUI::Button("+Oct") && m_Octave < 6)
        m_Octave++;

    static const char *kNoteLabels[13] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "C+"};
    for (int32 i = 0; i < 13; ++i)
    {
        if (i > 0)
            TimeGUI::SameLine();
        if (TimeGUI::Button(kNoteLabels[i]))
        {
            m_LastMidiNote = (m_Octave + 1) * 12 + i;
            m_Engine.NoteOn(m_LastMidiNote, 0.9f);
            m_IsAuditioning = true;
            RenderPreviewWaveform();
        }
    }
}

void SoundSynthAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);
    TimeGUI::Text("Synthesis Engine");
    const char *engines[] = {"Unison (SuperSaw)", "FM Synthesis", "Additive Pipe Organ", "Karplus-Strong"};
    int32 engIdx = static_cast<int32>(m_Engine.Config.EngineMode);
    if (TimeGUI::Combo("Engine Mode", &engIdx, engines, 4))
        m_Engine.Config.EngineMode = static_cast<ESynthEngineMode>(engIdx);

    const char *waves[] = {"Sine", "Square", "Sawtooth", "Triangle", "WhiteNoise", "PinkNoise"};
    int32 wfIdx = static_cast<int32>(m_Engine.Config.Waveform);
    if (TimeGUI::Combo("Waveform", &wfIdx, waves, 6))
        m_Engine.Config.Waveform = static_cast<EOscWaveform>(wfIdx);

    int32 uni = static_cast<int32>(m_Engine.Config.UnisonVoices);
    if (TimeGUI::SliderInt("Unison Voices", &uni, 1, 7))
        m_Engine.Config.UnisonVoices = static_cast<uint32>(uni);
    TimeGUI::SliderFloat("Unison Detune (cents)", &m_Engine.Config.UnisonDetuneCents, 0.0f, 50.0f);
    TimeGUI::SliderFloat("Stereo Spread", &m_Engine.Config.StereoSpread, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Sub-Osc Mix", &m_Engine.Config.SubOscMix, 0.0f, 1.0f);

    TimeGUI::Separator();
    TimeGUI::Text("ADSR Envelope");
    TimeGUI::SliderFloat("Attack", &m_Engine.Config.Attack, 0.002f, 3.0f);
    TimeGUI::SliderFloat("Decay", &m_Engine.Config.Decay, 0.01f, 3.0f);
    TimeGUI::SliderFloat("Sustain", &m_Engine.Config.Sustain, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Release", &m_Engine.Config.Release, 0.01f, 5.0f);

    TimeGUI::Separator();
    TimeGUI::Text("Filter & Cathedral Mastering FX");
    TimeGUI::SliderFloat("Filter Cutoff (Hz)", &m_Engine.Config.FilterCutoff, 60.0f, 16000.0f);
    TimeGUI::SliderFloat("Filter Resonance", &m_Engine.Config.FilterResonance, 0.3f, 8.0f);
    TimeGUI::SliderFloat("Tube Drive", &m_Engine.Config.Drive, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Chorus Mix", &m_Engine.Config.ChorusMix, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Delay Mix", &m_Engine.Config.DelayMix, 0.0f, 0.8f);
    TimeGUI::SliderFloat("Cathedral Reverb Room", &m_Engine.Config.ReverbRoomSize, 0.1f, 0.99f);
    TimeGUI::SliderFloat("Cathedral Reverb Mix", &m_Engine.Config.ReverbMix, 0.0f, 0.95f);
    TimeGUI::SliderFloat("Master Gain", &m_Engine.Config.MasterGain, 0.0f, 1.5f);
}

void SoundSynthAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    DrawVariableContainer(tab, state);
    TimeGUI::Separator();
    if (TimeGUI::CollapsingHeader("Synth Parameters"))
    {
        OnDrawInspector(tab, state);
    }
}

// =========================================================================
// SoundScoreAssetEditor
// =========================================================================
SoundScoreAssetEditor::SoundScoreAssetEditor() { m_Score.Prepare(ESynthQualityTier::High); }

TEString SoundScoreAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "SoundScore: " + name +
           "\n"
           "BPM: 72.0\n"
           "TimeSignature: 4/4\n"
           "Key: A Minor\n"
           "DurationBeats: 32.0\n"
           "Track: Brass | Resources/Assets/Audio/Synth/Inst_CinematicBrass.teasset | 0.90 | 0.0 | 0.55\n"
           "Track: Organ | Resources/Assets/Audio/Synth/Inst_CathedralOrgan.teasset | 0.80 | -0.1 | 0.65\n"
           "---TSCRIPT---\n"
           "on_ready() {\n"
           "    // Compose grand multi-track cinematic music here\n"
           "}\n";
}

void SoundScoreAssetEditor::EnsureLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        m_LoadedPath = tab.AssetPath;
        m_Score.LoadFromFile(tab.AssetPath);
    }
}

void SoundScoreAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);
    if (TimeGUI::Button(m_IsPlaying ? "Pause Score" : "Play Score"))
        m_IsPlaying = !m_IsPlaying;
    TimeGUI::SameLine();
    if (TimeGUI::Button("Stop"))
    {
        m_IsPlaying = false;
        m_PlayheadBeat = 0.0f;
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("Bake Stereo .WAV"))
    {
        if (!tab.AssetPath.IsEmpty())
            m_Score.BakeScoreToWav(tab.AssetPath + ".wav");
    }
    TimeGUI::Text("BPM: %.1f | Key: %s | Tracks: %d", m_Score.Config.BPM, m_Score.Config.MusicalKey.c_str(),
                  static_cast<int32>(m_Score.Config.Tracks.Size()));
}

void SoundScoreAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);
    TimeGUI::SliderFloat("BPM", &m_Score.Config.BPM, 30.0f, 220.0f);
    TimeGUI::SliderFloat("Duration (Beats)", &m_Score.Config.DurationBeats, 4.0f, 256.0f);
    TimeGUI::Separator();
    TimeGUI::Text("Multi-Track Mixer");
    for (size_t i = 0; i < m_Score.Config.Tracks.Size(); ++i)
    {
        SoundTrackConfig &t = m_Score.Config.Tracks[i];
        TimeGUI::Text("%s (%s)", t.TrackName.c_str(), t.InstrumentAssetPath.c_str());
        TimeGUI::SliderFloat(("Gain##" + t.TrackName).c_str(), &t.Gain, 0.0f, 1.5f);
        TimeGUI::SliderFloat(("Pan##" + t.TrackName).c_str(), &t.Pan, -1.0f, 1.0f);
        TimeGUI::Checkbox(("Mute##" + t.TrackName).c_str(), &t.Muted);
    }
}

void SoundScoreAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    DrawVariableContainer(tab, state);
    TimeGUI::Separator();
    if (TimeGUI::CollapsingHeader("Score Parameters"))
    {
        OnDrawInspector(tab, state);
    }
}

// =========================================================================
// SoundModuleAssetEditor
// =========================================================================
TEString SoundModuleAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "SoundModule: " + name +
           "\n"
           "---TSCRIPT---\n"
           "on_update(float dt) {\n"
           "    // Reusable DSP / music modulation logic\n"
           "}\n";
}

void SoundModuleAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextColored(TEVector4(0.45f, 0.78f, 1.0f, 1.0f), "Sound Module");
    static const char *kCategories[] = {"Oscillator", "Filter", "Envelope", "Modulation", "Effect", "Sequencer"};
    TimeGUI::Combo("Category", &m_ModuleCategoryIndex, kCategories, 6);
    TimeGUI::Separator();
    DrawVariableContainer(tab, state);
}

// =========================================================================
// SoundParamCollectionAssetEditor
// =========================================================================
TEString SoundParamCollectionAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "SoundParamCollection: " + name +
           "\n"
           "Property: CombatIntensity|Float|0.0\n"
           "Property: Underwater|Float|0.0\n";
}
