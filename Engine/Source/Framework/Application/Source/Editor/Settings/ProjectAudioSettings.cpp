#include "PreRequisites.h"
#include "Audio/AudioEngine.hpp"
#include "Audio/AudioSettings.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIToolkit.hpp"
#include "Utils/TEFileSystem.hpp"

static void ApplyAndSaveAudioSettings(AudioSettingsConfig &cfg)
{
    AudioEngine::ApplySettings(cfg);
    Project::SaveProjectSettings();
}

static void DrawProjectAudioSettings()
{
    AudioSettingsConfig &cfg = AudioSettingsConfig::Get();
    const UITheme theme = TimeGUI::GetTheme();
    bool changed = false;

    TimeGUIToolkit::SectionHeader("Master Output");

    if (TimeGUI::Checkbox("Enable Audio Engine", &cfg.bEnabled))
        changed = true;

    if (TimeGUI::SliderFloat("Master Volume", &cfg.MasterVolume, 0.0f, 2.0f, "%.2f"))
        changed = true;

    TEArray<TEString> busNames = AudioEngine::GetRegisteredBusNames();
    if (!busNames.Contains("Master"))
        busNames.Add("Master");
    int32 defBusIdx = 0;
    for (int32 i = 0; i < TECast<int32>(busNames.Num()); ++i)
    {
        if (busNames[i] == cfg.DefaultBus)
        {
            defBusIdx = i;
            break;
        }
    }
    if (TimeGUI::Combo("Default Bus", &defBusIdx, busNames, UIDimension::Px(220.0f)))
    {
        if (defBusIdx >= 0 && defBusIdx < TECast<int32>(busNames.Num()))
        {
            cfg.DefaultBus = busNames[defBusIdx];
            changed = true;
        }
    }

    TimeGUI::Spacing(6.0f);
    TimeGUIToolkit::SectionHeader("Hardware & Quality");

    static const uint32 s_Rates[] = {22050u, 44100u, 48000u, 96000u};
    TEArray<TEString> rateLabels = {"22050 Hz", "44100 Hz", "48000 Hz", "96000 Hz"};
    int32 rateIdx = 1;
    for (int32 i = 0; i < 4; ++i)
    {
        if (s_Rates[i] == cfg.SampleRate)
            rateIdx = i;
    }
    if (TimeGUI::Combo("Sample Rate", &rateIdx, rateLabels, UIDimension::Px(220.0f)))
    {
        if (rateIdx >= 0 && rateIdx < 4)
        {
            cfg.SampleRate = s_Rates[rateIdx];
            changed = true;
        }
    }

    static const uint32 s_Channels[] = {1u, 2u};
    TEArray<TEString> chLabels = {"1 (Mono)", "2 (Stereo)"};
    int32 chIdx = (cfg.Channels == 1u) ? 0 : 1;
    if (TimeGUI::Combo("Channels", &chIdx, chLabels, UIDimension::Px(220.0f)))
    {
        cfg.Channels = s_Channels[Clamp(chIdx, 0, 1)];
        changed = true;
    }
    TimeGUI::TextMuted("Sample rate and channel count require restart to re-initialize the audio device.");

    TimeGUI::Spacing(6.0f);
    TimeGUIToolkit::SectionHeader("Voices & Sidechain Ducking");

    if (TimeGUI::DragInt("Global Max Voices (0 = Unlimited)", &cfg.GlobalMaxVoices, 1.0f, 0, 256))
        changed = true;

    TEArray<TEString> policyLabels = {"Quietest", "Oldest", "RejectNew"};
    int32 policyIdx = TECast<int32>(cfg.VoiceStealingPolicy);
    if (TimeGUI::Combo("Voice Stealing Policy", &policyIdx, policyLabels, UIDimension::Px(220.0f)))
    {
        cfg.VoiceStealingPolicy = static_cast<EAudioVoiceStealingPolicy>(Clamp(policyIdx, 0, 2));
        changed = true;
    }

    if (TimeGUI::SliderFloat("Ducking Attack (s)", &cfg.DuckingAttackSec, 0.005f, 1.0f, "%.3f"))
        changed = true;
    if (TimeGUI::SliderFloat("Ducking Release (s)", &cfg.DuckingReleaseSec, 0.01f, 2.0f, "%.3f"))
        changed = true;

    TimeGUI::Spacing(6.0f);
    TimeGUIToolkit::SectionHeader("Startup Audio Buses");

    int32 removeIdx = -1;
    for (int32 i = 0; i < TECast<int32>(cfg.StartupBusAssets.Num()); ++i)
    {
        TimeGUI::BeginRow(6.0f);
        TimeGUI::Text(cfg.StartupBusAssets[i]);
        if (EditorUtils::DangerButton("Remove##BusRem" + TEString::FromInt(i), TEVector2(72.0f, 22.0f)))
            removeIdx = i;
        TimeGUI::EndRow();
    }
    if (removeIdx >= 0)
    {
        cfg.StartupBusAssets.RemoveAt(removeIdx);
        changed = true;
    }

    TimeGUI::BeginRow(6.0f);
    if (EditorUtils::PrimaryIconButton("Add Bus Asset...", "Assets/Core/FolderIcon", TEVector2(150.0f, 24.0f)))
    {
        EditorUtils::FileBrowserConfig fb;
        fb.Title = "Select AudioBusAsset (.teasset)";
        fb.ActionButtonText = "Add";
        fb.InitialDirectory = Project::GetAssetDirectory();
        fb.FilterExtension = ".teasset";
        fb.AllowFilenameInput = false;
        EditorUtils::OpenFileBrowser(fb,
                                     [](const TEString &selectedPath)
                                     {
                                         AudioSettingsConfig &settings = AudioSettingsConfig::Get();
                                         TEString rel =
                                             EditorUtils::MakeProjectRelative(selectedPath, Project::GetProjectDirectory())
                                                 .Replace("\\", "/");
                                         if (!rel.IsEmpty() && !settings.StartupBusAssets.Contains(rel))
                                         {
                                             settings.StartupBusAssets.Add(rel);
                                             ApplyAndSaveAudioSettings(settings);
                                             Project::RegisterStartupAudioBuses();
                                         }
                                     });
    }
    if (TimeGUI::Button("Reload Buses Now", TEVector2(140.0f, 24.0f)))
    {
        AudioEngine::ClearCustomBuses();
        Project::RegisterStartupAudioBuses();
    }
    TimeGUI::EndRow();

    TimeGUI::Spacing(6.0f);
    TimeGUIToolkit::SectionHeader("Live Diagnostics");

    size_t totalActive = AudioEngine::IsInitialized() ? AudioEngine::GetActiveSoundCount() : 0;
    TimeGUI::TextColored(theme.Accent,
                         "Active Voices: " + TEString::FromUInt64(TECast<uint64>(totalActive)) + " / " +
                             (cfg.GlobalMaxVoices > 0 ? TEString::FromInt(cfg.GlobalMaxVoices) : TEString("Unlimited")));

    TEArray<TEString> diagBuses = AudioEngine::GetRegisteredBusNames();
    for (size_t i = 0; i < diagBuses.Num(); ++i)
    {
        const TEString &bName = diagBuses[i];
        const float32 effGain = AudioEngine::GetEffectiveBusGain(bName);
        const float32 duckGain = AudioEngine::GetBusDuckGain(bName);
        const size_t activeVoices = AudioEngine::IsInitialized() ? AudioEngine::GetActiveBusVoiceCount(bName) : 0;
        TimeGUI::TextMuted("  " + bName + " | Gain: " + TEString::FromFloat(effGain, 2) +
                           " | Duck: " + TEString::FromFloat(duckGain, 2) +
                           " | Voices: " + TEString::FromUInt64(TECast<uint64>(activeVoices)));
    }

    if (changed)
        ApplyAndSaveAudioSettings(cfg);
}

static SettingsPageComponent BuildProjectAudioSettingsPage()
{
    SettingsPageComponent page;
    page.Scope = ESettingsScope::Project;
    page.PageId = "Project.Audio.Master";
    page.Category = "Audio";
    page.DisplayName = "Audio Master";
    page.Tooltip =
        "Per-project [Audio] config: master volume, hardware rate, voice caps, ducking envelope, and startup buses";
    page.Order = 60;
    page.CustomDrawFn = DrawProjectAudioSettings;
    page.ResetToDefaultsFn = []()
    {
        AudioSettingsConfig::ResetToDefaults();
        ApplyAndSaveAudioSettings(AudioSettingsConfig::Get());
    };
    return page;
}

TE_REGISTER_SETTINGS_PAGE(ProjectAudioSettings, BuildProjectAudioSettingsPage);
