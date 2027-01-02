#include "PreRequisites.h"
#include "../TTSAsset.hpp"
#include "../TTSAudioEngine.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

struct TTSTabState
{
    TEString InputText =
        "<color=gold>Welcome!</color> <pause time=\"400ms\"/> <pitch value=\"+20%\">Speech synthesis active.</pitch>";
    float Volume = 1.0f;
    float Pitch = 1.0f;
    float Rate = 1.0f;
    bool EnableAcoustics = true;
    int SelectedVoiceIndex = 0;
    bool Loaded = false;
};

static TEMap<TEString, TTSTabState> &GetTTSTabStates()
{
    static TEMap<TEString, TTSTabState> s_States;
    return s_States;
}

static void DrawTTSEditor(AssetEditorTabComponent &tab)
{
    TTSTabState &st = GetTTSTabStates()[tab.AssetPath];
    if (!st.Loaded)
    {
        st.Loaded = true;
        TTSAsset asset;
        if (asset.LoadFromFile(tab.AssetPath))
        {
            st.InputText = asset.Text;
            st.Volume = asset.Volume;
            st.Pitch = asset.Pitch;
            st.Rate = asset.Rate;
            st.EnableAcoustics = asset.EnableAcoustics;
        }
    }

    TimeGUI::BeginRow(8.0f);
    TimeGUI::TextColored(TEColor(0.3f, 0.85f, 0.95f, 1.0f), "Local Offline Text-to-Audio / Speech Synthesis");
    if (EditorUtils::SuccessIconButton("Save Asset##TTSSave", "UI/SaveIcon"))
    {
        TTSAsset asset(tab.AssetPath.GetStem());
        asset.Text = st.InputText;
        asset.Volume = st.Volume;
        asset.Pitch = st.Pitch;
        asset.Rate = st.Rate;
        asset.EnableAcoustics = st.EnableAcoustics;
        if (asset.SaveToFile(tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();
    TimeGUI::Separator();

    TimeGUI::Text("Enter Text or Acoustic Markup:");
    if (TimeGUI::InputTextMultiline("##TTSInput", st.InputText, TEVector2(-1.0f, 100.0f)))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    TimeGUI::Spacer(6.0f);
    if (TimeGUI::Checkbox("Enable Acoustic RichText Tags (<pause>, <pitch>, <rate>, etc.)", &st.EnableAcoustics))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();

    TimeGUI::TextColored(TEColor(0.9f, 0.7f, 0.3f, 1.0f), "Vocal Prosody & Speed");
    if (TimeGUI::SliderFloat("Volume", &st.Volume, 0.0f, 1.0f))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    if (TimeGUI::SliderFloat("Pitch Modifier", &st.Pitch, 0.5f, 2.0f))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    if (TimeGUI::SliderFloat("Speech Rate", &st.Rate, 0.5f, 3.0f))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();

    TimeGUI::TextColored(TEColor(0.4f, 0.8f, 0.5f, 1.0f), "Installed System Voices");
    auto voices = TTSAudioEngine::Get().GetAvailableVoices();
    if (!voices.IsEmpty())
    {
        if (st.SelectedVoiceIndex < 0 || st.SelectedVoiceIndex >= TECast<int>(voices.Num()))
            st.SelectedVoiceIndex = 0;
        if (TimeGUI::Combo("Active Voice", &st.SelectedVoiceIndex, voices))
            TTSAudioEngine::Get().SetVoice(voices[st.SelectedVoiceIndex]);
    }

    TimeGUI::Spacer(6.0f);
    TimeGUI::Separator();

    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::SuccessIconButton("Speak (Async)", "Playback/PlayButtonIcon", TEVector2(142.0f, 32.0f)))
    {
        TTSSpeakRequest req;
        req.Text = TEString(st.InputText);
        req.Volume = st.Volume;
        req.Pitch = st.Pitch;
        req.Rate = st.Rate;
        req.EnableRichTextAcoustics = st.EnableAcoustics;
        req.Mode = TTSSpeakMode::Async;
        TTSAudioEngine::Get().Speak(req);
    }

    if (EditorUtils::PrimaryIconButton("Speak (Sync)", "Playback/PlayButtonIcon", TEVector2(138.0f, 32.0f)))
    {
        TTSSpeakRequest req;
        req.Text = TEString(st.InputText);
        req.Volume = st.Volume;
        req.Pitch = st.Pitch;
        req.Rate = st.Rate;
        req.EnableRichTextAcoustics = st.EnableAcoustics;
        req.Mode = TTSSpeakMode::Sync;
        TTSAudioEngine::Get().Speak(req);
    }

    if (EditorUtils::DangerIconButton("Stop All", "Playback/StopIcon", TEVector2(110.0f, 32.0f)))
        TTSAudioEngine::Get().StopAll();
    TimeGUI::EndRow();

    TimeGUI::Spacer(6.0f);
    TimeGUI::TextMuted(TEString::Format("Status: %s | Queue Size: %zu",
                                        TTSAudioEngine::Get().IsSpeaking() ? "Speaking..." : "Idle",
                                        TTSAudioEngine::Get().GetQueueSize()));
}

static AssetEditorDescriptorComponent BuildTTSEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "TTSAsset";
    desc.Extension = ".teasset";
    desc.Category = "Audio";
    desc.Description = "Text-to-Speech & Acoustic Voice Asset";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        TTSAsset asset(name);
        return asset.SerializeToText();
    };
    desc.DrawEditorFn = &DrawTTSEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab)
    {
        TTSTabState *st = GetTTSTabStates().Find(tab.AssetPath);
        if (!st || tab.AssetPath.IsEmpty())
            return false;
        TTSAsset asset(tab.AssetPath.GetStem());
        asset.Text = st->InputText;
        asset.Volume = st->Volume;
        asset.Pitch = st->Pitch;
        asset.Rate = st->Rate;
        asset.EnableAcoustics = st->EnableAcoustics;
        if (asset.SaveToFile(tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetTTSTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "TextToAudioPlugin/PluginIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(TTSAsset, BuildTTSEditorDesc)
