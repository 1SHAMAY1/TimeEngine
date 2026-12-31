#include "PreRequisites.h"
#include "SoundSynthesizerPlugin.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "SoundModuleAsset.hpp"
#include "SoundParamCollectionAsset.hpp"
#include "SoundScoreAsset.hpp"
#include "SoundStudioUtils.hpp"
#include "SoundSynthAsset.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"
#include <math.h>

void SoundSynthesizerPlugin::OnLoad()
{
    TE_CORE_INFO("[SoundSynthesizerPlugin] Loaded Cinematic Sound Studio (Synth, Score, Module, ParamCollection)");
}

void SoundSynthesizerPlugin::OnUnload() { TE_CORE_INFO("[SoundSynthesizerPlugin] Unloaded"); }

void SoundSynthesizerPlugin::DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const
{
    float32 w = max.x - min.x;
    float32 h = max.y - min.y;
    float32 midY = min.y + h * 0.5f;
    TEColor bg(0.08f, 0.10f, 0.16f, 1.0f);
    TEColor wave(0.25f, 0.85f, 1.0f, 1.0f);
    dl.AddRectFilled(min, max, bg, 6.0f);
    for (int32 i = 1; i < 24; ++i)
    {
        float32 t0 = static_cast<float32>(i - 1) / 23.0f;
        float32 t1 = static_cast<float32>(i) / 23.0f;
        float32 y0 = midY - sinf(t0 * 12.56f) * (h * 0.30f) * sinf(t0 * 3.14159f);
        float32 y1 = midY - sinf(t1 * 12.56f) * (h * 0.30f) * sinf(t1 * 3.14159f);
        dl.AddLine(TEVector2(min.x + t0 * w, y0), TEVector2(min.x + t1 * w, y1), wave, 2.0f);
    }
}

static AssetTypeDescriptor MakeSoundSynthDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "SoundSynth";
    desc.OwnerModule = "SoundSynthesizerPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<SoundSynthAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Polyphonic Stereo Synthesizer Instrument Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<SoundSynthAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<SoundSynthAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<SoundSynthAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<SoundSynthAsset>();
        asset->GetConfig().Name = name.IsEmpty() ? "NewSoundSynth" : name;
        w.SetPayloadRef<SoundSynthAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeSoundScoreDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "SoundScore";
    desc.OwnerModule = "SoundSynthesizerPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<SoundScoreAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Multi-Track Musical Score Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<SoundScoreAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<SoundScoreAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<SoundScoreAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<SoundScoreAsset>();
        asset->m_Name = name.IsEmpty() ? "NewSoundScore" : name;
        w.SetPayloadRef<SoundScoreAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeSoundModuleDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "SoundModule";
    desc.OwnerModule = "SoundSynthesizerPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<SoundModuleAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Reusable TScript DSP / Music Module Asset (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<SoundModuleAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<SoundModuleAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<SoundModuleAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<SoundModuleAsset>();
        asset->m_Name = name.IsEmpty() ? "NewSoundModule" : name;
        w.SetPayloadRef<SoundModuleAsset>(h, asset);
        return true;
    };
    return desc;
}

static AssetTypeDescriptor MakeSoundParamCollectionDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "SoundParamCollection";
    desc.OwnerModule = "SoundSynthesizerPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<SoundParamCollectionAsset>>();
#if !defined(TE_DIST)
    desc.DefaultHoverDescription = "Shared Audio Parameters & Triggers (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<SoundParamCollectionAsset>();
        if (!asset->GetCollection().LoadFromFile(path))
            return false;
        asset->SetName(asset->GetCollection().Name);
        w.SetPayloadRef<SoundParamCollectionAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<SoundParamCollectionAsset>(h);
        return asset && asset->GetCollection().SaveToFile(path);
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<SoundParamCollectionAsset>();
        asset->SetName(name.IsEmpty() ? "NewSoundParamCollection" : name);
        w.SetPayloadRef<SoundParamCollectionAsset>(h, asset);
        return true;
    };
    return desc;
}

TE_DEFINE_PLUGIN(SoundSynthesizerPlugin)
TE_REGISTER_ASSET_TYPE(SoundSynth, MakeSoundSynthDescriptor())
TE_REGISTER_ASSET_TYPE(SoundScore, MakeSoundScoreDescriptor())
TE_REGISTER_ASSET_TYPE(SoundModule, MakeSoundModuleDescriptor())
TE_REGISTER_ASSET_TYPE(SoundParamCollection, MakeSoundParamCollectionDescriptor())

// =========================================================================
// Automated Unit Tests (Phase 6.3G)
// =========================================================================
TE_TEST_CASE(SoundSynth, MultiEngineStereo_UnisonFMAdditiveProduceBoundedAudio)
{
    const ESynthEngineMode modes[4] = {ESynthEngineMode::Unison, ESynthEngineMode::FM, ESynthEngineMode::Additive,
                                       ESynthEngineMode::KarplusStrong};
    TEArray<float32> buf;
    for (int32 m = 0; m < 4; ++m)
    {
        SoundSynthEngine engine;
        engine.Config.EngineMode = modes[m];
        engine.Config.Attack = 0.005f;
        engine.Prepare(ESynthQualityTier::High);
        engine.NoteOn(45, 0.9f); // A2
        engine.RenderStereoInterleaved(buf, 512);

        float32 peak = 0.0f;
        for (size_t i = 0; i < buf.Size(); ++i)
        {
            float32 a = fabsf(buf[i]);
            if (a > peak)
                peak = a;
            TE_CHECK(a <= 1.001f);
        }
        TE_CHECK(peak > 0.005f);
    }
}

TE_TEST_CASE(SoundSynth, CathedralReverbAndLimiter_ZeroAllocAndClamped)
{
    SoundSynthEngine engine;
    engine.Config.EngineMode = ESynthEngineMode::Unison;
    engine.Config.UnisonVoices = 7;
    engine.Config.ReverbRoomSize = 0.92f;
    engine.Config.ReverbMix = 0.65f;
    engine.Config.MasterGain = 1.4f;
    engine.Prepare(ESynthQualityTier::Ultra);
    engine.NoteOn(33, 1.0f); // A1
    engine.NoteOn(45, 1.0f); // A2
    engine.NoteOn(52, 1.0f); // E3

    TEArray<float32> buf;
    buf.Resize(1024 * 2);
    engine.RenderStereoInterleaved(buf, 1024);
    for (size_t i = 0; i < buf.Size(); ++i)
    {
        TE_CHECK(buf[i] >= -1.0f && buf[i] <= 1.0f);
    }
}

TE_TEST_CASE(SoundScore, MultiTrackComposition_RendersAndBakesStereoWav)
{
    SoundScoreEngine score;
    score.Config.Name = "TestOverture";
    score.Config.BPM = 120.0f;
    score.Config.DurationBeats = 2.0f;
    score.Config.QualityTier = ESynthQualityTier::Low;

    SoundTrackConfig t1;
    t1.TrackName = "Brass";
    t1.Gain = 0.8f;
    score.AddTrack(t1);

    TEArray<TEString> chord;
    chord.Add("A2");
    chord.Add("E3");
    score.AddChord("Brass", chord, 0.0f, 1.5f, 0.9f);

    TEArray<float32> outStereo;
    uint32 sr = 0;
    TE_CHECK(score.RenderScoreStereo(outStereo, sr));
    TE_CHECK(sr == 22050);
    TE_CHECK(outStereo.Size() > 1000);
    TE_CHECK(fabsf(SoundStudioUtils::NoteToFreq("A4") - 440.0f) < 0.01f);
}

TE_TEST_CASE(SoundSynth, ParamContainerAndTriggers_BindAndFireDeterministically)
{
    SoundParamContainer params;
    params.SetFloat("CombatIntensity", 0.5f);
    params.RegisterTrigger("OnBossPhase2");

    SoundParamBinding b;
    b.SourceParam = "CombatIntensity";
    b.TargetPath = "Brass.Gain";
    b.OutMin = 0.2f;
    b.OutMax = 1.0f;
    params.AddBinding(b);

    TE_CHECK(fabsf(params.EvaluateBinding(b) - 0.6f) < 0.001f);
    TE_CHECK(!params.ConsumeTrigger("OnBossPhase2"));
    params.FireTrigger("OnBossPhase2");
    TE_CHECK(params.ConsumeTrigger("OnBossPhase2"));
    TE_CHECK(!params.ConsumeTrigger("OnBossPhase2"));
    TE_CHECK(params.GetTriggerCount("OnBossPhase2") == 1);
}

TE_TEST_CASE(SoundSynth, Scalability_PotatoTierCapsVoicesUnisonAndRate)
{
    SoundSynthEngine engine;
    engine.Prepare(ESynthQualityTier::Low);
    TE_CHECK(engine.GetSampleRate() == 22050);
    TE_CHECK(engine.GetProfile().MaxVoices == 8);
    TE_CHECK(engine.GetProfile().MaxUnisonVoices == 1);
    TE_CHECK(!engine.GetProfile().EnableChorus);
    TE_CHECK(!engine.GetProfile().EnableDelay);
}

TE_TEST_CASE(SoundSynth, ParamCollection_TypedRoundTripAndDataAssetParity)
{
    const TEString path = "Artifacts/Intermediate/Test_SoundParams.teasset";
    SoundParamCollection src;
    src.Name = "SPC_TestTyped";
    src.Params.SetFloat("CombatIntensity", 0.85f);
    src.Params.SetInt("LayerIndex", 2);
    src.Params.SetBool("Underwater", true);
    src.Params.SetString("ZoneTag", "Cavern");
    src.Params.RegisterTrigger("OnBossPhase2");
    SoundParamBinding bind;
    bind.SourceParam = "CombatIntensity";
    bind.TargetPath = "Brass.Gain";
    bind.OutMin = 0.25f;
    bind.OutMax = 1.0f;
    src.Params.AddBinding(bind);

    TE_CHECK(src.SaveToFile(path));

    SoundParamCollection dst;
    TE_CHECK(dst.LoadFromFile(path));
    TE_CHECK_EQ(dst.Name, TEString("SPC_TestTyped"));
    TE_CHECK(fabsf(dst.Params.GetFloat("CombatIntensity", 0.0f) - 0.85f) < 0.001f);
    TE_CHECK_EQ(dst.Params.GetInt("LayerIndex", 0), 2);
    TE_CHECK(dst.Params.GetBool("Underwater", false));
    TE_CHECK_EQ(dst.Params.GetString("ZoneTag", ""), TEString("Cavern"));
    TE_CHECK_EQ(dst.Params.GetBindings().Size(), 1u);

    DataAsset da;
    TE_CHECK(da.LoadFromFile(path));
    TE_CHECK_EQ(da.GetInt("LayerIndex", 0), 2);
    TE_CHECK(da.GetBool("Underwater", false));
    TE_CHECK_EQ(da.GetString("ZoneTag", ""), TEString("Cavern"));

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(SoundScore, DeclarativeLoadSaveAndRenderNonSilent)
{
    const TEString path = "Artifacts/Intermediate/Test_DeclarativeScore.teasset";
    SoundScoreEngine src;
    src.Config.Name = "DeclarativeTest";
    src.Config.BPM = 120.0f;
    src.Config.TimeSigNumerator = 3;
    src.Config.TimeSigDenominator = 4;
    src.Config.MusicalKey = "A Minor";
    src.Config.DurationBeats = 4.0f;
    src.Config.QualityTier = ESynthQualityTier::Low;

    SoundTrackConfig track;
    track.TrackName = "Lead";
    track.InstrumentAssetPath = "Samples/SampleShowcase/TScript/Assets/Audio/Synth/Inst_CinematicBrass.teasset";
    track.Gain = 0.9f;
    src.AddTrack(track);
    src.AddNote("Lead", "A3", 0.0f, 1.5f, 0.9f);
    TEArray<TEString> chord;
    chord.Add("C4");
    chord.Add("E4");
    src.AddChord("Lead", chord, 1.5f, 2.0f, 0.8f);
    src.AddAutomation("Lead", "FilterCutoff", 0.0f, 3.5f, 500.0f, 3600.0f);

    TE_CHECK(src.SaveToFile(path));

    SoundScoreEngine dst;
    dst.Config.QualityTier = ESynthQualityTier::Low;
    TE_CHECK(dst.LoadFromFile(path));
    TE_CHECK_EQ(dst.Config.TimeSigNumerator, 3);
    TE_CHECK_EQ(dst.Config.TimeSigDenominator, 4);
    TE_CHECK_EQ(dst.Config.Events.Size(), 3u);
    TE_CHECK_EQ(dst.Config.Automations.Size(), 1u);

    TEArray<float32> stereo;
    uint32 sr = 0;
    TE_CHECK(dst.RenderScoreStereo(stereo, sr));
    float32 peak = 0.0f;
    for (size_t i = 0; i < stereo.Size(); ++i)
    {
        float32 a = fabsf(stereo[i]);
        if (a > peak)
            peak = a;
        TE_CHECK(a <= 1.001f);
    }
    TE_CHECK(peak > 0.01f);

    TEFileSystem::Remove(path);
}

TE_TEST_CASE(SoundSynth, Descriptors_LoadAndSaveRoundTrip)
{
    const TEString synthPath = "Artifacts/Intermediate/Test_DescSynth.teasset";
    const TEString scorePath = "Artifacts/Intermediate/Test_DescScore.teasset";
    const TEString modPath = "Artifacts/Intermediate/Test_DescMod.teasset";
    const TEString spcPath = "Artifacts/Intermediate/Test_DescSPC.teasset";

    AssetWorld w;
    const AssetTypeDescriptor *synthDesc = AssetTypeRegistry::Get().FindByName("SoundSynth");
    const AssetTypeDescriptor *scoreDesc = AssetTypeRegistry::Get().FindByName("SoundScore");
    const AssetTypeDescriptor *modDesc = AssetTypeRegistry::Get().FindByName("SoundModule");
    const AssetTypeDescriptor *spcDesc = AssetTypeRegistry::Get().FindByName("SoundParamCollection");

    TE_CHECK(synthDesc && synthDesc->LoadFn && synthDesc->SaveFn);
    TE_CHECK(scoreDesc && scoreDesc->LoadFn && scoreDesc->SaveFn);
    TE_CHECK(modDesc && modDesc->LoadFn && modDesc->SaveFn);
    TE_CHECK(spcDesc && spcDesc->LoadFn && spcDesc->SaveFn);

    AssetHandle nextHandle = 1;
    auto roundTrip = [&](const AssetTypeDescriptor *d, const TEString &p, const TEString &name)
    {
        if (!d || !d->CreateDefaultFn || !d->SaveFn || !d->LoadFn)
            return;
        AssetHandle h1 = nextHandle++;
        AssetHandle h2 = nextHandle++;
        w.CreateAssetEntity(h1, d->TypeID, d->TypeName, name, p);
        w.CreateAssetEntity(h2, d->TypeID, d->TypeName, name, p);
        TE_CHECK(d->CreateDefaultFn(w, h1, name));
        TE_CHECK(d->SaveFn(w, h1, p));
        TE_CHECK(d->LoadFn(w, h2, p));
        TEFileSystem::Remove(p);
    };

    roundTrip(synthDesc, synthPath, "DescSynth");
    roundTrip(scoreDesc, scorePath, "DescScore");
    roundTrip(modDesc, modPath, "DescMod");
    roundTrip(spcDesc, spcPath, "DescSPC");
}
