#include "PreRequisites.h"
#include "Audio/AudioEngine.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/Traits/AssetEditorTraits.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "EngineTypes/TEMap.hpp"
#include "MathUtils.hpp"
#include "SoundModuleAsset.hpp"
#include "SoundParamCollectionAsset.hpp"
#include "SoundScoreAsset.hpp"
#include "SoundSynthAsset.hpp"
#include "TimeGUI.hpp"

struct SoundSynthTabState
{
    SoundSynthEngine Engine;
    TEString LoadedPath;
    TEArray<float32> ScopeBuffer;
    int32 Octave = 3;
    int32 LastMidiNote = 48;
    bool IsAuditioning = false;
    float32 FrameAccumulatorSec = 0.0f;
};

struct SoundScoreTabState
{
    SoundScoreEngine Score;
    TEString LoadedPath;
    TEArray<float32> RenderedStereo;
    uint32 RenderedSampleRate = 44100;
    size_t PlaybackFrameCursor = 0;
    float32 PlayheadBeat = 0.0f;
    bool IsPlaying = false;
};

static TEMap<TEString, TERef<SoundSynthTabState>> &GetSoundSynthTabs()
{
    static TEMap<TEString, TERef<SoundSynthTabState>> s_States;
    return s_States;
}

static TEMap<TEString, TERef<SoundScoreTabState>> &GetSoundScoreTabs()
{
    static TEMap<TEString, TERef<SoundScoreTabState>> s_States;
    return s_States;
}

static TEMap<TEString, int32> &GetSoundModuleCategories()
{
    static TEMap<TEString, int32> s_Categories;
    return s_Categories;
}

static SoundSynthTabState &EnsureSoundSynthLoaded(AssetEditorTabComponent &tab)
{
    TEMap<TEString, TERef<SoundSynthTabState>> &map = GetSoundSynthTabs();
    TERef<SoundSynthTabState> *found = map.Find(tab.AssetPath);
    if (!found || !*found)
    {
        TERef<SoundSynthTabState> st = CreateRef<SoundSynthTabState>();
        st->ScopeBuffer.Resize(512 * 2);
        st->Engine.Prepare(ESynthQualityTier::High);
        map[tab.AssetPath] = st;
        found = map.Find(tab.AssetPath);
    }
    SoundSynthTabState &ss = **found;
    if (!tab.AssetPath.IsEmpty() && ss.LoadedPath != tab.AssetPath)
    {
        ss.LoadedPath = tab.AssetPath;
        ss.Engine.LoadFromFile(tab.AssetPath);
        ss.Engine.Prepare(ss.Engine.Config.QualityTier);
    }
    return ss;
}

static SoundScoreTabState &EnsureSoundScoreLoaded(AssetEditorTabComponent &tab)
{
    TEMap<TEString, TERef<SoundScoreTabState>> &map = GetSoundScoreTabs();
    TERef<SoundScoreTabState> *found = map.Find(tab.AssetPath);
    if (!found || !*found)
    {
        TERef<SoundScoreTabState> st = CreateRef<SoundScoreTabState>();
        st->Score.Prepare(ESynthQualityTier::High);
        map[tab.AssetPath] = st;
        found = map.Find(tab.AssetPath);
    }
    SoundScoreTabState &sc = **found;
    if (!tab.AssetPath.IsEmpty() && sc.LoadedPath != tab.AssetPath)
    {
        sc.LoadedPath = tab.AssetPath;
        sc.Score.LoadFromFile(tab.AssetPath);
    }
    return sc;
}

static TEString CreateSoundSynthDefaultTemplate(const TEString &name)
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

static void SoundSynthOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    SoundSynthTabState &ss = EnsureSoundSynthLoaded(tab);

    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button("Play Note"))
    {
        if (!AudioEngine::IsInitialized())
            AudioEngine::Initialize();
        ss.Engine.NoteOn(ss.LastMidiNote, 0.9f);
        ss.IsAuditioning = true;
        ss.FrameAccumulatorSec = 0.0f;
        ss.Engine.RenderStereoInterleaved(ss.ScopeBuffer, 512);
        AudioEngine::SubmitPCMFramesForBus(ss.ScopeBuffer.Data(), 512, ss.Engine.GetSampleRate(), 2, "SFX");
    }
    if (TimeGUI::Button("Stop"))
    {
        ss.Engine.AllNotesOff();
        ss.IsAuditioning = false;
        AudioEngine::StopBus("SFX");
    }
    if (TimeGUI::Button("Bake .WAV"))
    {
        if (!tab.AssetPath.IsEmpty())
            ss.Engine.BakeNoteToWav(tab.AssetPath + ".wav", ss.LastMidiNote, 2.5f);
    }
    TEArray<TEString> tiers = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    int32 tierIdx = static_cast<int32>(ss.Engine.Config.QualityTier);
    if (TimeGUI::Combo("Quality", &tierIdx, tiers))
    {
        ss.Engine.Prepare(static_cast<ESynthQualityTier>(tierIdx));
    }
    TimeGUI::EndRow();

    if (ss.IsAuditioning)
    {
        const uint32 sr = ss.Engine.GetSampleRate();
        ss.FrameAccumulatorSec += Clamp(TimeGUI::GetDeltaTime(), 0.0f, 0.1f);
        uint32 framesToRender = static_cast<uint32>(ss.FrameAccumulatorSec * static_cast<float32>(sr));
        if (framesToRender >= 256)
        {
            if (framesToRender > 4096)
                framesToRender = 4096;
            ss.FrameAccumulatorSec = 0.0f;
            if (ss.ScopeBuffer.Size() < static_cast<size_t>(framesToRender) * 2)
                ss.ScopeBuffer.Resize(static_cast<size_t>(framesToRender) * 2);
            ss.Engine.RenderStereoInterleaved(ss.ScopeBuffer, framesToRender);
            AudioEngine::SubmitPCMFramesForBus(ss.ScopeBuffer.Data(), framesToRender, sr, 2, "SFX");
            if (ss.Engine.GetActiveVoiceCount() == 0)
                ss.IsAuditioning = false;
        }
    }

    TEVector2 avail = TimeGUI::GetAvailableRegion();
    float32 scopeW = avail.x > 100.0f ? avail.x : 300.0f;
    float32 scopeH = 110.0f;
    TimeGUI::InvisibleButton("##SynthScope", TEVector2(scopeW, scopeH));
    TEVector4 scopeRect = TimeGUI::GetItemRect();
    TEVector2 pos(scopeRect.x, scopeRect.y);
    TEVector2 maxPos(scopeRect.x + (scopeRect.z > 1.0f ? scopeRect.z : scopeW),
                     scopeRect.y + (scopeRect.w > 1.0f ? scopeRect.w : scopeH));
    TimeGUIDrawList dl = TimeGUI::GetDrawList();
    {
        TEColor bgCol(0.06f, 0.07f, 0.10f, 1.0f);
        TEColor gridCol(0.18f, 0.22f, 0.30f, 0.6f);
        TEColor waveLCol(0.25f, 0.85f, 1.0f, 1.0f);
        TEColor waveRCol(0.95f, 0.55f, 0.20f, 0.85f);
        dl.AddRectFilled(pos, maxPos, bgCol, 4.0f);
        float32 midY = (pos.y + maxPos.y) * 0.5f;
        dl.AddLine(TEVector2(pos.x, midY), TEVector2(maxPos.x, midY), gridCol, 1.0f);

        float32 w = maxPos.x - pos.x;
        uint32 frames = static_cast<uint32>(ss.ScopeBuffer.Size() / 2);
        if (frames > 2)
        {
            for (uint32 i = 1; i < frames; i += 2)
            {
                float32 x0 = pos.x + (static_cast<float32>(i - 1) / static_cast<float32>(frames)) * w;
                float32 x1 = pos.x + (static_cast<float32>(i) / static_cast<float32>(frames)) * w;
                float32 y0L = midY - ss.ScopeBuffer[(i - 1) * 2 + 0] * (scopeH * 0.42f);
                float32 y1L = midY - ss.ScopeBuffer[i * 2 + 0] * (scopeH * 0.42f);
                float32 y0R = midY - ss.ScopeBuffer[(i - 1) * 2 + 1] * (scopeH * 0.42f);
                float32 y1R = midY - ss.ScopeBuffer[i * 2 + 1] * (scopeH * 0.42f);
                dl.AddLine(TEVector2(x0, y0L), TEVector2(x1, y1L), waveLCol, 1.5f);
                dl.AddLine(TEVector2(x0, y0R), TEVector2(x1, y1R), waveRCol, 1.2f);
            }
        }
    }
    TimeGUI::Spacer(6.0f);

    TimeGUI::BeginRow(6.0f);
    TimeGUI::Text(TEString::Format("Virtual Piano (Octave %d)", ss.Octave));
    if (TimeGUI::Button("-Oct") && ss.Octave > 1)
        ss.Octave--;
    if (TimeGUI::Button("+Oct") && ss.Octave < 6)
        ss.Octave++;
    TimeGUI::EndRow();

    static const char *kNoteLabels[13] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "C+"};
    const float32 pianoAvailW = TimeGUI::GetAvailableRegion().x;
    const float32 keyGap = 2.0f;
    const float32 keyW = Max(16.0f, (pianoAvailW - keyGap * 12.0f) / 13.0f);
    TimeGUI::BeginRow(keyGap);
    for (int32 i = 0; i < 13; ++i)
    {
        if (TimeGUI::Button(kNoteLabels[i], TEVector2(keyW, 24.0f)))
        {
            if (!AudioEngine::IsInitialized())
                AudioEngine::Initialize();
            ss.LastMidiNote = (ss.Octave + 1) * 12 + i;
            ss.Engine.NoteOn(ss.LastMidiNote, 0.9f);
            ss.IsAuditioning = true;
            ss.FrameAccumulatorSec = 0.0f;
            ss.Engine.RenderStereoInterleaved(ss.ScopeBuffer, 512);
            AudioEngine::SubmitPCMFramesForBus(ss.ScopeBuffer.Data(), 512, ss.Engine.GetSampleRate(), 2, "SFX");
        }
    }
    TimeGUI::EndRow();
}

static void SoundSynthOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    SoundSynthTabState &ss = EnsureSoundSynthLoaded(tab);
    TimeGUI::Text("Synthesis Engine");
    TEArray<TEString> engines = {"Unison (SuperSaw)", "FM Synthesis", "Additive Pipe Organ", "Karplus-Strong"};
    int32 engIdx = static_cast<int32>(ss.Engine.Config.EngineMode);
    if (TimeGUI::Combo("Engine Mode", &engIdx, engines))
        ss.Engine.Config.EngineMode = static_cast<ESynthEngineMode>(engIdx);

    TEArray<TEString> waves = {"Sine", "Square", "Sawtooth", "Triangle", "WhiteNoise", "PinkNoise"};
    int32 wfIdx = static_cast<int32>(ss.Engine.Config.Waveform);
    if (TimeGUI::Combo("Waveform", &wfIdx, waves))
        ss.Engine.Config.Waveform = static_cast<EOscWaveform>(wfIdx);

    int32 uni = static_cast<int32>(ss.Engine.Config.UnisonVoices);
    if (TimeGUI::SliderInt("Unison Voices", &uni, 1, 7))
        ss.Engine.Config.UnisonVoices = static_cast<uint32>(uni);
    TimeGUI::SliderFloat("Unison Detune (cents)", &ss.Engine.Config.UnisonDetuneCents, 0.0f, 50.0f);
    TimeGUI::SliderFloat("Stereo Spread", &ss.Engine.Config.StereoSpread, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Sub-Osc Mix", &ss.Engine.Config.SubOscMix, 0.0f, 1.0f);

    TimeGUI::Separator();
    TimeGUI::Text("ADSR Envelope");
    TimeGUI::SliderFloat("Attack", &ss.Engine.Config.Attack, 0.002f, 3.0f);
    TimeGUI::SliderFloat("Decay", &ss.Engine.Config.Decay, 0.01f, 3.0f);
    TimeGUI::SliderFloat("Sustain", &ss.Engine.Config.Sustain, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Release", &ss.Engine.Config.Release, 0.01f, 5.0f);

    TimeGUI::Separator();
    TimeGUI::Text("Filter & Cathedral Mastering FX");
    TimeGUI::SliderFloat("Filter Cutoff (Hz)", &ss.Engine.Config.FilterCutoff, 60.0f, 16000.0f);
    TimeGUI::SliderFloat("Filter Resonance", &ss.Engine.Config.FilterResonance, 0.3f, 8.0f);
    TimeGUI::SliderFloat("Tube Drive", &ss.Engine.Config.Drive, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Chorus Mix", &ss.Engine.Config.ChorusMix, 0.0f, 1.0f);
    TimeGUI::SliderFloat("Delay Mix", &ss.Engine.Config.DelayMix, 0.0f, 0.8f);
    TimeGUI::SliderFloat("Cathedral Reverb Room", &ss.Engine.Config.ReverbRoomSize, 0.1f, 0.99f);
    TimeGUI::SliderFloat("Cathedral Reverb Mix", &ss.Engine.Config.ReverbMix, 0.0f, 0.95f);
    TimeGUI::SliderFloat("Master Gain", &ss.Engine.Config.MasterGain, 0.0f, 1.5f);
}

static TEString CreateSoundScoreDefaultTemplate(const TEString &name)
{
    return "SoundScore: " + name +
           "\n"
           "BPM: 72.0\n"
           "TimeSignature: 4/4\n"
           "Key: A Minor\n"
           "DurationBeats: 16.0\n"
           "Track: Brass | Samples/SampleShowcase/TScript/Assets/Audio/Synth/Inst_CinematicBrass.teasset | "
           "0.90 | 0.0 | 0.55\n"
           "Track: Organ | Samples/SampleShowcase/TScript/Assets/Audio/Synth/Inst_CathedralOrgan.teasset | "
           "0.80 | -0.1 | 0.65\n"
           "Note: Organ | A3 | 0.0 | 4.0 | 0.75\n"
           "Chord: Brass | A2,E3,A3 | 4.0 | 8.0 | 0.85\n"
           "Automation: Brass | FilterCutoff | 4.0 | 12.0 | 600.0 | 3800.0\n"
           "---TSCRIPT---\n"
           "on_ready() {\n"
           "    // Compose grand multi-track cinematic music here\n"
           "}\n";
}

static void SoundScoreOnDrawPreview(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    SoundScoreTabState &sc = EnsureSoundScoreLoaded(tab);
    TimeGUI::BeginRow(6.0f);
    if (TimeGUI::Button(sc.IsPlaying ? "Pause Score" : "Play Score"))
    {
        if (!sc.IsPlaying)
        {
            if (!AudioEngine::IsInitialized())
                AudioEngine::Initialize();
            if (sc.RenderedStereo.IsEmpty() || sc.PlaybackFrameCursor >= (sc.RenderedStereo.Size() / 2))
            {
                sc.RenderedStereo.Clear();
                sc.PlaybackFrameCursor = 0;
                sc.PlayheadBeat = 0.0f;
                sc.Score.RenderScoreStereo(sc.RenderedStereo, sc.RenderedSampleRate);
            }
            sc.IsPlaying = !sc.RenderedStereo.IsEmpty();
        }
        else
        {
            sc.IsPlaying = false;
        }
    }
    if (TimeGUI::Button("Stop"))
    {
        sc.IsPlaying = false;
        sc.PlayheadBeat = 0.0f;
        sc.PlaybackFrameCursor = 0;
        AudioEngine::StopBus("Music");
    }
    if (TimeGUI::Button("Bake Stereo .WAV"))
    {
        if (!tab.AssetPath.IsEmpty())
            sc.Score.BakeScoreToWav(tab.AssetPath + ".wav");
    }
    TimeGUI::EndRow();

    if (sc.IsPlaying && !sc.RenderedStereo.IsEmpty())
    {
        const size_t totalFrames = sc.RenderedStereo.Size() / 2;
        const float32 dt = Clamp(TimeGUI::GetDeltaTime(), 0.0f, 0.1f);
        uint32 chunkFrames = static_cast<uint32>(dt * static_cast<float32>(sc.RenderedSampleRate));
        if (chunkFrames > 0 && sc.PlaybackFrameCursor < totalFrames)
        {
            size_t remaining = totalFrames - sc.PlaybackFrameCursor;
            if (chunkFrames > remaining)
                chunkFrames = static_cast<uint32>(remaining);
            AudioEngine::SubmitPCMFramesForBus(sc.RenderedStereo.Data() + sc.PlaybackFrameCursor * 2, chunkFrames,
                                               sc.RenderedSampleRate, 2, "Music");
            sc.PlaybackFrameCursor += chunkFrames;
            float32 elapsedSec =
                static_cast<float32>(sc.PlaybackFrameCursor) / static_cast<float32>(Max(1u, sc.RenderedSampleRate));
            sc.PlayheadBeat = elapsedSec * (sc.Score.Config.BPM / 60.0f);
        }
        if (sc.PlaybackFrameCursor >= totalFrames)
        {
            sc.IsPlaying = false;
            sc.PlaybackFrameCursor = 0;
        }
    }

    TimeGUI::Text(TEString::Format("BPM: %.1f | Key: %s | Beat: %.1f / %.1f | Tracks: %d | Events: %d | Auto: %d",
                                   sc.Score.Config.BPM, sc.Score.Config.MusicalKey.c_str(), sc.PlayheadBeat,
                                   sc.Score.Config.DurationBeats, static_cast<int32>(sc.Score.Config.Tracks.Size()),
                                   static_cast<int32>(sc.Score.Config.Events.Size()),
                                   static_cast<int32>(sc.Score.Config.Automations.Size())));
}

static void SoundScoreOnDrawInspector(AssetEditorTabComponent &tab, DualViewTabState &state)
{
    (void)state;
    SoundScoreTabState &sc = EnsureSoundScoreLoaded(tab);
    TimeGUI::SliderFloat("BPM", &sc.Score.Config.BPM, 30.0f, 220.0f);
    TimeGUI::SliderFloat("Duration (Beats)", &sc.Score.Config.DurationBeats, 4.0f, 256.0f);
    TimeGUI::Separator();
    TimeGUI::Text("Multi-Track Mixer");
    for (size_t i = 0; i < sc.Score.Config.Tracks.Size(); ++i)
    {
        SoundTrackConfig &t = sc.Score.Config.Tracks[i];
        TimeGUI::Text(TEString::Format("%s (%s)", t.TrackName.c_str(), t.InstrumentAssetPath.c_str()));
        TimeGUI::SliderFloat("Gain##" + t.TrackName, &t.Gain, 0.0f, 1.5f);
        TimeGUI::SliderFloat("Pan##" + t.TrackName, &t.Pan, -1.0f, 1.0f);
        TimeGUI::Checkbox("Mute##" + t.TrackName, &t.Muted);
    }
}

static AssetEditorDescriptorComponent BuildSoundSynthEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "SoundSynth";
    cfg.Category = "Audio";
    cfg.Description = "Cinematic multi-engine stereo synthesizer patch (.teasset)";
    cfg.HasPreview = true;
    cfg.CreateDefaultTemplateFn = &CreateSoundSynthDefaultTemplate;
    cfg.OnDrawPreviewFn = &SoundSynthOnDrawPreview;
    cfg.OnDrawInspectorFn = &SoundSynthOnDrawInspector;

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
        TimeGUI::Separator();
        if (TimeGUI::CollapsingHeader("Synth Parameters"))
            SoundSynthOnDrawInspector(tab, state);
    };
    cfg.OnGetStatusMetricsFn = [](AssetEditorTabComponent &tab,
                                  DualViewTabState &) -> TEArray<TEPair<TEString, TEString>>
    {
        TEArray<TEPair<TEString, TEString>> out;
        TEMap<TEString, TERef<SoundSynthTabState>> &map = GetSoundSynthTabs();
        if (TERef<SoundSynthTabState> *found = map.Find(tab.AssetPath); found && *found)
        {
            const SoundSynthTabState &ss = **found;
            out.Add(TEPair<TEString, TEString>("Voices", TEString::Format("%u", ss.Engine.GetActiveVoiceCount())));
            out.Add(TEPair<TEString, TEString>("Rate", TEString::Format("%u Hz", ss.Engine.GetSampleRate())));
        }
        return out;
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        TEMap<TEString, TERef<SoundSynthTabState>> &map = GetSoundSynthTabs();
        if (TERef<SoundSynthTabState> *found = map.Find(assetPath); found && *found)
            (*found)->Engine.AllNotesOff();
        map.Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildSoundScoreEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "SoundScore";
    cfg.Category = "Audio";
    cfg.Description = "Multi-track TScript cinematic music score (.teasset)";
    cfg.HasPreview = true;
    cfg.CreateDefaultTemplateFn = &CreateSoundScoreDefaultTemplate;
    cfg.OnDrawPreviewFn = &SoundScoreOnDrawPreview;
    cfg.OnDrawInspectorFn = &SoundScoreOnDrawInspector;

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
        TimeGUI::Separator();
        if (TimeGUI::CollapsingHeader("Score Parameters"))
            SoundScoreOnDrawInspector(tab, state);
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        AudioEngine::StopBus("Music");
        GetSoundScoreTabs().Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildSoundModuleEditorDesc()
{
    DualViewTraitConfig cfg;
    cfg.AssetType = "SoundModule";
    cfg.Category = "Audio";
    cfg.Description = "Reusable TScript audio DSP / music modulation module (.teasset)";
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "SoundModule: " + name +
               "\n"
               "---TSCRIPT---\n"
               "on_update(float dt) {\n"
               "    // Reusable DSP / music modulation logic\n"
               "}\n";
    };

    DualViewTraitConfig varCfg = cfg;
    cfg.OnDrawBottomRightFn = [varCfg](AssetEditorTabComponent &tab, DualViewTabState &state)
    {
        int32 &catIdx = GetSoundModuleCategories()[tab.AssetPath];
        TimeGUI::TextColored(TEColor(0.45f, 0.78f, 1.0f, 1.0f), "Sound Module");
        TEArray<TEString> categories = {"Oscillator", "Filter", "Envelope", "Modulation", "Effect", "Sequencer"};
        TimeGUI::Combo("Category", &catIdx, categories);
        TimeGUI::Separator();
        DualViewTrait::DrawVariableContainer(tab, state, varCfg);
    };

    AssetEditorDescriptorComponent desc = DualViewTrait::BuildDescriptor(cfg);
    desc.OnCloseTabFn = [](const TEString &assetPath)
    {
        DualViewTrait::CloseTab(assetPath);
        GetSoundModuleCategories().Remove(assetPath);
    };
    return desc;
}

static AssetEditorDescriptorComponent BuildSoundParamCollectionEditorDesc()
{
    DataAssetTraitConfig cfg;
    cfg.AssetType = "SoundParamCollection";
    cfg.Category = "Audio";
    cfg.Description = "Shared runtime audio parameters, bindings & triggers (.teasset)";
    cfg.TypeFilter.KindFlags = TETypeFilter_Primitive;
    cfg.TypeFilter.ContainerMask = TEContainerMask_Single;
    cfg.TypeFilter.AllowedTypes = {"Float", "Int", "Bool", "String"};
    cfg.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "SoundParamCollection: " + name +
               "\n"
               "Property: CombatIntensity|Float|0.0\n"
               "Property: Underwater|Float|0.0\n";
    };
    return DataAssetTrait::BuildDescriptor(cfg);
}

TE_REGISTER_ASSET_EDITOR_EXT(SoundSynth, BuildSoundSynthEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(SoundScore, BuildSoundScoreEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(SoundModule, BuildSoundModuleEditorDesc)
TE_REGISTER_ASSET_EDITOR_EXT(SoundParamCollection, BuildSoundParamCollectionEditorDesc)
